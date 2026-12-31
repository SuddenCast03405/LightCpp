// DebugInspector — implementation. See the header for why request/answer
// pairing goes through an echo marker.

#include "LightCpp/App/DebugInspector.hpp"

#include "LightCpp/App/DebuggerController.hpp"
#include "LightCpp/App/Debug/DapProtocol.hpp"

#include <QJsonObject>
#include <QRegularExpression>

namespace LightCpp::App {

DebugInspector::DebugInspector(QObject* parent) : QObject(parent)
{
    timeout_.setSingleShot(true);
    timeout_.setInterval(5000);  // a debugger that needs longer is hung
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (!busy_) {
            return;
        }
        const QString command =
            dapRequestSequence_ != 0
                ? dapCurrentCommand_
                : (sentCommands_.isEmpty() ? QStringLiteral("request")
                                           : sentCommands_.constFirst());
        finish();
        emit failed(command, tr("the debugger did not answer within 5 s"));
    });
}

QString DebugInspector::echoMarkerFor(quint64 serial)
{
    // `echo` is spelled the same in gdb's console, lldb's console and cdb, so
    // one marker line works for every backend. The guard keeps a user's own
    // `echo` of the same text from being taken as a marker.
    return QStringLiteral("echo ##lightcpp-inspect-%1##").arg(serial);
}

void DebugInspector::setController(DebuggerController* controller)
{
    cancel();
    if (controller_ != nullptr) {
        disconnect(controller_, nullptr, this, nullptr);
    }
    controller_ = controller;
    if (controller_ != nullptr) {
        connect(controller_, &DebuggerController::logLine, this,
                &DebugInspector::onDebuggerLine);
        connect(controller_, &DebuggerController::dapResponse, this,
                &DebugInspector::onDapResponse);
        // A session that ends mid-question must not leave the panel saying
        // "loading" for five seconds.
        connect(controller_, &DebuggerController::stopped, this, [this] {
            if (busy_) {
                finish();
                emit failed(tr("inspect"), tr("the debug session ended"));
            }
        });
    }
}

void DebugInspector::setDialect(const LightCpp::Plugin::DebuggerDialect* dialect)
{
    cancel();
    dialect_ = dialect;
}

bool DebugInspector::hasDialect() const
{
    if (dialect_ != nullptr) {
        return true;
    }
    // Before start() the session backend is still Unknown; protocolKind is
    // what start() will use, so both are consulted for the pre-start notice.
    return controller_ != nullptr
           && (controller_->sessionBackend() == DebuggerController::Backend::Dap
               || controller_->backend() == DebuggerController::Backend::Dap);
}

bool DebugInspector::usingDap() const
{
    return controller_ != nullptr
           && (controller_->sessionBackend() == DebuggerController::Backend::Dap
               || (!controller_->isRunning()
                   && controller_->backend() == DebuggerController::Backend::Dap));
}

void DebugInspector::setCurrentThread(int threadId)
{
    if (currentThread_ == threadId) {
        return;
    }
    currentThread_ = threadId;
    emit currentThreadChanged(threadId);
}

void DebugInspector::setCurrentFrame(int frameLevel)
{
    if (currentFrame_ == frameLevel) {
        return;
    }
    currentFrame_ = frameLevel;
    emit currentFrameChanged(frameLevel);
}

void DebugInspector::requestLocals(int frameLevel)
{
    begin(Request::Locals, {}, currentThread_, frameLevel);
}

void DebugInspector::requestRegisters(int frameLevel)
{
    begin(Request::Registers, {}, currentThread_, frameLevel);
}

void DebugInspector::requestCallStack()
{
    begin(Request::CallStack, {}, currentThread_, -1);
}

void DebugInspector::requestThreads()
{
    begin(Request::Threads, {}, 0, -1);
}

void DebugInspector::requestEvaluate(const QString& expression, int frameLevel)
{
    begin(Request::Evaluate, expression, currentThread_, frameLevel);
}

