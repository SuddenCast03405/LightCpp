// DebuggerController — implementation. See the header for the contract.

#include "LightCpp/App/DebuggerController.hpp"

#include "LightCpp/App/Debug/DapProtocol.hpp"

#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QProcessEnvironment>
#include <QJsonArray>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

namespace {

using LightCpp::App::DebuggerController;
using LightCpp::App::DebugBreakpoint;

/// The file name fragment each backend is recognised by.
DebuggerController::Backend backendForPath(const QString& exePath)
{
    const QString name = QFileInfo(exePath).fileName().toLower();
    if (name.startsWith(QLatin1String("gdb"))) {
        return DebuggerController::Backend::Gdb;
    }
    if (name.startsWith(QLatin1String("lldb")) || name == QLatin1String("lldb-mi")) {
        return DebuggerController::Backend::Lldb;
    }
    if (name == QLatin1String("cdb.exe") || name == QLatin1String("cdb")
        || name.startsWith(QLatin1String("cdb"))) {
        return DebuggerController::Backend::Cdb;
    }
    return DebuggerController::Backend::Unknown;
}

/// Escapes a value for inclusion in a quoted GDB/MI string.
QString escapeMiString(const QString& value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return escaped;
}

/// MI string values escape backslashes and quotes; this undoes the common
/// subset GDB actually emits for file paths.
QString unescapeMi(const QString& value)
{
    QString out;
    out.reserve(value.size());
    for (int i = 0; i < value.size(); ++i) {
        const QChar ch = value.at(i);
        if (ch != QLatin1Char('\\') || i + 1 >= value.size()) {
            out.append(ch);
            continue;
        }
        const QChar next = value.at(++i);
        switch (next.unicode()) {
        case '\\': out.append(QLatin1Char('\\')); break;
        case '"':  out.append(QLatin1Char('"')); break;
        case 'n':  out.append(QLatin1Char('\n')); break;
        case 't':  out.append(QLatin1Char('\t')); break;
        default:   out.append(QLatin1Char('\\')).append(next); break;
        }
    }
    return out;
}

/// Normalise a debugger-reported path for comparison with editor paths:
/// forward slashes, lowercased drive letter matches whatever QFileInfo does.
QString normalizePath(const QString& path)
{
    QString normalized = QDir::fromNativeSeparators(path);
    // LLDB can report a Windows drive path even when a parser is exercised
    // off-host (for example by a cross-platform test fixture). Normalize that
    // spelling too, without changing legal backslashes in ordinary POSIX paths.
    if (normalized.size() >= 3
        && normalized.at(1) == QLatin1Char(':')
        && normalized.at(2) == QLatin1Char('\\')) {
        normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    }
    return normalized;
}

/// Drops repeated file:line entries, keeping first-seen order. The plant batch
/// and the set remembered for re-arming are both built from this list, so a
/// location the caller listed twice can never be planted twice and re-armed
/// once.
QList<DebugBreakpoint> uniqueLocations(const QList<DebugBreakpoint>& in)
{
    QList<DebugBreakpoint> out;
    out.reserve(in.size());
    QSet<QString> seen;
    for (const DebugBreakpoint& bp : in) {
        const QString key = LightCpp::App::breakpointLocation(bp);
        if (seen.contains(key)) {
            continue;
        }
        seen.insert(key);
        out.append(bp);
    }
    return out;
}

}  // namespace

namespace LightCpp::App {

DebuggerController::DebuggerController(QObject* parent) : QObject(parent) {}

DebuggerController::~DebuggerController()
{
    stop();
}

void DebuggerController::setDebuggerPath(const QString& path)
{
    if (debuggerPath_ == path) {
        return;
    }
    debuggerPath_ = path;
    backend_ = protocolKind_ == LightCpp::Plugin::DebugProtocolKind::Dap
                   ? Backend::Dap
                   : backendForPath(path);
}

void DebuggerController::setProtocolKind(LightCpp::Plugin::DebugProtocolKind kind)
{
    protocolKind_ = kind;
    backend_ = kind == LightCpp::Plugin::DebugProtocolKind::Dap
                   ? Backend::Dap
                   : backendForPath(debuggerPath_);
}

void DebuggerController::setProtocolAdapter(
    std::unique_ptr<LightCpp::Plugin::DebugProtocolAdapter> adapter)
{
    // A live session keeps the adapter it started with; replacing it midway
    // would split one packet stream between two framers.
    if (isRunning()) {
        return;
    }
    protocolAdapter_ = std::move(adapter);
}

QString DebuggerController::backendName() const
{
    switch (backend_) {
    case Backend::Gdb:   return QStringLiteral("GDB/MI");
    case Backend::Lldb:  return QStringLiteral("LLDB");
    case Backend::Cdb:   return QStringLiteral("cdb");
    case Backend::Dap:   return QStringLiteral("DAP");
    default:             return QStringLiteral("unknown");
    }
}

QString DebuggerController::backendKey() const
{
    switch (backend_) {
    case Backend::Gdb:   return QStringLiteral("gdb");
    case Backend::Lldb:  return QStringLiteral("lldb");
    case Backend::Cdb:   return QStringLiteral("cdb");
    case Backend::Dap:   return QStringLiteral("dap");
    default:             return {};
    }
}

bool DebuggerController::isSupportedDebugger(const QString& exePath)
{
    return backendForPath(exePath) != Backend::Unknown;
}

bool DebuggerController::start(const QString& exePath, const QString& workDir,
                               const QList<DebugBreakpoint>& breakpoints)
{
    if (isRunning()) {
        return true;  // one session at a time
    }
    const QList<DebugBreakpoint> toPlant = uniqueLocations(breakpoints);
    if (protocolKind_ == LightCpp::Plugin::DebugProtocolKind::Dap) {
        return startDap(exePath, workDir, {}, false, toPlant);
    }
    // The batch depends on the backend, and launch() only knows that after it
    // has validated the debugger path — so the commands are built inside the
    // shared helper, not here.
    return launch(exePath, workDir, toPlant, {});
}

bool DebuggerController::startAttached(const QString& exePath,
                                       const QString& workDir,
                                       const QStringList& attachCommands,
                                       bool resumeAfterAttach)
{
    if (isRunning()) {
        return true;
    }
    if (protocolKind_ == LightCpp::Plugin::DebugProtocolKind::Dap) {
        // DAP attach is a JSON request, not a console command list. The
        // caller supplies the arguments through startDap(); falling back to
        // an empty body still lets adapters that attach by `program` work.
        return startDap(exePath, workDir, dapSessionArguments_, true, {});
    }
    if (attachCommands.isEmpty()) {
        emit logLine(tr("this debugger cannot attach that way"));
        return false;
    }
    // Attach plants no breakpoints (nothing has run yet) and, for a live
    // process, resumes it — that is what "attach" means to a user who then
    // expects the program to keep going.
    //
    // Symbol search paths matter *more* when attaching (a core file's binary
    // is often not next to its debug info), and they are settable before the
    // file is loaded, so the symbol batch goes first.
    QStringList commands = LightCpp::Workbench::Debug::startupCommands(
        symbolBackend(backend_), symbolSettings_);
    commands.append(attachCommands);
    if (resumeAfterAttach) {
        commands << QStringLiteral("-exec-continue");
    }
    return launch(exePath, workDir, {}, commands);
}

bool DebuggerController::startDap(const QString& program, const QString& workDir,
                                  const QJsonObject& arguments, bool attach,
                                  const QList<DebugBreakpoint>& breakpoints)
{
    if (isRunning()) {
        return true;
    }
    // Adapter-specific statics first, caller arguments second: a profile says
    // which `type` its adapter expects, but an explicit argument must win.
    QJsonObject merged = dapLaunchDefaults_;
    for (auto it = arguments.begin(); it != arguments.end(); ++it) {
        merged.insert(it.key(), it.value());
    }
    merged.insert(QStringLiteral("request"),
                  attach ? QStringLiteral("attach") : QStringLiteral("launch"));
    if (!merged.contains(QStringLiteral("name"))) {
        merged.insert(QStringLiteral("name"), QStringLiteral("LightCpp"));
    }
    dapSessionArguments_ = merged;
    if (!program.isEmpty()
        && !dapSessionArguments_.contains(QStringLiteral("program"))) {
        dapSessionArguments_.insert(QStringLiteral("program"), program);
    }
    if (!workDir.isEmpty()
        && !dapSessionArguments_.contains(QStringLiteral("cwd"))) {
        dapSessionArguments_.insert(QStringLiteral("cwd"), workDir);
    }
    dapAttachSession_ = attach;
    return launch(program, workDir, uniqueLocations(breakpoints), {});
}

bool DebuggerController::launch(const QString& exePath, const QString& workDir,
                                const QList<DebugBreakpoint>& toPlant,
                                const QStringList& commands)
{
    const bool startFromCommands = !commands.isEmpty();
    const bool dap = backend_ == Backend::Dap;
    const QFileInfo debuggerInfo(debuggerPath_);
    if (debuggerPath_.isEmpty()
        || !debuggerInfo.isFile() || !debuggerInfo.isExecutable()
        || backend_ == Backend::Unknown) {
        emit logLine(tr("debugger not usable: %1")
                         .arg(QDir::toNativeSeparators(debuggerPath_)));
        return false;
    }
    const QFileInfo targetInfo(exePath);
    // A DAP target is often a script or a directory of sources rather than a
    // runnable image; only the console debuggers need an executable to load.
    const bool targetUsable = dap
        ? (exePath.isEmpty() || targetInfo.exists())
        : targetInfo.isFile() && targetInfo.isExecutable();
    if (!targetUsable) {
        emit logLine(tr("debug target not found: %1")
                         .arg(QDir::toNativeSeparators(exePath)));
        return false;
    }

    exePath_ = exePath;
    sessionBackend_ = backend_;
    paused_ = false;
    executionCommandPending_ = false;
    startFailed_ = false;
    outputBuffer_.clear();
    pendingCdbBreakpoint_ = false;
    pendingCommands_.clear();
    armed_.clear();
    pendingBreakpointOperations_.clear();
    nextMiToken_ = 1;
    resetDapState();
    dapPort_ = 0;
    if (dap && dapTransport_ == DapTransport::Tcp) {
        // The adapter cannot pick a port the host can find out about without
        // parsing vendor-specific banners, so the host picks a free one and
        // hands it over through `{dapPort}`.
        QTcpServer probe;
        if (!probe.listen(QHostAddress::LocalHost, 0)) {
            emit logLine(tr("could not reserve a DAP port: %1")
                             .arg(probe.errorString()));
            return false;
        }
        dapPort_ = probe.serverPort();
        probe.close();
    }
    // An attach batch is the plugin's list and is used as given, except for
    // the symbol layer: its switches are the host's, and they must be in
    // effect before the target exists so the first frame already prints
    // readably.
    pendingCommands_ = dap
        ? QStringList()
        : (startFromCommands ? symbolStartupCommands() + commands
                             : startCommands(toPlant));

    process_ = new QProcess(this);
    process_->setProcessChannelMode(QProcess::MergedChannels);
    // The debugger usually lives in a toolchain directory whose DLLs must be
    // resolvable (MSYS2 gdb needs its siblings).
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString debuggerDir = QFileInfo(debuggerPath_).absolutePath();
    env.insert(QStringLiteral("PATH"),
               debuggerDir + QDir::listSeparator() + env.value(QStringLiteral("PATH")));
    // User environment comes last: an explicit value from the settings page
    // must be able to replace what the debugger inherited.
    for (const auto& entry : std::as_const(environment_)) {
        if (!entry.first.trimmed().isEmpty()) {
            env.insert(entry.first.trimmed(), entry.second);
        }
    }
    process_->setProcessEnvironment(env);
    if (!workDir.isEmpty()) {
        process_->setWorkingDirectory(workDir);
    }

    connect(process_, &QProcess::readyRead,
            this, &DebuggerController::onReadyRead);
    connect(process_, &QProcess::errorOccurred,
            this, [this](QProcess::ProcessError error) {
        // A process from an earlier session must never touch this one.
        if (process_ == nullptr || process_ != sender()) {
            return;
        }
        if (error == QProcess::FailedToStart) {
            emit logLine(tr("failed to start debugger: %1").arg(debuggerPath_));
            // Delivered from *inside* start(): tearing the process down here
            // would free process_ while start() is still on the stack (and
            // stop() would then be reached with a null member on the very
            // next line of start()). Record the failure and let start() —
            // which regains control immediately after the signal returns —
            // do the cleanup.
            startFailed_ = true;
            running_ = false;
        }
    });
    connect(process_, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        if (process_ == nullptr || process_ != sender()) {
            return;  // a session that was already replaced or discarded
        }
        closeDapSocket();
        process_->deleteLater();
        process_ = nullptr;
        running_ = false;
        paused_ = false;
        executionCommandPending_ = false;
        outputBuffer_.clear();
        pendingCdbBreakpoint_ = false;
        pendingCommands_.clear();
        armed_.clear();
        pendingBreakpointOperations_.clear();
        resetDapState();
        sessionBackend_ = Backend::Unknown;
        emit stopped();
    });

    running_ = true;
    emit logLine(tr("--- %1 debugging %2 ---")
                     .arg(backendName(), QDir::toNativeSeparators(exePath)));

    QStringList arguments;
    // A plugin may have named the arguments for this debugger. When it has,
    // they replace the built-in prefix — the target path is still appended
    // here, so a plugin never needs to know what is being debugged.
    const bool pluginArguments = !launchArguments_.isEmpty();
    switch (sessionBackend_) {
    case Backend::Dap:
        // The plugin's launchArguments describe how to start the adapter
        // itself. The program under test travels in the DAP `launch` body,
        // not on this command line.
        arguments.reserve(launchArguments_.size());
        for (const QString& argument : launchArguments_) {
            arguments.append(expandDapArgument(argument));
        }
        arguments.append(extraLaunchArguments_);
        break;
    case Backend::Gdb:
        if (pluginArguments) {
            arguments = launchArguments_;
        } else {
            arguments << QStringLiteral("--interpreter=mi2")
                      << QStringLiteral("--quiet");
        }
        // Options from the settings page are still debugger options, so they
        // must come before the program path — everything after it is the
        // inferior's argv.
        arguments.append(extraLaunchArguments_);
        arguments << exePath;
        break;
    case Backend::Lldb:
        if (pluginArguments) {
            arguments = launchArguments_;
        }
        arguments.append(extraLaunchArguments_);
        arguments << exePath;
        // LLDB's Windows backend needs the debugger process to own a console
        // when it creates the debuggee; launched from a GUI process (no
        // console at all) CreateProcess fails with "The parameter is
        // incorrect". Grant a console but keep its window hidden.
#ifdef Q_OS_WIN
        process_->setCreateProcessArgumentsModifier(
            [](QProcess::CreateProcessArguments* args) {
                args->flags |= 0x08000000;  // CREATE_NO_WINDOW
            });
#endif
        break;
    case Backend::Cdb:
        // -lines: source-line breakpoints; -y: symbol path from _NT_SYMBOL_PATH
        // (left alone — local builds are debugged without a symbol server).
        if (pluginArguments) {
            arguments = launchArguments_;
        } else {
            arguments << QStringLiteral("-lines");
        }
        arguments.append(extraLaunchArguments_);
        arguments << exePath;
        break;
    default:
        break;
    }

    process_->start(debuggerPath_, arguments);
    // FailedToStart is delivered asynchronously on POSIX but can be raised
    // synchronously on Windows. Give QProcess a short bounded window to
    // report an immediate launch failure so start() has consistent semantics
    // on both families without waiting for the debugger to finish loading.
    process_->waitForStarted(250);
    if (startFailed_ || process_->state() == QProcess::NotRunning) {
        // Nothing came up. Leaving process_ (and the pending command batch)
        // behind used to poison the next session: the dead QProcess stayed
        // connected and the stale handlers acted on whatever process the
        // next start() installed.
        return abortStart();
    }

    if (dap) {
        // No console batch: the DAP handshake starts with `initialize`, and
        // started() is announced once configurationDone has been answered.
        armed_ = toPlant;
        if (dapTransport_ == DapTransport::Tcp) {
            connectDapSocket();
        } else {
            beginDapSession();
        }
        return true;
    }
    // The initial command batch (breakpoints + run). QProcess buffers writes
    // made before the process actually starts, so sending now is safe.
    for (const QString& command : std::as_const(pendingCommands_)) {
        process_->write((command + QLatin1Char('\n')).toUtf8());
    }
    pendingCommands_.clear();
    // From here on these are the breakpoints the session believes are armed.
    // cdb and LLDB can only clear all of them, so this list is what a single
    // removal re-arms afterwards.
    armed_ = startFromCommands ? QList<DebugBreakpoint>() : toPlant;
    emit started();
    return true;
}