void DebugInspector::requestMemory(const QString& address, int length)
{
    begin(Request::Memory,
          address + QLatin1Char('|') + QString::number(length), currentThread_,
          -1);
}

void DebugInspector::requestDisassembly(const QString& address)
{
    begin(Request::Disassembly, address, currentThread_, -1);
}

void DebugInspector::cancel()
{
    const bool wasBusy = busy_;
    finish();
    if (wasBusy) {
        answer_.clear();
    }
}

void DebugInspector::begin(Request request, const QString& argument, int threadId,
                           int frameLevel)
{
    if (controller_ == nullptr || !controller_->isRunning()) {
        emit failed(tr("inspect"), tr("no debug session is running"));
        return;
    }
    if (usingDap()) {
        beginDap(request, argument, threadId, frameLevel);
        return;
    }
    if (dialect_ == nullptr) {
        emit failed(tr("inspect"),
                    tr("the debugger plugin does not provide an inspection "
                       "dialect"));
        return;
    }
    // A newer question replaces an unanswered older one; its marker is unique,
    // so a late answer to the older one is simply never matched.
    finish();
    request_ = request;
    argument_ = argument;
    threadId_ = threadId;
    frameLevel_ = frameLevel;
    answer_.clear();
    sawMarker_ = false;
    markerAnswered_ = false;

    QStringList commands = commandsFor(request);
    commands.removeAll(QString());
    if (commands.isEmpty()) {
        emit failed(tr("inspect"),
                    tr("this debugger cannot answer that request"));
        return;
    }
    // The marker goes before every command of this batch: everything between
    // it and the end of the reply is this request's output, whatever the
    // backend echoes along the way.
    commands.prepend(echoMarkerFor(++serial_));
    sentCommands_ = commands;
    pendingCommands_ = commands;
    busy_ = true;
    timeout_.start();
    sendNext();
}

QStringList DebugInspector::commandsFor(Request request) const
{
    using LightCpp::Plugin::DebugInspection;
    QStringList commands;
    // Thread selection only applies to requests about the target's state;
    // asking for the thread list while selecting a thread would be circular.
    if (request != Request::Threads && threadId_ > 0) {
        commands << dialect_->threadSelectionCommands(threadId_);
    }
    switch (request) {
    case Request::Locals: {
        // Asking for locals is also asking "what does this frame look like",
        // so the stack comes along in the same answer: the panel's frame list
        // stays truthful after every step without a second round trip. The
        // frame selection goes first, so the stack the debugger prints is the
        // one the user clicked in.
        if (frameLevel_ >= 0) {
            commands << dialect_->frameSelectionCommands(frameLevel_);
        }
        commands << dialect_->inspectionCommands(DebugInspection::CallStack,
                                                 threadId_, -1);
        commands << dialect_->inspectionCommands(DebugInspection::Locals,
                                                 threadId_, frameLevel_);
        break;
    }
    case Request::Registers:
        commands << dialect_->inspectionCommands(DebugInspection::Registers,
                                                 threadId_, frameLevel_);
        break;
    case Request::CallStack:
        commands << dialect_->inspectionCommands(DebugInspection::CallStack,
                                                 threadId_, -1);
        break;
    case Request::Threads:
        commands << dialect_->inspectionCommands(DebugInspection::Threads, 0, -1);
        break;
    case Request::Evaluate:
        commands << dialect_->evaluateCommands(argument_, frameLevel_);
        break;
    case Request::Memory: {
        const QStringList parts = argument_.split(QLatin1Char('|'));
        commands << dialect_->memoryCommands(parts.value(0),
                                             parts.value(1).toInt());
        break;
    }
    case Request::Disassembly:
        commands << dialect_->disassemblyCommands(argument_);
        break;
    }
    return commands;
}

void DebugInspector::sendNext()
{
    while (!pendingCommands_.isEmpty()) {
        const QString command = pendingCommands_.takeFirst();
        if (!command.isEmpty()) {
            controller_->writeCommand(command);
            return;
        }
    }
}