void DebuggerController::stop()
{
    if (process_ == nullptr) {
        return;
    }
    // Same teardown discipline as GitClient: disconnect our handlers first,
    // then quit/kill synchronously so no lambda can touch a dead pointer.
    const bool wasRunning = running_;
    process_->disconnect(this);
    if (process_->state() != QProcess::NotRunning) {
        if (sessionBackend_ == Backend::Dap) {
            // Ask the adapter to detach first; `disconnect` lets it kill the
            // debuggee. Adapters that do not answer still get the process
            // killed by discardProcess() below.
            const QJsonObject arguments{
                {QStringLiteral("terminateDebuggee"), true},
            };
            const QByteArray packet =
                protocolAdapter_ != nullptr
                    ? protocolAdapter_->encodeRequest(QStringLiteral("disconnect"),
                                                      arguments, nextDapSequence_)
                    : Dap::encodeRequest(QStringLiteral("disconnect"), arguments,
                                         nextDapSequence_);
            ++nextDapSequence_;
            writeDapPacket(packet);
            if (dapSocket_ != nullptr
                && dapSocket_->state() == QAbstractSocket::ConnectedState) {
                dapSocket_->waitForBytesWritten(200);
            } else {
                process_->waitForBytesWritten(200);
            }
            process_->waitForFinished(500);
        } else {
            process_->write((quitCommand() + QLatin1Char('\n')).toUtf8());
            process_->waitForFinished(2000);
        }
    }
    discardProcess();
    running_ = false;
    paused_ = false;
    executionCommandPending_ = false;
    pendingCommands_.clear();
    outputBuffer_.clear();
    pendingCdbBreakpoint_ = false;
    armed_.clear();  // the debugger took the breakpoints with it
    pendingBreakpointOperations_.clear();
    resetDapState();
    sessionBackend_ = Backend::Unknown;
    emit logLine(tr("--- debug session ended ---"));
    // The finished handler above is disconnected, so a manual stop would
    // otherwise never announce its own end — anything keyed on stopped()
    // (action states, the console input field) would stay live.
    if (wasRunning) {
        emit stopped();
    }
}

void DebuggerController::discardProcess()
{
    closeDapSocket();
    if (process_ == nullptr) {
        return;
    }
    process_->disconnect(this);
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(2000);
    }
    process_->deleteLater();
    process_ = nullptr;
    outputBuffer_.clear();
    pendingCdbBreakpoint_ = false;
    pendingCommands_.clear();
    resetDapState();
    sessionBackend_ = Backend::Unknown;
}

bool DebuggerController::abortStart()
{
    // start() had already announced the session and armed the process, so
    // both have to be taken back. stopped() is emitted for the same reason
    // the old code did: listeners were told a session was under way.
    discardProcess();
    running_ = false;
    paused_ = false;
    executionCommandPending_ = false;
    pendingCommands_.clear();
    armed_.clear();  // nothing was planted if the debugger never came up
    pendingBreakpointOperations_.clear();
    resetDapState();
    emit logLine(tr("debugger did not start"));
    emit stopped();
    return false;
}

bool DebuggerController::isRunning() const
{
    return running_ && process_ != nullptr
           && process_->state() != QProcess::NotRunning;
}

void DebuggerController::addBreakpoint(const DebugBreakpoint& bp)
{
    if (!isRunning()) {
        return;
    }
    const QString key = breakpointLocation(bp);
    for (const DebugBreakpoint& armed : std::as_const(armed_)) {
        if (breakpointLocation(armed) == key) {
            // Already planted. cdb answers "breakpoint N redefined" and LLDB
            // would quietly create a twin numbering, so refuse up front.
            return;
        }
    }
    if (sessionBackend_ == Backend::Dap) {
        armed_.append(bp);
        sendDapBreakpointsFor(bp.filePath);
        return;
    }
    if (sessionBackend_ == Backend::Gdb) {
        // MI commands are asynchronous. Do not advertise the breakpoint as
        // armed until GDB acknowledges this exact command token.
        for (auto it = pendingBreakpointOperations_.cbegin();
             it != pendingBreakpointOperations_.cend(); ++it) {
            if (it.value().kind == PendingBreakpointKind::Add
                && breakpointLocation(it.value().breakpoint) == key) {
                return;
            }
        }
        const quint64 token = nextMiToken_++;
        pendingBreakpointOperations_.insert(
            token, {PendingBreakpointKind::Add, bp});
        writeCommand(QString::number(token)
                     + addBreakpointCommand(sessionBackend_, bp));
        return;
    }
    writeCommand(addBreakpointCommand(sessionBackend_, bp));
    armed_.append(bp);
}

void DebuggerController::removeBreakpoint(const DebugBreakpoint& bp)
{
    if (!isRunning()) {
        return;
    }
    const QString key = breakpointLocation(bp);
    for (qsizetype i = 0; i < armed_.size(); ++i) {
        if (breakpointLocation(armed_.at(i)) != key) {
            continue;
        }
        if (sessionBackend_ == Backend::Dap) {
            const QString filePath = armed_.at(i).filePath;
            armed_.removeAt(i);
            sendDapBreakpointsFor(filePath);
            return;
        }
        if (sessionBackend_ == Backend::Gdb) {
            // Keep the old state until GDB confirms the location was cleared.
            const quint64 token = nextMiToken_++;
            const QStringList commands =
                removeBreakpointCommands(sessionBackend_, bp, armed_);
            if (commands.isEmpty()) {
                return;
            }
            pendingBreakpointOperations_.insert(
                token, {PendingBreakpointKind::Remove, bp});
            writeCommand(QString::number(token) + commands.first());
            return;
        }
        armed_.removeAt(i);
        for (const QString& command :
             removeBreakpointCommands(sessionBackend_, bp, armed_)) {
            writeCommand(command);
        }
        return;
    }
    // Not one of ours: there is nothing to take back. Writing a delete anyway
    // is exactly how "remove one breakpoint" used to become "remove them all".
}

void DebuggerController::cont()
{
    if (isRunning() && paused_ && !executionCommandPending_) {
        if (sessionBackend_ == Backend::Dap) {
            sendDapExecution(QStringLiteral("continue"));
            return;
        }
        if (sessionBackend_ == Backend::Gdb) {
            executionCommandPending_ = true;
        }
        writeCommand(contCommand());
        if (sessionBackend_ != Backend::Gdb) {
            // LLDB and cdb do not currently expose a parsed async MI-style
            // running record, so retain their optimistic state transition.
            paused_ = false;
            emit resumed();
        }
    }
}

void DebuggerController::stepOver()
{
    if (isRunning() && paused_ && !executionCommandPending_) {
        if (sessionBackend_ == Backend::Dap) {
            sendDapExecution(QStringLiteral("next"));
            return;
        }
        if (sessionBackend_ == Backend::Gdb) {
            executionCommandPending_ = true;
        }
        writeCommand(stepOverCommand());
        if (sessionBackend_ != Backend::Gdb) {
            paused_ = false;
            emit resumed();
        }
    }
}

void DebuggerController::stepInto()
{
    if (isRunning() && paused_ && !executionCommandPending_) {
        if (sessionBackend_ == Backend::Dap) {
            sendDapExecution(QStringLiteral("stepIn"));
            return;
        }
        if (sessionBackend_ == Backend::Gdb) {
            executionCommandPending_ = true;
        }
        writeCommand(stepIntoCommand());
        if (sessionBackend_ != Backend::Gdb) {
            paused_ = false;
            emit resumed();
        }
    }
}

void DebuggerController::stepOut()
{
    if (isRunning() && paused_ && !executionCommandPending_) {
        if (sessionBackend_ == Backend::Dap) {
            sendDapExecution(QStringLiteral("stepOut"));
            return;
        }
        if (sessionBackend_ == Backend::Gdb) {
            executionCommandPending_ = true;
        }
        writeCommand(stepOutCommand());
        if (sessionBackend_ != Backend::Gdb) {
            paused_ = false;
            emit resumed();
        }
    }
}

void DebuggerController::interrupt(const QString& interruptCommand)
{
    if (!isRunning()) {
        return;
    }
    if (paused_) {
        // Already stopped: "Pause" on a paused target is a no-op, not an
        // error. Sending it anyway makes gdb print ^error and the user sees
        // a failure they did not cause.
        return;
    }
    // Deliberately not gated on executionCommandPending_: while the target
    // runs a continue/step is *always* pending, and that is exactly the state
    // Pause is for. GDB/MI handles the interrupt out of band once mi-async is
    // on (set at session start); LLDB and cdb read their consoles throughout.
    emit logLine(tr("interrupt requested"));
    if (sessionBackend_ == Backend::Dap) {
        // DAP has its own `pause` request, so no plugin-supplied console
        // command is involved and an empty one is not an error.
        QJsonObject arguments;
        if (dapThreadId_ > 0) {
            arguments.insert(QStringLiteral("threadId"), dapThreadId_);
        }
        sendDapRequest(QStringLiteral("pause"), arguments);
        return;
    }
    if (interruptCommand.isEmpty()) {
        return;
    }
    writeCommand(interruptCommand);
}

void DebuggerController::writeCommand(const QString& command)
{
    if (sessionBackend_ == Backend::Dap) {
        // The console is still useful on a DAP session: the command the user
        // types is the request name and travels as a request with no body.
        if (!command.isEmpty()) {
            sendDapRequest(command);
        }
        return;
    }
    if (process_ != nullptr
        && process_->state() != QProcess::NotRunning) {
        process_->write((command + QLatin1Char('\n')).toUtf8());
    }
}

// ---------------------------------------------------------------------------
// Per-backend command dialects
// ---------------------------------------------------------------------------

QString breakpointLocation(const DebugBreakpoint& bp)
{
    // Forward slashes for the Unix-ish backends, native separators for cdb;
    // all of them accept forward slashes, so keep one form.
    return normalizePath(bp.filePath) + QLatin1Char(':')
           + QString::number(bp.line + 1);
}

QString addBreakpointCommand(DebuggerController::Backend backend,
                             const DebugBreakpoint& bp)
{
    switch (backend) {
    case DebuggerController::Backend::Gdb:
        return QStringLiteral("-break-insert \"%1\"")
            .arg(escapeMiString(breakpointLocation(bp)));
    case DebuggerController::Backend::Cdb:
        return QStringLiteral("bp `%1`").arg(breakpointLocation(bp));
    case DebuggerController::Backend::Lldb:
        // LLDB sets by file *name* and line number, not by path:line.
        return QStringLiteral("breakpoint set --file \"%1\" --line %2")
            .arg(QFileInfo(bp.filePath).fileName())
            .arg(bp.line + 1);
    default:
        return {};
    }
}

QStringList removeBreakpointCommands(DebuggerController::Backend backend,
                                     const DebugBreakpoint& target,
                                     const QList<DebugBreakpoint>& stillArmed)
{
    switch (backend) {
    case DebuggerController::Backend::Gdb:
        // GDB's console has delete-by-location, so one command is enough and
        // no other breakpoint is touched.
        return {QStringLiteral("-interpreter-exec console \"%1\"")
                .arg(escapeMiString(QStringLiteral("clear %1")
                                        .arg(breakpointLocation(target))))};
    case DebuggerController::Backend::Cdb:
    case DebuggerController::Backend::Lldb: {
        // Neither backend can delete one breakpoint from a location, and
        // neither can be told which id belongs to it:
        //   cdb  — `bc` only takes ids, and a source-line breakpoint's id is
        //          never printed: `bp` says nothing when it succeeds, `bl`
        //          shows the symbol (`msvcprog!main+0x4`) and `.bpcmds` shows
        //          an address, so the location cannot be mapped back to an id.
        //   lldb — `breakpoint delete <file>.<line>` looks like an id but is
        //          not: it answers "0 breakpoints deleted" and leaves the
        //          breakpoint armed, which is what this code used to send.
        // So: clear everything, then re-arm what is still supposed to be
        // there. Getting `stillArmed` wrong here silently drops breakpoints.
        QStringList commands;
        commands << (backend == DebuggerController::Backend::Cdb
                         ? QStringLiteral("bc *")
                         : QStringLiteral("breakpoint delete -f"));
        for (const DebugBreakpoint& bp : stillArmed) {
            commands << addBreakpointCommand(backend, bp);
        }
        return commands;
    }
    default:
        return {};
    }
}

QStringList DebuggerController::startCommands(
    const QList<DebugBreakpoint>& breakpoints) const
{
    // The symbol layer's switches, for this session's backend (empty for DAP
    // and for settings a backend has no equivalent of).
    const QStringList symbols = symbolStartupCommands();
    QStringList commands;
    switch (sessionBackend_) {
    case Backend::Gdb:
        // Negotiate the charset before anything else: the rest of this batch
        // carries file paths as UTF-8 bytes, and GDB otherwise decodes its
        // input in the host locale charset (GBK on zh-CN Windows), so a
        // Chinese path would never match and the breakpoint never plants.
        // With UTF-8 on both sides paths round-trip and the console stream
        // decodes as UTF-8 (see onReadyRead). QProcess queues these lines in
        // order and GDB executes them one at a time, so the setting is in
        // effect for every command below.
        commands << QStringLiteral("-gdb-set charset UTF-8");
        // Async mode so the Pause button can reach a running target. Measured
        // on gdb 15.1: without it `-exec-interrupt` written while the program
        // runs produces no record at all. It has to be set before the first
        // run, hence its place here rather than with the interrupt itself.
        commands << QStringLiteral("-gdb-set mi-async on");
        // Path rewriting and the display switches go after the charset (they
        // carry paths too) and before the run: a pretty-printer enabled once
        // the target stopped would leave the first frame's tree in raw form.
        commands << symbols;
        for (const DebugBreakpoint& bp : breakpoints) {
            commands << addBreakpointCommand(Backend::Gdb, bp);
        }
        commands << QStringLiteral("-exec-run");
        break;
    case Backend::Lldb:
        commands << symbols;
        for (const DebugBreakpoint& bp : breakpoints) {
            commands << addBreakpointCommand(Backend::Lldb, bp);
        }
        // "run" would give the debuggee LLDB's own stdio handles, and LLDB's
        // Windows launcher fails with "The parameter is incorrect" when those
        // handles are pipes/files — always the case when launched from a GUI
        // process. Redirecting the debuggee's stdio explicitly (NUL device)
        // avoids the inherited-handle path entirely; the target's own output
        // is not captured per-target then, which matches every other backend
        // showing the console stream in the Debug channel instead.
        commands << QStringLiteral("process launch -i NUL -o NUL -e NUL");
        break;
    case Backend::Cdb:
        // Source-line display must be ON for position reports; the debugger
        // was started with -lines and .lines is a *toggle*, so re-issuing
        // ".lines" would switch it back off — ".lines -e" is idempotent.
        // `bp `file:line`` plants each breakpoint.
        commands << QStringLiteral(".lines -e");
        // natvis is loaded before `g` there: cdb's console only reads the
        // next line once the target stops, and by then the IDE is already
        // asking for variables.
        commands << symbols;
        for (const DebugBreakpoint& bp : breakpoints) {
            commands << addBreakpointCommand(Backend::Cdb, bp);
        }
        commands << QStringLiteral("g");
        break;
    default:
        break;
    }
    return commands;
}

QStringList DebuggerController::symbolStartupCommands() const
{
    const LightCpp::Workbench::Debug::Backend backend =
        symbolBackend(sessionBackend_);
    if (backend == LightCpp::Workbench::Debug::Backend::Unknown) {
        return {};
    }
    return LightCpp::Workbench::Debug::startupCommands(backend,
                                                       symbolSettings_);
}

QString DebuggerController::contCommand() const
{
    switch (sessionBackend_) {
    case Backend::Gdb:  return QStringLiteral("-exec-continue");
    case Backend::Cdb:  return QStringLiteral("g");
    default:            return QStringLiteral("continue");
    }
}