void DebugInspector::finish()
{
    busy_ = false;
    timeout_.stop();
    pendingCommands_.clear();
    sawMarker_ = false;
    markerAnswered_ = false;
    dapStage_ = DapStage::Idle;
    dapRequestSequence_ = 0;
    dapCurrentCommand_.clear();
    if (answer_.isEmpty()) {
        sentCommands_.clear();
    }
}

void DebugInspector::onDebuggerLine(const QString& line)
{
    if (!busy_ || usingDap()) {
        // A DAP session has structured answers; its console lines are the
        // adapter's chatter and would only be mistaken for a reply.
        return;
    }
    const QString trimmed = line.trimmed();
    // Echo of our own commands comes back before their replies, marker
    // included: MI echoes commands as &"..." and console output as ~"...".
    // Both must be dropped before the marker is looked for, otherwise the
    // echo of the marker would pass for the marker itself.
    if (isEchoOfOurCommand(trimmed)) {
        return;
    }
    const QString markerText =
        QStringLiteral("##lightcpp-inspect-%1##").arg(serial_);
    if (trimmed.contains(markerText)) {
        // The marker reaches us more than once — MI echoes it as &"...", the
        // console prints it as ~"...", and both can be followed by the bare
        // text. All of them are this request's own marker.
        sawMarker_ = true;
        return;
    }
    if (!sawMarker_) {
        return;
    }
    // A marker for a *different* serial means the target synchronised and
    // started on somebody else's answer: this request is lost, and reporting
    // half of a different reply would be worse than saying so.
    if (trimmed.contains(QLatin1String("##lightcpp-inspect-"))) {
        if (busy_) {
            finish();
            emit failed(tr("inspect"),
                        tr("the debugger answered a newer request first"));
        }
        return;
    }
    if (secondRoundCommands_ > 0) {
        // The second round reuses the marker, so there is no new marker to
        // wait for: each reply is one expansion, in the order the commands
        // were written. A prompt here means "one expansion done, send the
        // next"; the last one completes the batch.
        if (looksLikePrompt(trimmed)) {
            if (!pendingCommands_.isEmpty()) {
                sendNext();
            }
            return;
        }
        if (trimmed.startsWith(QLatin1Char('^'))
            || trimmed.startsWith(QLatin1String("frame #"))
            || trimmed.contains(QLatin1String("(lldb)"))) {
            if (!answerSlot(trimmed)) {
                deliverSecondRound();  // abandoned: show the inline forms
                return;
            }
            --secondRoundCommands_;
            if (secondRoundCommands_ == 0 && pendingCommands_.isEmpty()) {
                deliverSecondRound();
            }
        }
        return;
    }
    if (looksLikePrompt(trimmed)) {
        // One command per prompt. GDB/MI answers every command in a batch
        // with its own prompt, so the batch is not finished while another
        // command is still waiting to be written: sending them all at once
        // would make "one reply" and "one command" impossible to pair, and
        // the second round (which reuses this same marker) relies on that
        // pairing to know which expansion an answer belongs to.
        if (!pendingCommands_.isEmpty()) {
            sendNext();
            return;
        }
        deliver();
        return;
    }
    if (trimmed == QLatin1String("^done") && !markerAnswered_) {
        // The marker's own MI result: `echo` ran but no real command has
        // answered yet. Drop exactly this one ^done; the next ^done belongs
        // to a real command and must reach the answer.
        markerAnswered_ = true;
        return;
    }
    markerAnswered_ = true;
    if (!trimmed.isEmpty()) {
        answer_.append(unwrapConsoleRecord(line));
    }
}

QString DebugInspector::unwrapConsoleRecord(const QString& line)
{
    // The controller emits every console line twice: once as the raw MI record
    // (~"text\n") and once already unwrapped. Keeping both made a memory dump
    // appear twice and a disassembly listing keep its ~"..." wrapper, which is
    // a display bug the dialogs cannot fix — they are handed finished lines.
    //
    // Only the MI console record is touched. &"..." is a command echo and is
    // filtered earlier; @"..." is target output and never reaches here.
    const QString trimmed = line.trimmed();
    if (!trimmed.startsWith(QLatin1String("~\"")) || !trimmed.endsWith(QLatin1Char('"'))) {
        return line;
    }
    QString text = trimmed.mid(2);
    text.chop(1);
    // MI escapes the four characters it cannot print literally.
    text.replace(QStringLiteral("\\n"), QStringLiteral("\n"));
    text.replace(QStringLiteral("\\t"), QStringLiteral("\t"));
    text.replace(QStringLiteral("\\\""), QStringLiteral("\""));
    text.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
    return text;
}

bool DebugInspector::isEchoOfOurCommand(const QString& line) const
{
    // Strip MI's token/prefix wrapper: &"cmd\n" (command echo), ~"cmd\n"
    // (console output). What remains is compared exactly, so a reply that
    // merely contains the command text is not mistaken for its echo.
    QString payload = line;
    if ((payload.startsWith(QLatin1String("&\""))
         || payload.startsWith(QLatin1String("~\"")))
        && payload.endsWith(QLatin1Char('"'))) {
        payload = payload.mid(2);
        payload.chop(1);
        payload.replace(QStringLiteral("\\n"), QStringLiteral("\n"));
    }
    payload = payload.trimmed();
    for (const QString& command : sentCommands_) {
        if (payload == command) {
            return true;
        }
    }
    return false;
}

bool DebugInspector::looksLikePrompt(const QString& line)
{
    // GDB/MI: the "(gdb)" prompt is flushed as its own fragment; LLDB prints
    // its "(lldb)" prompt after the reply; cdb's prompt ends in "0:000>".
    return line == QLatin1String("(gdb)") || line.endsWith(QLatin1String("(gdb)"))
           || line.contains(QLatin1String("(lldb)"))
           || line.endsWith(QLatin1String("0:000>"))
           || line.endsWith(QLatin1Char('>'));
}


bool DebugInspector::fetchFullValues(
    const QList<LightCpp::Plugin::DebugValue>& inlineValues,
    const QList<LightCpp::Plugin::DebugFrame>& frames)
{
    const QStringList second = dialect_->fullValuesCommands(inlineValues);
    if (second.isEmpty()) {
        return false;
    }
    // Remember which value each command replaces. Commands are produced in
    // panel order by construction, so the slot list is the values that asked
    // for expansion, in order.
    pendingValues_ = inlineValues;
    pendingFrames_ = frames;
    // Which rows asked for expansion is the dialect's answer, not a guess: ask
    // it about each row in turn and keep the ones that produced a command.
    // O(n) calls, n = visible locals, which is the size of the panel.
    valueSlots_.clear();
    for (qsizetype i = 0; i < inlineValues.size(); ++i) {
        if (dialect_->fullValuesCommands({inlineValues.at(i)}).size() == 1) {
            valueSlots_.append({i, inlineValues.at(i).name});
        }
    }
    if (valueSlots_.size() != second.size()) {
        // The dialect asked for expansions it cannot map back; showing the
        // inline forms is better than pairing answers with the wrong names.
        pendingValues_.clear();
        valueSlots_.clear();
        return false;
    }
    secondRoundCommands_ = second.size();
    consecutiveErrors_ = 0;
    // The second round keeps the current marker and the busy flag: the
    // request is not done until the expansions are back.
    timeout_.start();
    pendingCommands_ = second;
    sentCommands_.append(second);
    answer_.clear();
    // The marker was consumed by the first round; the second round's replies
    // arrive under the same marker and every ^done from here on is a value.
    markerAnswered_ = true;
    emit progress(tr("reading %1 value(s)...").arg(second.size()));
    sendNext();
    return true;
}