QString DebuggerController::stepOverCommand() const
{
    switch (sessionBackend_) {
    case Backend::Gdb:  return QStringLiteral("-exec-next");
    case Backend::Cdb:  return QStringLiteral("p");
    default:            return QStringLiteral("thread step-over");
    }
}

QString DebuggerController::stepIntoCommand() const
{
    switch (sessionBackend_) {
    case Backend::Gdb:  return QStringLiteral("-exec-step");
    case Backend::Cdb:  return QStringLiteral("t");
    default:            return QStringLiteral("thread step-in");
    }
}

QString DebuggerController::stepOutCommand() const
{
    switch (sessionBackend_) {
    case Backend::Gdb:  return QStringLiteral("-exec-finish");
    case Backend::Cdb:  return QStringLiteral("gu");
    default:            return QStringLiteral("thread step-out");
    }
}

QString DebuggerController::quitCommand() const
{
    switch (sessionBackend_) {
    case Backend::Gdb:  return QStringLiteral("-gdb-exit");
    case Backend::Cdb:  return QStringLiteral("q");
    default:            return QStringLiteral("quit");
    }
}

// ---------------------------------------------------------------------------
// Output handling
// ---------------------------------------------------------------------------

void DebuggerController::onReadyRead()
{
    if (process_ == nullptr) {
        return;
    }
    QIODevice* source = qobject_cast<QIODevice*>(sender());
    if (source == nullptr) {
        source = process_;
    }
    const QByteArray chunk = source->readAll();
    if (sessionBackend_ == Backend::Dap) {
        if (source == dapChildSocket_) {
            if (!dapChildAdapter_) {
                dapChildAdapter_ = std::make_unique<Dap::ProtocolAdapter>();
            }
            for (const LightCpp::Plugin::DebugProtocolEvent& event :
                 dapChildAdapter_->decodeStream(chunk)) {
                if (dapChildActive_) {
                    handleDapMessage(event);
                }
            }
            return;
        }
        if (source == dapSocket_) {
            if (protocolAdapter_ != nullptr) {
                for (const LightCpp::Plugin::DebugProtocolEvent& event :
                     protocolAdapter_->decodeStream(chunk)) {
                    // The parent socket stays live for reverse requests
                    // (another target may ask to be started); its ordinary
                    // events belong to the placeholder session.
                    if (event.kind
                            == LightCpp::Plugin::DebugProtocolMessageKind::Request
                        || !dapChildActive_) {
                        handleDapMessage(event);
                    }
                }
            }
            return;
        }
        if (protocolAdapter_ != nullptr) {
            for (const LightCpp::Plugin::DebugProtocolEvent& event :
                 protocolAdapter_->decodeStream(chunk)) {
                handleDapMessage(event);
            }
        }
        return;
    }
    if (source != process_) {
        return;
    }
    outputBuffer_ += chunk;
    // Decode in the charset the backend actually speaks: GDB negotiated
    // UTF-8 at startup (-gdb-set charset UTF-8 in startCommands) and LLDB
    // emits UTF-8 natively, so their streams must not go through
    // fromLocal8Bit — on a zh-CN Windows that would garble every Chinese
    // path and break the frame->editor match. cdb reports in the console
    // codepage, which is exactly what fromLocal8Bit decodes.
    const bool utf8Output =
        sessionBackend_ == Backend::Gdb || sessionBackend_ == Backend::Lldb;
    const auto decode = [utf8Output](const QByteArray& bytes) {
        return utf8Output ? QString::fromUtf8(bytes)
                          : QString::fromLocal8Bit(bytes);
    };
    // Drain every complete line; one chunk can carry several MI records and
    // gdb stays quiet after "*running", so leftovers would never be seen.
    for (;;) {
        const qsizetype newline = outputBuffer_.indexOf(u'\n');
        if (newline < 0) {
            break;
        }
        QString line = decode(outputBuffer_.left(newline));
        outputBuffer_.remove(0, newline + 1);
        handleLine(line.remove(QLatin1Char('\r')));
    }
    // No complete line yet — but a prompt (cdb's `0:000>`, lldb's `(lldb)`)
    // ends a chunk without a newline; flush it as a line.
    const QString pending = decode(outputBuffer_);
    if (pending.contains(QLatin1String("0:000>"))
        || pending.contains(QLatin1String("(lldb)"))) {
        outputBuffer_.clear();
        handleLine(pending);
    }
}

void DebuggerController::handleLine(const QString& line)
{
    // The raw record is for the console window only.
    emit rawLine(line);
    // Everything *except* GDB's console records goes out unchanged: MI results
    // (^done, *stopped, =thread-created) and the classic consoles' plain text
    // are already readable, and the inspector's answers are built from them.
    // GDB's ~"..." records are the ones that need unwrapping, and
    // handleGdbLine() emits them itself — sending them here as well is what
    // duplicated every console line.
    const bool gdbConsoleRecord = sessionBackend_ == Backend::Gdb
                                  && (line.startsWith(QLatin1String("~\""))
                                      || line.startsWith(QLatin1String("@\"")));
    if (!gdbConsoleRecord) {
        emit logLine(line);
    }
    switch (sessionBackend_) {
    case Backend::Gdb:  handleGdbLine(line); break;
    case Backend::Lldb: handleLldbLine(line); break;
    case Backend::Cdb:  handleCdbLine(line); break;
    default:            break;
    }
}

QString DebuggerController::expandDapArgument(const QString& argument) const
{
    QString expanded = argument;
    expanded.replace(QStringLiteral("{dapPort}"), QString::number(dapPort_));
    expanded.replace(QStringLiteral("{dapHost}"), QStringLiteral("127.0.0.1"));
    return expanded;
}

void DebuggerController::writeDapPacket(const QByteArray& packet)
{
    if (dapChildActive_ && dapChildSocket_ != nullptr
        && dapChildSocket_->state() == QAbstractSocket::ConnectedState) {
        dapChildSocket_->write(packet);
        dapChildSocket_->flush();
        return;
    }
    if (dapSocket_ != nullptr
        && dapSocket_->state() == QAbstractSocket::ConnectedState) {
        dapSocket_->write(packet);
        dapSocket_->flush();
        return;
    }
    if (process_ != nullptr && process_->state() != QProcess::NotRunning) {
        process_->write(packet);
    }
}

void DebuggerController::closeDapSocket()
{
    closeDapChildSocket();
    if (dapSocket_ == nullptr) {
        return;
    }
    dapSocket_->disconnect(this);
    dapSocket_->abort();
    dapSocket_->deleteLater();
    dapSocket_ = nullptr;
}

void DebuggerController::closeDapChildSocket()
{
    dapChildActive_ = false;
    dapChildAdapter_.reset();
    if (dapChildSocket_ == nullptr) {
        return;
    }
    dapChildSocket_->disconnect(this);
    dapChildSocket_->abort();
    dapChildSocket_->deleteLater();
    dapChildSocket_ = nullptr;
}

void DebuggerController::connectDapSocket()
{
    closeDapSocket();
    dapSocket_ = new QTcpSocket(this);
    connect(dapSocket_, &QTcpSocket::connected, this, [this] {
        if (dapSocket_ == nullptr || dapSocket_ != sender() || !running_) {
            return;
        }
        beginDapSession();
    });
    connect(dapSocket_, &QTcpSocket::readyRead, this,
            &DebuggerController::onReadyRead);
    connect(dapSocket_, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                if (!running_ || dapInitialized_ || dapSocket_ == nullptr
                    || dapSocket_ != sender()) {
                    return;
                }
                // The adapter may still be starting; retry until the process
                // either listens or exits.
                QTimer::singleShot(100, this, [this] {
                    if (running_ && !dapInitialized_
                        && dapSocket_ != nullptr
                        && dapSocket_->state()
                               == QAbstractSocket::UnconnectedState) {
                        dapSocket_->connectToHost(QHostAddress::LocalHost,
                                                  dapPort_);
                    }
                });
            });
    dapSocket_->connectToHost(QHostAddress::LocalHost, dapPort_);
}

// ---------------------------------------------------------------------------
// DAP session
// ---------------------------------------------------------------------------

void DebuggerController::beginDapSession()
{
    if (!protocolAdapter_) {
        protocolAdapter_ = std::make_unique<Dap::ProtocolAdapter>();
    }
    sendDapRequest(QStringLiteral("initialize"), initializeArguments());
}