bool DebugInspector::answerSlot(const QString& line)
{
    // One reply per outstanding expansion. A ^error (gdb could not evaluate a
    // name, e.g. it is a register the frame no longer has) leaves the inline
    // text in place rather than blanking the row — but a dialect whose names
    // the debugger never accepts would cost one round trip per local on every
    // pause, so three errors in a row stop the round.
    if (line.startsWith(QLatin1String("^error"))) {
        if (++consecutiveErrors_ >= 3) {
            emit progress(tr("the debugger refused the value expansion"));
            return false;  // give up: keep the inline forms
        }
        // An error still consumes its slot, so the remaining answers stay
        // aligned with the remaining commands.
        if (!valueSlots_.isEmpty()) {
            valueSlots_.takeFirst();
        }
        return true;
    }
    consecutiveErrors_ = 0;
    if (valueSlots_.isEmpty()) {
        return true;
    }
    const auto slot = valueSlots_.takeFirst();
    const QList<LightCpp::Plugin::DebugValue> parsed =
        dialect_->parseValues(LightCpp::Plugin::DebugInspection::Evaluate,
                              {line});
    if (!parsed.isEmpty() && slot.first >= 0
        && slot.first < pendingValues_.size()) {
        pendingValues_[slot.first].value = parsed.constFirst().value;
    }
    return true;
}

void DebugInspector::deliverSecondRound()
{
    const QList<LightCpp::Plugin::DebugValue> values = pendingValues_;
    const auto frames = pendingFrames_;
    if (!frames.isEmpty()) {
        // Already announced before the second round; nothing to redo.
    }
    emitLocals(values);
    answer_.clear();
    sentCommands_.clear();
    finish();
    Q_UNUSED(values);
}

void DebugInspector::emitLocals(
    const QList<LightCpp::Plugin::DebugValue>& values)
{
    pendingValues_.clear();
    pendingFrames_.clear();
    valueSlots_.clear();
    secondRoundCommands_ = 0;
    emit localsReady(values);
}

void DebugInspector::deliver()
{
    using LightCpp::Plugin::DebugInspection;
    const QStringList lines = answer_;

    switch (request_) {
    case Request::Locals: {
        // Stack lines are told apart by their own shape, which never
        // overlaps with a locals reply: MI `stack=[`, LLDB `frame #`,
        // cdb `00 addr addr ...`.
        QStringList stackLines;
        for (const QString& line : lines) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith(QLatin1String("^done,stack="))
                || trimmed.startsWith(QLatin1String("frame #"))
                || trimmed.startsWith(QLatin1String("* frame #"))
                || trimmed.contains(QLatin1String("(frame #"))
                || looksLikeCdbFrame(trimmed)) {
                stackLines.append(trimmed);
            }
        }
        const QList<LightCpp::Plugin::DebugFrame> frames =
            dialect_->parseFrames(stackLines);
        if (!frames.isEmpty()) {
            emit callStackReady(frames);
        }
        // Locals for a specific frame: the frame selection ran first, so the
        // "current frame" the debugger prints is the one asked about.
        {
            const QList<LightCpp::Plugin::DebugValue> inlineValues =
                dialect_->parseValues(DebugInspection::Locals, lines);
            if (!fetchFullValues(inlineValues, frames)) {
                emit localsReady(inlineValues);
            }
        }
        break;
    }
    case Request::Registers:
        emit registersReady(
            dialect_->parseValues(DebugInspection::Registers, lines));
        break;
    case Request::CallStack:
        emit callStackReady(dialect_->parseFrames(lines));
        break;
    case Request::Threads:
        emit threadsReady(dialect_->parseThreads(lines));
        break;
    case Request::Evaluate:
        emit evaluateReady(
            argument_,
            dialect_->parseValues(DebugInspection::Evaluate, lines));
        break;
    case Request::Memory: {
        const QString address = argument_.section(QLatin1Char('|'), 0, 0);
        emit memoryReady(address, dialect_->formatMemoryDump(lines));
        break;
    }
    case Request::Disassembly:
        emit disassemblyReady(argument_, dialect_->formatDisassembly(lines));
        break;
    }
    answer_.clear();
    if (secondRoundCommands_ == 0) {
        sentCommands_.clear();
        finish();
    }
}

bool DebugInspector::looksLikeCdbFrame(const QString& line)
{
    // "00 000000d0`a9f1f4e8 00007ff6`1a2b1c30 app!main+0x24 [E:\proj\a.cpp @ 8]"
    static const QRegularExpression cdbFrame(
        QStringLiteral("^[0-9a-f]{2}\\s+[0-9a-fA-F]{8}`[0-9a-fA-F]{8}"));
    return cdbFrame.match(line).hasMatch();
}

// ---------------------------------------------------------------------------
// DAP
// ---------------------------------------------------------------------------

qint64 DebugInspector::dapRequest(const QString& command,
                                  const QJsonObject& arguments)
{
    if (controller_ == nullptr) {
        dapFail(tr("no debug session is running"));
        return 0;
    }
    const qint64 sequence = controller_->sendDapRequest(command, arguments);
    if (sequence <= 0) {
        dapFail(tr("this session is not speaking DAP"));
        return 0;
    }
    dapRequestSequence_ = sequence;
    dapCurrentCommand_ = command;
    timeout_.start();
    return sequence;
}

void DebugInspector::dapFail(const QString& message)
{
    finish();
    emit failed(tr("inspect"), message);
}

void DebugInspector::beginDap(Request request, const QString& argument,
                              int threadId, int frameLevel)
{
    finish();
    if (controller_ == nullptr || !controller_->isRunning()) {
        emit failed(tr("inspect"), tr("no debug session is running"));
        return;
    }
    request_ = request;
    argument_ = argument;
    threadId_ = threadId > 0 ? threadId : controller_->dapThreadId();
    frameLevel_ = frameLevel;
    busy_ = true;

    switch (request) {
    case Request::Threads:
        dapStage_ = DapStage::Threads;
        dapRequest(QStringLiteral("threads"));
        return;
    case Request::Locals:
        dapStage_ = DapStage::StackTraceForLocals;
        break;
    case Request::Registers:
        dapStage_ = DapStage::StackTraceForRegisters;
        break;
    case Request::CallStack:
        dapStage_ = DapStage::StackTraceForCallStack;
        break;
    case Request::Evaluate:
        dapExpression_ = argument;
        dapStage_ = DapStage::StackTraceForEvaluate;
        break;
    case Request::Memory:
        dapFail(tr("DAP has no standard memory-read request; this adapter "
                   "cannot fill the Memory view"));
        return;
    case Request::Disassembly:
        dapFail(tr("DAP has no standard disassembly request; this adapter "
                   "cannot fill the Disassembly view"));
        return;
    }

    if (threadId_ <= 0) {
        dapFail(tr("the adapter has not reported a stopped thread yet"));
        return;
    }
    dapRequest(QStringLiteral("stackTrace"),
               QJsonObject{{QStringLiteral("threadId"), threadId_},
                           {QStringLiteral("startFrame"), 0},
                           {QStringLiteral("levels"), 0}});
}