QJsonObject DebuggerController::initializeArguments() const
{
    return {
        {QStringLiteral("clientID"), QStringLiteral("lightcpp")},
        {QStringLiteral("clientName"), QStringLiteral("LightCpp")},
        {QStringLiteral("adapterID"),
         dapAdapterId_.isEmpty() ? QStringLiteral("lightcpp") : dapAdapterId_},
        {QStringLiteral("pathFormat"), QStringLiteral("path")},
        // Every editor coordinate in this repository is 0-based; asking for
        // the default (1-based) is what lets parseFrames() own the shift.
        {QStringLiteral("linesStartAt1"), true},
        {QStringLiteral("columnsStartAt1"), true},
        {QStringLiteral("supportsVariableType"), true},
        {QStringLiteral("supportsVariablePaging"), false},
        {QStringLiteral("supportsRunInTerminalRequest"), false},
        {QStringLiteral("supportsStartDebuggingRequest"), true},
    };
}

qint64 DebuggerController::sendDapRequest(const QString& command,
                                          const QJsonObject& arguments)
{
    if (sessionBackend_ != Backend::Dap) {
        return 0;
    }
    const qint64 sequence = nextDapSequence_++;
    const QByteArray packet =
        protocolAdapter_ != nullptr
            ? protocolAdapter_->encodeRequest(command, arguments, sequence)
            : Dap::encodeRequest(command, arguments, sequence);
    writeDapPacket(packet);
    dapPendingRequests_.insert(sequence, command);
    emit logLine(tr("DAP %1").arg(command));
    return sequence;
}

void DebuggerController::handleDapMessage(
    const LightCpp::Plugin::DebugProtocolEvent& message)
{
    using LightCpp::Plugin::DebugProtocolMessageKind;
    if (message.kind == DebugProtocolMessageKind::Response) {
        handleDapResponse(message);
    } else if (message.kind == DebugProtocolMessageKind::Request) {
        handleDapReverseRequest(message);
    } else if (!message.event.isEmpty()) {
        handleDapEvent(message);
    }
}

void DebuggerController::respondToDapRequest(
    const LightCpp::Plugin::DebugProtocolEvent& message, bool success,
    const QString& error)
{
    QJsonObject response{
        {QStringLiteral("seq"), static_cast<double>(nextDapSequence_++)},
        {QStringLiteral("type"), QStringLiteral("response")},
        {QStringLiteral("request_seq"), static_cast<double>(message.sequence)},
        {QStringLiteral("success"), success},
        {QStringLiteral("command"), message.command},
    };
    if (!error.isEmpty()) {
        response.insert(QStringLiteral("message"), error);
    }
    if (dapSocket_ != nullptr
        && dapSocket_->state() == QAbstractSocket::ConnectedState) {
        dapSocket_->write(Dap::encodePacket(response));
        dapSocket_->flush();
    }
}

void DebuggerController::handleDapReverseRequest(
    const LightCpp::Plugin::DebugProtocolEvent& message)
{
    if (message.command == QLatin1String("startDebugging")) {
        dapChildLaunchConfiguration_ =
            message.body.value(QStringLiteral("configuration")).toObject();
        const QString request =
            message.body.value(QStringLiteral("request")).toString();
        if (!request.isEmpty()) {
            dapChildLaunchRequest_ = request;
        }
        respondToDapRequest(message, true);
        connectDapChildSocket();
        return;
    }
    respondToDapRequest(message, false,
                        tr("unsupported reverse request: %1")
                            .arg(message.command));
}

void DebuggerController::connectDapChildSocket()
{
    closeDapChildSocket();
    dapChildSocket_ = new QTcpSocket(this);
    connect(dapChildSocket_, &QTcpSocket::connected, this, [this] {
        if (dapChildSocket_ == nullptr || dapChildSocket_ != sender()
            || !running_) {
            return;
        }
        beginDapChildSession();
    });
    connect(dapChildSocket_, &QTcpSocket::readyRead, this,
            &DebuggerController::onReadyRead);
    connect(dapChildSocket_, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                if (dapChildSocket_ != nullptr
                    && dapChildSocket_ == sender() && running_) {
                    emit logLine(tr("DAP target session failed to connect"));
                }
            });
    dapChildSocket_->connectToHost(QHostAddress::LocalHost, dapPort_);
}

void DebuggerController::beginDapChildSession()
{
    if (!dapChildAdapter_) {
        dapChildAdapter_ = std::make_unique<Dap::ProtocolAdapter>();
    }
    dapChildActive_ = true;
    nextDapSequence_ = 1;
    dapPendingRequests_.clear();
    dapInitialized_ = false;
    dapLaunchAnswered_ = false;
    dapInitializedEventSeen_ = false;
    dapBreakpointsSent_ = false;
    dapBreakpointsPending_ = 0;
    dapConfigurationDone_ = false;
    dapThreadId_ = 0;
    dapPauseRequest_ = 0;

    QJsonObject arguments = dapChildLaunchConfiguration_;
    arguments.insert(QStringLiteral("request"),
                     dapChildLaunchRequest_.isEmpty()
                         ? QStringLiteral("launch")
                         : dapChildLaunchRequest_);
    if (!arguments.contains(QStringLiteral("name"))) {
        arguments.insert(QStringLiteral("name"), QStringLiteral("LightCpp"));
    }
    dapSessionArguments_ = arguments;
    dapAttachSession_ = false;
    sendDapRequest(QStringLiteral("initialize"), initializeArguments());
}

void DebuggerController::handleDapResponse(
    const LightCpp::Plugin::DebugProtocolEvent& message)
{
    dapPendingRequests_.remove(message.requestSequence);
    emit dapResponse(message.requestSequence, message.command, message.success,
                     message.body, message.message);

    const QString& command = message.command;
    if (!message.success) {
        emit logLine(tr("DAP %1 failed: %2")
                         .arg(command,
                              message.message.isEmpty()
                                  ? tr("no reason given")
                                  : message.message));
        if (command == QLatin1String("initialize")
            || command == QLatin1String("launch")
            || command == QLatin1String("attach")) {
            // Without the handshake the session can never accept a request;
            // ending it is more honest than leaving the UI "running".
            stop();
        }
        return;
    }

    if (command == QLatin1String("initialize")) {
        dapInitialized_ = true;
        dapLaunchSent_ = true;
        sendDapRequest(dapAttachSession_ ? QStringLiteral("attach")
                                         : QStringLiteral("launch"),
                       dapSessionArguments_);
        return;
    }
    if (command == QLatin1String("launch")
        || command == QLatin1String("attach")) {
        dapLaunchAnswered_ = true;
        applyDapBreakpointsIfReady();
        return;
    }
    if (command == QLatin1String("setBreakpoints")) {
        if (dapBreakpointsPending_ > 0) {
            --dapBreakpointsPending_;
        }
        finishDapConfigurationIfReady();
        return;
    }
    if (command == QLatin1String("configurationDone")) {
        dapConfigurationDone_ = true;
        if (!dapSessionStarted_) {
            dapSessionStarted_ = true;
            paused_ = false;
            emit started();
        }
        return;
    }
    if (command == QLatin1String("continue")
        || command == QLatin1String("next")
        || command == QLatin1String("stepIn")
        || command == QLatin1String("stepOut")) {
        // Some adapters answer without a `continued` event. Releasing the
        // pending flag here keeps the Pause/Step actions usable either way.
        executionCommandPending_ = false;
        if (paused_) {
            paused_ = false;
            emit resumed();
        }
        return;
    }
    if (command == QLatin1String("pause")) {
        // The response only says the request was accepted; the stopped event
        // that follows carries the actual state change.
        return;
    }
    if (command == QLatin1String("stackTrace")
        && message.requestSequence == dapPauseRequest_) {
        dapPauseRequest_ = 0;
        const QList<LightCpp::Plugin::DebugFrame> frames =
            Dap::parseFrames(message.body);
        if (frames.isEmpty()) {
            emit paused(QString(), -1);
        } else {
            const LightCpp::Plugin::DebugFrame& top = frames.constFirst();
            emit paused(top.file, top.line);
        }
        return;
    }
}