void DebugInspector::onDapResponse(qint64 requestSequence,
                                   const QString& command, bool success,
                                   const QJsonObject& body,
                                   const QString& message)
{
    if (!busy_ || dapStage_ == DapStage::Idle
        || requestSequence != dapRequestSequence_) {
        // An answer the controller asked for (its own pause stackTrace, the
        // handshake) or one replaced by a newer question.
        return;
    }
    if (!success) {
        dapFail(message.isEmpty() ? tr("the adapter rejected %1").arg(command)
                                  : message);
        return;
    }

    const DapStage stage = dapStage_;
    switch (stage) {
    case DapStage::Threads:
        emit threadsReady(Dap::parseThreads(body));
        finish();
        return;
    case DapStage::StackTraceForCallStack:
        emit callStackReady(Dap::parseFrames(body));
        finish();
        return;
    case DapStage::StackTraceForLocals:
    case DapStage::StackTraceForRegisters: {
        dapFrames_ = Dap::parseFrames(body);
        const QList<int> frameIds = Dap::parseFrameIds(body);
        if (stage == DapStage::StackTraceForLocals && !dapFrames_.isEmpty()) {
            // The locals pane also keeps the frame list truthful, exactly as
            // the console path does in one batch.
            emit callStackReady(dapFrames_);
        }
        if (frameIds.isEmpty()) {
            if (stage == DapStage::StackTraceForLocals) {
                emit localsReady({});
            } else {
                emit registersReady({});
            }
            finish();
            return;
        }
        dapFrameIndex_ = frameLevel_ >= 0 && frameLevel_ < frameIds.size()
                             ? frameLevel_
                             : 0;
        dapStage_ = stage == DapStage::StackTraceForLocals
                        ? DapStage::ScopesForLocals
                        : DapStage::ScopesForRegisters;
        dapRequest(QStringLiteral("scopes"),
                   QJsonObject{{QStringLiteral("frameId"),
                                frameIds.at(dapFrameIndex_)}});
        return;
    }
    case DapStage::StackTraceForEvaluate: {
        const QList<int> frameIds = Dap::parseFrameIds(body);
        if (frameIds.isEmpty()) {
            dapFail(tr("the adapter returned no frame to evaluate in"));
            return;
        }
        const int index = frameLevel_ >= 0 && frameLevel_ < frameIds.size()
                              ? frameLevel_
                              : 0;
        dapStage_ = DapStage::Evaluate;
        dapRequest(QStringLiteral("evaluate"),
                   QJsonObject{{QStringLiteral("expression"), dapExpression_},
                               {QStringLiteral("frameId"),
                                frameIds.at(index)},
                               {QStringLiteral("context"),
                                QStringLiteral("watch")}});
        return;
    }
    case DapStage::ScopesForLocals: {
        const QList<Dap::Scope> scopes = Dap::parseScopes(body);
        int reference = -1;
        for (const Dap::Scope& scope : scopes) {
            const QString name = scope.name.toLower();
            if (scope.variablesReference > 0
                && (name.contains(QLatin1String("local"))
                    || name.contains(QLatin1String("argument"))
                    || name.contains(QLatin1String("variable")))) {
                reference = scope.variablesReference;
                break;
            }
        }
        if (reference < 0) {
            for (const Dap::Scope& scope : scopes) {
                if (scope.variablesReference > 0) {
                    reference = scope.variablesReference;
                    break;
                }
            }
        }
        if (reference < 0) {
            emit localsReady({});
            finish();
            return;
        }
        dapStage_ = DapStage::VariablesForLocals;
        dapRequest(QStringLiteral("variables"),
                   QJsonObject{{QStringLiteral("variablesReference"),
                                reference}});
        return;
    }
    case DapStage::ScopesForRegisters: {
        const QList<Dap::Scope> scopes = Dap::parseScopes(body);
        int reference = -1;
        for (const Dap::Scope& scope : scopes) {
            if (scope.variablesReference > 0
                && scope.name.contains(QLatin1String("register"),
                                       Qt::CaseInsensitive)) {
                reference = scope.variablesReference;
                break;
            }
        }
        if (reference < 0) {
            dapFail(tr("this adapter does not expose a register scope"));
            return;
        }
        dapStage_ = DapStage::VariablesForRegisters;
        dapRequest(QStringLiteral("variables"),
                   QJsonObject{{QStringLiteral("variablesReference"),
                                reference}});
        return;
    }
    case DapStage::VariablesForLocals:
    case DapStage::VariablesForRegisters: {
        QList<LightCpp::Plugin::DebugValue> values;
        const QList<Dap::Variable> variables = Dap::parseVariables(body);
        values.reserve(variables.size());
        for (const Dap::Variable& variable : variables) {
            values.append(variable.value);
        }
        if (stage == DapStage::VariablesForLocals) {
            emit localsReady(values);
        } else {
            emit registersReady(values);
        }
        finish();
        return;
    }
    case DapStage::Evaluate: {
        LightCpp::Plugin::DebugValue value = Dap::parseEvaluate(body);
        value.name = dapExpression_;
        emit evaluateReady(dapExpression_, {value});
        finish();
        return;
    }
    case DapStage::Idle:
        return;
    }
}

}  // namespace LightCpp::App