void DebuggerController::handleDapEvent(
    const LightCpp::Plugin::DebugProtocolEvent& message)
{
    emit dapEvent(message.event, message.body);
    const QString& event = message.event;

    if (event == QLatin1String("initialized")) {
        dapInitializedEventSeen_ = true;
        applyDapBreakpointsIfReady();
        return;
    }
    if (event == QLatin1String("stopped")) {
        const Dap::Stopped stopped = Dap::parseStopped(message.body);
        if (stopped.threadId > 0) {
            dapThreadId_ = stopped.threadId;
        }
        executionCommandPending_ = false;
        paused_ = true;
        emit logLine(stopped.reason.isEmpty()
                         ? tr("paused")
                         : tr("paused (%1)").arg(stopped.reason));
        if (dapThreadId_ > 0) {
            // The stopped event names the thread but usually not the source
            // position; the innermost frame of a one-frame stackTrace does.
            dapPauseRequest_ = sendDapRequest(
                QStringLiteral("stackTrace"),
                QJsonObject{{QStringLiteral("threadId"), dapThreadId_},
                            {QStringLiteral("startFrame"), 0},
                            {QStringLiteral("levels"), 1}});
        } else {
            emit paused(QString(), -1);
        }
        return;
    }
    if (event == QLatin1String("continued")) {
        executionCommandPending_ = false;
        if (paused_) {
            paused_ = false;
            emit resumed();
        }
        return;
    }
    if (event == QLatin1String("terminated")
        || event == QLatin1String("exited")) {
        paused_ = false;
        executionCommandPending_ = false;
        emit logLine(tr("target exited"));
        return;
    }
    if (event == QLatin1String("output")) {
        const Dap::Output output = Dap::parseOutput(message.body);
        if (output.text.isEmpty()) {
            return;
        }
        if (output.isTargetOutput()) {
            emit targetOutput(output.text);
        } else {
            emit logLine(output.text.trimmed());
        }
        return;
    }
    if (event == QLatin1String("breakpoint")) {
        const QString reason =
            message.body.value(QStringLiteral("reason")).toString();
        emit logLine(tr("breakpoint %1").arg(reason));
        return;
    }
}

void DebuggerController::applyDapBreakpointsIfReady()
{
    if (dapBreakpointsSent_ || !dapInitialized_) {
        return;
    }
    // The spec says configuration happens after `initialized`; adapters that
    // skip that event still answer launch, and waiting forever would leave a
    // session that never plants anything.
    if (!dapInitializedEventSeen_ && !dapLaunchAnswered_) {
        return;
    }
    dapBreakpointsSent_ = true;

    QList<QPair<QString, QList<int>>> groups;
    for (const DebugBreakpoint& bp : std::as_const(armed_)) {
        bool added = false;
        for (auto& group : groups) {
            if (Dap::sameSource(group.first, bp.filePath)) {
                group.second.append(bp.line);
                added = true;
                break;
            }
        }
        if (!added) {
            groups.append({bp.filePath, {bp.line}});
        }
    }
    dapBreakpointsPending_ = static_cast<int>(groups.size());
    if (groups.isEmpty()) {
        finishDapConfigurationIfReady();
        return;
    }
    for (const auto& group : std::as_const(groups)) {
        sendDapRequest(QStringLiteral("setBreakpoints"),
                       Dap::setBreakpointsArguments(group.first, group.second));
    }
}

void DebuggerController::finishDapConfigurationIfReady()
{
    if (dapConfigurationDone_ || dapBreakpointsPending_ > 0) {
        return;
    }
    dapConfigurationDone_ = true;
    sendDapRequest(QStringLiteral("configurationDone"));
}

void DebuggerController::sendDapBreakpointsFor(const QString& filePath)
{
    if (!isDapSession() || !dapBreakpointsSent_) {
        // Until the initial batch has gone out, the armed list itself is the
        // source of truth and the pending apply will pick this change up.
        return;
    }
    sendDapRequest(QStringLiteral("setBreakpoints"),
                   Dap::setBreakpointsArguments(filePath,
                                                dapBreakpointLines(filePath)));
}

QList<int> DebuggerController::dapBreakpointLines(const QString& filePath) const
{
    QList<int> lines;
    for (const DebugBreakpoint& bp : std::as_const(armed_)) {
        if (Dap::sameSource(bp.filePath, filePath)) {
            lines.append(bp.line);
        }
    }
    return lines;
}

void DebuggerController::resetDapState()
{
    nextDapSequence_ = 1;
    dapPendingRequests_.clear();
    dapInitialized_ = false;
    dapLaunchSent_ = false;
    dapLaunchAnswered_ = false;
    dapInitializedEventSeen_ = false;
    dapBreakpointsSent_ = false;
    dapBreakpointsPending_ = 0;
    dapConfigurationDone_ = false;
    dapSessionStarted_ = false;
    dapThreadId_ = 0;
    dapPauseRequest_ = 0;
}

void DebuggerController::sendDapExecution(const QString& command)
{
    executionCommandPending_ = true;
    QJsonObject arguments;
    if (dapThreadId_ > 0) {
        arguments.insert(QStringLiteral("threadId"), dapThreadId_);
    }
    sendDapRequest(command, arguments);
}

void DebuggerController::handleGdbLine(const QString& line)
{
    // Console stream output: ~"text"
    if (line.startsWith(QLatin1String("~\""))) {
        const int end = line.lastIndexOf(QLatin1Char('"'));
        if (end > 2) {
            const QString text = unescapeMi(line.mid(2, end - 2));
            // A loaded core does NOT produce *stopped — measured on gdb 15.1:
            // it prints this banner and a ^done, and nothing else. Without
            // this the panel would stay "running" on a process that is dead
            // and nothing would ever be asked about it.
            if (text.contains(QLatin1String("Core was generated by"))) {
                emit logLine(text);
                executionCommandPending_ = false;
                paused_ = true;
                // The banner carries no position; the frame line that follows
                // does, and the inspector refreshes on paused alone.
                emit paused(QString(), -1);
                return;
            }
            emit logLine(text);
        }
        return;
    }
    // Target (program) output: @"text" or ~"text" depending on tty setup.
    if (line.startsWith(QLatin1String("@\""))) {
        const int end = line.lastIndexOf(QLatin1Char('"'));
        if (end > 2) {
            emit targetOutput(unescapeMi(line.mid(2, end - 2)));
        }
        return;
    }
    // *stopped,reason="breakpoint-hit",...,frame={...,file="E:/x/f.cpp",line="12",...}
    if (line.startsWith(QLatin1String("*stopped"))) {
        // The program ending normally also arrives as *stopped — but there
        // is no frame to jump to and "paused" would be the wrong state.
        // MI distinguishes normal exit, signal termination and other
        // terminal reasons (for example exited-signalled). None of these is
        // a source pause, and a pending continue/step must be released too.
        if (line.contains(QLatin1String("reason=\"exited"))) {
            executionCommandPending_ = false;
            paused_ = false;
            emit logLine(tr("target exited"));
            return;
        }
        executionCommandPending_ = false;
        paused_ = true;
        static const QRegularExpression filePattern(
            QStringLiteral("file=\"([^\"]*)\""));
        // `fullname` is the path gdb resolved the DWARF name to, which is the
        // one `set substitute-path` rewrites: with a mapping in place gdb
        // reports file="/build/x.cpp" and fullname="/home/me/x.cpp", and only
        // the second exists on this machine.
        static const QRegularExpression fullNamePattern(
            QStringLiteral("fullname=\"([^\"]*)\""));
        static const QRegularExpression linePattern(
            QStringLiteral("line=\"(\\d+)\""));
        const auto fullNameMatch = fullNamePattern.match(line);
        const auto fileMatch = filePattern.match(line);
        const auto lineMatch = linePattern.match(line);
        QString file;
        int lineNumber = -1;
        if (fullNameMatch.hasMatch()) {
            file = normalizePath(unescapeMi(fullNameMatch.captured(1)));
        } else if (fileMatch.hasMatch()) {
            file = normalizePath(unescapeMi(fileMatch.captured(1)));
        }
        if (lineMatch.hasMatch()) {
            lineNumber = lineMatch.captured(1).toInt() - 1;  // MI is 1-based
        }
        emit paused(file, lineNumber);
        return;
    }
    // Dynamic breakpoint commands carry an MI token. Only the matching
    // ^done commits the controller's state; ^error leaves the prior state
    // untouched so the user can retry without the UI lying about the result.
    static const QRegularExpression resultPattern(
        QStringLiteral("^(\\d+)\\^(done|error)(?:,|$)"));
    const auto resultMatch = resultPattern.match(line);
    if (resultMatch.hasMatch()) {
        bool tokenOk = false;
        const quint64 token = resultMatch.captured(1).toULongLong(&tokenOk);
        auto pending = tokenOk ? pendingBreakpointOperations_.find(token)
                               : pendingBreakpointOperations_.end();
        if (pending != pendingBreakpointOperations_.end()) {
            const PendingBreakpointOperation operation = pending.value();
            pendingBreakpointOperations_.erase(pending);
            if (resultMatch.captured(2) == QLatin1String("done")) {
                const QString key = breakpointLocation(operation.breakpoint);
                if (operation.kind == PendingBreakpointKind::Add) {
                    bool alreadyArmed = false;
                    for (const DebugBreakpoint& item : std::as_const(armed_)) {
                        alreadyArmed = alreadyArmed
                            || breakpointLocation(item) == key;
                    }
                    if (!alreadyArmed) {
                        armed_.append(operation.breakpoint);
                    }
                } else {
                    for (qsizetype i = 0; i < armed_.size(); ++i) {
                        if (breakpointLocation(armed_.at(i)) == key) {
                            armed_.removeAt(i);
                            break;
                        }
                    }
                }
            } else {
                emit logLine(tr("debugger breakpoint command failed: %1").arg(line));
            }
            return;
        }
    }
    if (line.startsWith(QLatin1String("^error"))) {
        executionCommandPending_ = false;
        emit logLine(tr("debugger command failed: %1").arg(line));
        return;
    }
    if (line.startsWith(QLatin1String("*running"))) {
        const bool wasPaused = paused_;
        const bool wasPending = executionCommandPending_;
        executionCommandPending_ = false;
        paused_ = false;
        if (wasPaused || wasPending) {
            emit resumed();
        }
    }
}

bool parseLldbFrameLocation(const QString& outputLine,
                             QString& filePath, int& zeroBasedLine)
{
    // LLDB commonly prints file.cpp:line:column, but some versions omit the
    // column. Match the two numeric suffixes separately: a greedy path group
    // then preserves drive letters (C:\\...) and colons in POSIX filenames.
    static const QRegularExpression withColumn(
        QStringLiteral("at (.+):(\\d+):(\\d+)\\s*$"));
    static const QRegularExpression withoutColumn(
        QStringLiteral("at (.+):(\\d+)\\s*$"));

    QRegularExpressionMatch match = withColumn.match(outputLine);
    if (!match.hasMatch()) {
        match = withoutColumn.match(outputLine);
    }
    if (!match.hasMatch()) {
        return false;
    }

    bool ok = false;
    const int oneBasedLine = match.captured(2).toInt(&ok);
    if (!ok || oneBasedLine <= 0) {
        return false;
    }
    filePath = normalizePath(match.captured(1));
    zeroBasedLine = oneBasedLine - 1;
    return true;
}

void DebuggerController::handleLldbLine(const QString& line)
{
    // "Process 1234 stopped" + "stop reason = breakpoint 1.1", followed by
    // "frame #0: 0x... app`main at main.cpp:8[:column]".
    if (line.contains(QLatin1String("stop reason ="))) {
        paused_ = true;
        return;
    }
    if (line.contains(QLatin1String("frame #"))) {
        QString file;
        int lineNumber = -1;
        if (parseLldbFrameLocation(line, file, lineNumber)) {
            emit paused(file, lineNumber);
            return;
        }
    }
    if (line.contains(QLatin1String("Process "))
        && line.contains(QLatin1String("exited"))) {
        paused_ = false;
        emit logLine(tr("target exited"));
    }
}

void DebuggerController::handleCdbLine(const QString& line)
{
    // "Breakpoint 0 hit" — cdb announces the hit but not the position. Ask
    // for a stack trace: with source lines enabled its innermost frame is
    // "  ... _app!main+0x4 [E:\path\file.cpp @ 5]".
    static const QRegularExpression bpHit(
        QStringLiteral("Breakpoint\\s+\\d+\\s+hit"));
    if (bpHit.match(line).hasMatch()) {
        paused_ = true;
        pendingCdbBreakpoint_ = true;
        writeCommand(QStringLiteral("k"));
        return;
    }
    if (paused_ && pendingCdbBreakpoint_) {
        // The stack frame form from the `k` request above.
        static const QRegularExpression kFrame(
            QStringLiteral("\\[([A-Za-z]:\\\\[^@\\]]+?) @ (\\d+)\\]"));
        const auto kMatch = kFrame.match(line);
        if (kMatch.hasMatch()) {
            pendingCdbBreakpoint_ = false;
            emit paused(normalizePath(kMatch.captured(1)),
                        kMatch.captured(2).toInt() - 1);
            return;
        }
        // Fallback: some setups echo the source line directly as file:line.
        static const QRegularExpression srcLine(
            QStringLiteral("([A-Za-z]:\\\\[^:]+\\.(?:cpp|c|cc|cxx|h|hpp)):(\\d+)"));
        const auto match = srcLine.match(line);
        if (match.hasMatch()) {
            pendingCdbBreakpoint_ = false;
            emit paused(normalizePath(match.captured(1)),
                        match.captured(2).toInt() - 1);
        }
        return;
    }
    if (line.contains(QLatin1String(" exited, returning "))) {
        paused_ = false;
        emit logLine(tr("target exited"));
    }
}

// ---------------------------------------------------------------------------
// Symbol layer
// ---------------------------------------------------------------------------

LightCpp::Workbench::Debug::Backend symbolBackend(
    DebuggerController::Backend backend)
{
    switch (backend) {
    case DebuggerController::Backend::Gdb:
        return LightCpp::Workbench::Debug::Backend::Gdb;
    case DebuggerController::Backend::Lldb:
        return LightCpp::Workbench::Debug::Backend::Lldb;
    case DebuggerController::Backend::Cdb:
        return LightCpp::Workbench::Debug::Backend::Cdb;
    default:
        return LightCpp::Workbench::Debug::Backend::Unknown;
    }
}

LightCpp::Workbench::Debug::SymbolSettings symbolSettingsFrom(
    const LightCpp::Settings::DebugSymbols& settings)
{
    using LightCpp::Workbench::Debug::NatvisCandidate;
    LightCpp::Workbench::Debug::SymbolSettings out;
    out.showEnumerators = settings.showEnumerators;
    out.dynamicType = settings.dynamicType;
    for (const LightCpp::Settings::SourceMapping& mapping :
         settings.sourceMappings) {
        out.sourceMappings.append({mapping.from, mapping.to});
    }
    out.symbolFiles = settings.symbolFiles;
    // The document keeps the files in the order the user typed them; the
    // debugger has to load them lowest precedence first for "later wins" to
    // mean "the more specific file wins".
    QList<NatvisCandidate> candidates;
    candidates.reserve(settings.natvisFiles.size());
    for (const LightCpp::Settings::NatvisFile& file : settings.natvisFiles) {
        NatvisCandidate candidate;
        candidate.path = file.path;
        candidate.origin =
            LightCpp::Workbench::Debug::natvisOriginFromName(file.origin);
        candidates.append(candidate);
    }
    for (const LightCpp::Workbench::Debug::NatvisFile& file :
         LightCpp::Workbench::Debug::orderNatvis(candidates)) {
        out.natvisFiles.append(file.path);
    }
    return out;
}

LightCpp::Workbench::Debug::SymbolSettings mergeSymbolSettings(
    const LightCpp::Workbench::Debug::SymbolSettings& backendBlock,
    const LightCpp::Settings::DebugSymbols& preferences)
{
    // The backend block stays the base: pretty-printing is per backend (cdb
    // has no switch at all) and the search paths are the ones the Debugger
    // page shows for that backend.
    LightCpp::Workbench::Debug::SymbolSettings out = backendBlock;
    const LightCpp::Workbench::Debug::SymbolSettings global =
        symbolSettingsFrom(preferences);
    out.showEnumerators = global.showEnumerators;
    out.dynamicType = global.dynamicType;
    out.sourceMappings = global.sourceMappings;
    out.symbolFiles = global.symbolFiles;
    out.natvisFiles = global.natvisFiles;
    return out;
}

}  // namespace LightCpp::App
