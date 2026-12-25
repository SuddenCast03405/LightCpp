// LanguageServerClient — implementation.

#include "LightCpp/App/LanguageServerClient.hpp"
#include "LightCpp/App/LspResponse.hpp"
#include "LightCpp/App/ProcessShutdown.hpp"

#include <cstring>
#include <utility>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QSet>
#include <QTimer>
#include <QUrl>

namespace LightCpp::App {

namespace {

/// How long a language server gets to leave on its own after being asked
/// (shutdown + exit) before the event loop kills it. Long enough for a normal
/// exit, short enough that a wedged clangd is not left indexing in the
/// background — and it costs nothing on the GUI thread, because the kill is
/// scheduled rather than waited for (R2-25).
constexpr int kExitGraceMs = 500;

/// Parse the "range" object of a diagnostic into start/end positions.
struct LspRange {
    int startLine = 0, startColumn = 0, endLine = 0, endColumn = 0;
};

LspRange parseRange(const QJsonObject& range)
{
    LspRange r;
    const QJsonObject start = range.value("start").toObject();
    const QJsonObject end = range.value("end").toObject();
    r.startLine = start.value("line").toInt();
    r.startColumn = start.value("character").toInt();
    r.endLine = end.value("line").toInt();
    r.endColumn = end.value("character").toInt();
    return r;
}

/// Infer the LSP languageId from a file extension. Used when a document
/// must be auto-opened (the server requires didOpen before didChange).
QString languageIdForExtension(const QString& filePath)
{
    const QString suf = QFileInfo(filePath).suffix().toLower();
    if (suf == QLatin1String("c") || suf == QLatin1String("h")) {
        return QStringLiteral("c");
    }
    if (suf == QLatin1String("py") || suf == QLatin1String("pyi")
        || suf == QLatin1String("pyw")) {
        return QStringLiteral("python");
    }
    if (suf == QLatin1String("go")) {
        return QStringLiteral("go");
    }
    if (suf == QLatin1String("rs")) {
        return QStringLiteral("rust");
    }
    if (suf == QLatin1String("zig") || suf == QLatin1String("zon")) {
        return QStringLiteral("zig");
    }
    if (suf == QLatin1String("java")) {
        return QStringLiteral("java");
    }
    if (suf == QLatin1String("js") || suf == QLatin1String("mjs")
        || suf == QLatin1String("cjs")) {
        return QStringLiteral("javascript");
    }
    if (suf == QLatin1String("ts") || suf == QLatin1String("mts")
        || suf == QLatin1String("cts")) {
        return QStringLiteral("typescript");
    }
    if (suf == QLatin1String("json") || suf == QLatin1String("jsonc")) {
        return QStringLiteral("json");
    }
    if (suf == QLatin1String("yaml") || suf == QLatin1String("yml")) {
        return QStringLiteral("yaml");
    }
    if (suf == QLatin1String("css")) {
        return QStringLiteral("css");
    }
    if (suf == QLatin1String("html") || suf == QLatin1String("htm")) {
        return QStringLiteral("html");
    }
    if (suf == QLatin1String("ini") || suf == QLatin1String("cfg")
        || suf == QLatin1String("conf")) {
        return QStringLiteral("ini");
    }
    if (suf == QLatin1String("properties")) {
        return QStringLiteral("properties");
    }
    return QStringLiteral("cpp");
}

/// Turn one entry of a textDocument/definition result into an LspLocation.
/// Two shapes are legal: "Location" ({uri, range}) and "LocationLink"
/// ({targetUri, targetSelectionRange, targetRange}), the latter used by
/// servers that point at the identifier rather than the whole declaration.
/// Returns false when neither shape carries a usable local file URI.
bool parseLocation(const QJsonObject& object, LspLocation& out)
{
    QString uri = object.value("uri").toString();
    QJsonObject range = object.value("range").toObject();
    if (uri.isEmpty()) {
        uri = object.value("targetUri").toString();
        // Prefer the identifier itself: targetRange would put the caret on
        // the return type or a leading attribute instead of on the name.
        range = object.value("targetSelectionRange").toObject();
        if (range.isEmpty()) {
            range = object.value("targetRange").toObject();
        }
    }
    if (uri.isEmpty()) {
        return false;
    }
    // clangd answers non-file URIs (for builtins, say); there is nowhere to
    // jump, so an empty path from fromFileUri() is the correct answer.
    out.filePath = LanguageServerClient::fromFileUri(uri);
    if (out.filePath.isEmpty()) {
        return false;
    }
    const QJsonObject start = range.value("start").toObject();
    out.line = start.value("line").toInt();
    out.column = start.value("character").toInt();
    return true;
}

/// Parse one DocumentSymbol object (hierarchical shape) into an LspSymbol.
/// selectionRange's start is the jump target; range's end bounds the symbol.
bool parseDocumentSymbol(const QJsonObject& object, LspSymbol& out)
{
    const QString name = object.value("name").toString();
    if (name.isEmpty()) {
        return false;
    }
    out.name = name;
    out.detail = object.value("detail").toString();
    out.kind = object.value("kind").toInt(0);
    const QJsonObject range = object.value("range").toObject();
    const QJsonObject selection = object.value("selectionRange").toObject();
    const QJsonObject selectionStart =
        (selection.isEmpty() ? range : selection).value("start").toObject();
    out.line = selectionStart.value("line").toInt();
    out.column = selectionStart.value("character").toInt();
    out.endLine = range.value("end").toObject().value("line").toInt();
    const QJsonArray children = object.value("children").toArray();
    for (const QJsonValue& v : children) {
        LspSymbol child;
        if (parseDocumentSymbol(v.toObject(), child)) {
            out.children.append(child);
        }
    }
    return true;
}

/// Parse one SymbolInformation object (flat shape) into an LspSymbol.
bool parseSymbolInformation(const QJsonObject& object, LspSymbol& out)
{
    const QString name = object.value("name").toString();
    if (name.isEmpty()) {
        return false;
    }
    out.name = name;
    out.kind = object.value("kind").toInt(0);
    out.detail = object.value("containerName").toString();
    const QJsonObject location = object.value("location").toObject();
    out.filePath =
        LanguageServerClient::fromFileUri(location.value("uri").toString());
    const QJsonObject range = location.value("range").toObject();
    const QJsonObject start = range.value("start").toObject();
    out.line = start.value("line").toInt();
    out.column = start.value("character").toInt();
    out.endLine = range.value("end").toObject().value("line").toInt();
    return true;
}

/// Parse a hover result (`{contents, range?}`). `contents` may be a string,
/// a MarkedString `{language, value}`, or an array mixing both.
bool parseHoverResult(const QJsonValue& result, LspHover& out)
{
    const QJsonObject object = result.toObject();
    if (object.isEmpty()) {
        return false;
    }
    QStringList parts;
    const auto append = [&parts](const QJsonValue& value) {
        if (value.isString()) {
            const QString text = value.toString().trimmed();
            if (!text.isEmpty()) {
                parts.append(text);
            }
        } else if (value.isObject()) {
            const QString text =
                value.toObject().value("value").toString().trimmed();
            if (!text.isEmpty()) {
                parts.append(text);
            }
        } else if (value.isArray()) {
            for (const QJsonValue& entry : value.toArray()) {
                if (entry.isString()) {
                    const QString text = entry.toString().trimmed();
                    if (!text.isEmpty()) {
                        parts.append(text);
                    }
                } else if (entry.isObject()) {
                    const QString text =
                        entry.toObject().value("value").toString().trimmed();
                    if (!text.isEmpty()) {
                        parts.append(text);
                    }
                }
            }
        }
    };
    append(object.value("contents"));
    out.contents = parts.join(QStringLiteral("\n\n"));
    const QJsonObject range = object.value("range").toObject();
    if (!range.isEmpty()) {
        const LspRange r = parseRange(range);
        out.hasRange = true;
        out.rangeStartLine = r.startLine;
        out.rangeStartColumn = r.startColumn;
        out.rangeEndLine = r.endLine;
        out.rangeEndColumn = r.endColumn;
    }
    return !out.contents.isEmpty() || out.hasRange;
}

/// InlayHint.label is `string | InlayHintLabelPart[]`.
QString inlayHintLabel(const QJsonValue& value)
{
    if (value.isString()) {
        return value.toString();
    }
    QString label;
    for (const QJsonValue& part : value.toArray()) {
        if (part.isString()) {
            label += part.toString();
        } else if (part.isObject()) {
            label += part.toObject().value("value").toString();
        }
    }
    return label;
}

/// Parse one LSP TextEdit {range, newText} into an LspTextEdit owned by
/// `filePath` (already a local path).
bool parseTextEdit(const QJsonObject& object, const QString& filePath,
                   LspTextEdit& out)
{
    const QJsonObject range = object.value("range").toObject();
    if (range.isEmpty()) {
        return false;
    }
    out.filePath = filePath;
    const QJsonObject start = range.value("start").toObject();
    const QJsonObject end = range.value("end").toObject();
    out.line = start.value("line").toInt();
    out.column = start.value("character").toInt();
    out.endLine = end.value("line").toInt();
    out.endColumn = end.value("character").toInt();
    out.newText = object.value("newText").toString();
    return true;
}

/// Flatten a WorkspaceEdit (rename / codeAction answers) into a plain list
/// of text edits. Handles both wire shapes: `changes` ({uri: [TextEdit]})
/// and `documentChanges` ([{textDocument:{uri}, edits:[...]}]).
QList<LspTextEdit> parseWorkspaceEdit(const QJsonValue& value)
{
    QList<LspTextEdit> edits;
    const QJsonObject we = value.toObject();
    const QJsonObject changes = we.value("changes").toObject();
    for (auto it = changes.begin(); it != changes.end(); ++it) {
        const QString filePath = LanguageServerClient::fromFileUri(it.key());
        for (const QJsonValue& v : it.value().toArray()) {
            LspTextEdit edit;
            if (parseTextEdit(v.toObject(), filePath, edit)) {
                edits.append(edit);
            }
        }
    }
    for (const QJsonValue& v : we.value("documentChanges").toArray()) {
        const QJsonObject entry = v.toObject();
        const QString filePath = LanguageServerClient::fromFileUri(
            entry.value("textDocument").toObject().value("uri").toString());
        for (const QJsonValue& ev : entry.value("edits").toArray()) {
            LspTextEdit edit;
            if (parseTextEdit(ev.toObject(), filePath, edit)) {
                edits.append(edit);
            }
        }
    }
    return edits;
}

}  // namespace

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

LanguageServerClient::LanguageServerClient(const QString& rootPath,
                                           QObject* parent)
    : QObject(parent)
    , rootPath_(rootPath)
{
}

LanguageServerClient::~LanguageServerClient()
{
    QProcess* proc = process_;
    stop();  // asks it to leave and schedules the kill; does not wait
    // Teardown has no event loop left to run that kill, and the mechanism that
    // would have waited is gone with it — so make sure the process is gone
    // here. The bound is deliberately short: this is the path the window takes
    // when it closes, and the 2 s it used to spend here (1.5 + 0.5) was most of
    // what made closing feel stuck (R2-25). Whatever is still alive after this
    // is killed by QProcess' own destructor, which does kill (measured in
    // R2-26).
    if (proc != nullptr && proc->state() != QProcess::NotRunning) {
        proc->kill();
        proc->waitForFinished(100);
    }
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void LanguageServerClient::start()
{
    if (process_ != nullptr) {
        return;  // already running or starting up
    }
    if (launch_.program.isEmpty()) {
        // No plugin named a server for this file. That is a configuration
        // state, not a failure: the caller decided to start syntax checking
        // without an engine, and the message says so.
        reportServerFailure(tr("no language server is configured for this file"));
        return;
    }
    if (!QFileInfo::exists(launch_.program)) {
        // Nothing to tear down; this only queues the notification.
        reportServerFailure(
            tr("language server not found: %1").arg(launch_.program));
        return;
    }

    initialized_ = false;
    everInitialized_ = false;
    // Drop, not close: callbacks queued for the previous handshake belong to a
    // request nobody is waiting for any more, and must not fire on this one.
    readyGate_.drop();
    documentVersions_.clear();
    buffer_.clear();

    process_ = new QProcess(this);
    // Keep stderr separate: clangd logs its progress there and the IDE shows
    // it in the "Clangd Log" channel.
    process_->setProcessChannelMode(QProcess::SeparateChannels);
    // The server usually lives in a toolchain directory whose DLLs must be
    // on PATH for the process to start (MSYS2 clangd links against its
    // sibling DLLs). Extend the child environment with the server's own
    // directory.
    {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        const QString serverDir = QFileInfo(launch_.program).absolutePath();
        env.insert("PATH", serverDir + QDir::listSeparator() + env.value("PATH"));
        process_->setProcessEnvironment(env);
    }

    connect(process_, &QProcess::readyReadStandardOutput,
            this, &LanguageServerClient::onReadyRead);
    connect(process_, &QProcess::readyReadStandardError, this, [this] {
        if (process_ == nullptr) return;
        // clangd/ccls write UTF-8 (their own source paths land there);
        // fromLocal8Bit garbled them on non-UTF-8 system code pages.
        const QString text = QString::fromUtf8(process_->readAllStandardError());
        // Emit line by line so the log pane never gets a half-written line.
        for (const QString& line : text.split(u'\n', Qt::SkipEmptyParts)) {
            emit serverLog(line.trimmed());
        }
    });
    connect(process_, &QProcess::errorOccurred,
            this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        // A stale process from an earlier start() must not take the
        // current one down with it.
        if (sender() != process_) return;
        // Never call stop() here: this signal is emitted from inside
        // QProcess::start(), so deleting the process now would resume
        // Qt's startProcess() on freed memory. reportServerFailure
        // detaches the process and queues the notification instead.
        reportServerFailure(tr("failed to start language server: %1")
                                .arg(launch_.program));
    });
    connect(process_, &QIODevice::aboutToClose, this, [this] {
        // Process ended (possibly on its own).
        if (process_ != nullptr) {
            initialized_ = false;
            readyGate_.drop();  // no handshake is coming from this process
        }
    });
    connect(process_, &QProcess::finished, this, [this] {
        // The process ended. Use sender() so we never touch the member
        // pointer — stop() may have already nulled it (the synchronous
        // waitForFinished below can deliver finished() to this slot
        // while stop() is mid-flight, which previously crashed on the
        // process_->deleteLater() line).
        auto* p = qobject_cast<QProcess*>(sender());
        if (p == nullptr) {
            return;
        }
        // Read everything off the process, then detach it, before any
        // emit: the serverFailed handler may synchronously walk into
        // stop() and free this very object.
        const int exitCode = p->exitCode();
        const bool duringStartup = !everInitialized_;
        const bool wasCurrent = process_ == p;
        if (wasCurrent) {
            process_ = nullptr;
            // Only the current process owns the handshake state. A stale
            // process finishing after a restart must not un-initialize the new
            // one (that would leave a live server the client cannot talk to)
            // nor drop the requests now queued for its handshake.
            initialized_ = false;
            readyGate_.drop();
        }
        p->deleteLater();
        if (duringStartup) {
            // A server that dies before the LSP handshake completes would
            // otherwise vanish silently: ccls rejects unknown command-line
            // arguments by printing to stderr and exiting with code 1, and
            // QProcess only reports FailedToStart when CreateProcess fails.
            QMetaObject::invokeMethod(
                this,
                [this, exitCode] {
                    emit serverFailed(
                        tr("language server exited during start-up "
                           "(exit code %1)")
                            .arg(exitCode));
                },
                Qt::QueuedConnection);
        } else {
            emit serverLog(tr("language server exited (exit code %1)")
                               .arg(exitCode));
        }
    });

    // The flags are the plugin's call. This client used to carry them — the
    // clangd options, the --fallback-style mapping, the compilation-database
    // search, even ccls' --init string — which meant it had to recognise its
    // own server by file name and could never run a third one. Now a plugin
    // answers launch() with the whole command line, and this code path is
    // identical for every engine.
    const QStringList& args = launch_.arguments;

    // The handshake goes out from the started signal. Writing it here would
    // race QProcess' own start-up: sendJsonRpc() only accepts a Running
    // process, and state() is still Starting at this point, so the request
    // used to be dropped and the server waited forever for an initialize that
    // never arrived. Connected before start() so a start that completes
    // synchronously cannot outrun the connection.
    connect(process_, &QProcess::started, this,
            &LanguageServerClient::sendInitialize);
    process_->start(launch_.program, args);
}


void LanguageServerClient::sendInitialize()
{
    if (process_ == nullptr || sender() != process_) {
        return;
    }
    // Declare the capabilities the client supports. Only the current process
    // may speak: a stale one that started late must not inject a second
    // initialize into this client's state.
    QJsonObject synchronization;
    synchronization.insert("dynamicRegistration", false);
    synchronization.insert("willSave", false);
    synchronization.insert("willSaveWaitUntil", false);
    synchronization.insert("didSave", true);

    QJsonObject completion;
    completion.insert("triggerCharacters",
                      QJsonArray{".", ":", ">", "<", "\"", "/", "-", "_"});
    completion.insert("resolveProvider", false);

    QJsonObject signatureHelp;
    signatureHelp.insert("triggerCharacters", QJsonArray{"(", ","});
    signatureHelp.insert("retriggerCharacters", QJsonArray{","});

    QJsonObject semanticTokens;
    semanticTokens.insert(
        "requests",
        QJsonObject{{"full", true}, {"range", false}});
    semanticTokens.insert(
        "tokenTypes",
        QJsonArray{"namespace", "type", "class", "enum", "interface",
                   "struct", "typeParameter", "parameter", "variable",
                   "property", "enumMember", "event", "function", "method",
                   "macro", "keyword", "modifier", "comment", "string",
                   "number", "regexp", "operator", "decorator"});
    semanticTokens.insert(
        "tokenModifiers",
        QJsonArray{"declaration", "definition", "readonly", "static",
                   "deprecated", "abstract", "async", "modification",
                   "documentation", "defaultLibrary"});
    semanticTokens.insert("formats", QJsonArray{"relative"});
    semanticTokens.insert("overlappingTokenSupport", false);
    semanticTokens.insert("multilineTokenSupport", true);

    QJsonObject codeAction;
    codeAction.insert(
        "codeActionLiteralSupport",
        QJsonObject{{"codeActionKind",
                     QJsonObject{{"valueSet",
                                  QJsonArray{"quickfix", "refactor", "source"}}}}});

    QJsonObject rename;
    rename.insert("dynamicRegistration", false);
    rename.insert("prepareSupport", false);

    QJsonObject textDocument;
    textDocument.insert("synchronization", synchronization);
    textDocument.insert("completion", completion);
    textDocument.insert("hover",
                        QJsonObject{{"contentFormat",
                                     QJsonArray{"markdown", "plaintext"}}});
    textDocument.insert("signatureHelp", signatureHelp);
    textDocument.insert("definition", QJsonObject{{"linkSupport", true}});
    textDocument.insert("declaration", QJsonObject{{"linkSupport", true}});
    textDocument.insert("implementation", QJsonObject{{"linkSupport", true}});
    textDocument.insert("references", QJsonObject());
    textDocument.insert(
        "documentSymbol",
        QJsonObject{{"hierarchicalDocumentSymbolSupport", true}});
    textDocument.insert("rename", rename);
    textDocument.insert("codeAction", codeAction);
    textDocument.insert("publishDiagnostics", QJsonObject());
    textDocument.insert("formatting", QJsonObject());
    textDocument.insert("rangeFormatting", QJsonObject());
    textDocument.insert("documentHighlight", QJsonObject());
    textDocument.insert("foldingRange", QJsonObject());
    textDocument.insert("semanticTokens", semanticTokens);
    textDocument.insert("inlayHint", QJsonObject());

    QJsonObject workspace;
    workspace.insert("workspaceFolders", true);
    workspace.insert("symbol", QJsonObject());
    workspace.insert("configuration", true);
    workspace.insert(
        "didChangeConfiguration",
        QJsonObject{{"dynamicRegistration", false}});

    QJsonObject capabilities;
    capabilities.insert("textDocument", textDocument);
    capabilities.insert("workspace", workspace);

    QJsonObject params;
    params.insert("processId",
                  QJsonValue(static_cast<qint64>(
                      QCoreApplication::applicationPid())));
    params.insert("rootUri", toFileUri(rootPath_));
    params.insert("rootPath", rootPath_);
    if (!rootPath_.isEmpty()) {
        const QString name = QFileInfo(rootPath_).fileName();
        QJsonObject folder;
        folder.insert("uri", toFileUri(rootPath_));
        folder.insert("name", name.isEmpty() ? rootPath_ : name);
        params.insert("workspaceFolders", QJsonArray{folder});
    }
    params.insert("capabilities", capabilities);
    // What the plugin wants the server initialised with. clangd keeps this
    // empty and takes its flags on the command line; a server configured
    // through JSON (ccls' --init) would use it. Omitting the key entirely
    // matters: some servers distinguish "absent" from "{}".
    if (!launch_.initializationOptions.isEmpty()) {
        params.insert("initializationOptions", launch_.initializationOptions);
    }

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    // Remembered rather than assumed: after a restart the counter has moved on,
    // and matching the response against a hard-coded 1 would leave the client
    // permanently un-initialized (no didOpen, so no diagnostics ever again).
    initializeRequestId_ = nextRequestId_++;
    request.insert("id", initializeRequestId_);
    request.insert("method", "initialize");
    request.insert("params", params);
    sendJsonRpc(request);
}

void LanguageServerClient::sendDidChangeConfiguration(const QJsonObject& settings)
{
    if (process_ == nullptr || !initialized_) {
        return;
    }
    QJsonObject params;
    params.insert("settings", settings);
    QJsonObject notification;
    notification.insert("jsonrpc", "2.0");
    notification.insert("method", "workspace/didChangeConfiguration");
    notification.insert("params", params);
    sendJsonRpc(notification);
}

void LanguageServerClient::notifyConfigurationChanged(const QJsonObject& settings)
{
    launch_.settings = settings;
    sendDidChangeConfiguration(settings);
}

void LanguageServerClient::stop()
{
    if (process_ == nullptr) {
        return;
    }
    initialized_ = false;
    // Nobody is going to answer a queued request now: dropped, not left to be
    // run by whatever handshake happens next.
    readyGate_.drop();

    // Disconnect all our signal handlers first, and before anything can run
    // an event loop: the lambdas below read `process_`, which is nulled out
    // further down, and the process outlives this detach (its kill is
    // scheduled). disconnect(this) breaks every signal→this connection the
    // process owns, so none of them can fire into a half-torn-down client.
    process_->disconnect(this);

    // LSP shutdown: request "shutdown", then notification "exit".
    requestShutdown();

    QJsonObject exitNotification;
    exitNotification.insert("jsonrpc", "2.0");
    exitNotification.insert("method", "exit");
    sendJsonRpc(exitNotification);

    QProcess* proc = process_;
    process_ = nullptr;  // detach so the finished() lambda (if it slips in
                         // despite the disconnect) is a no-op via sender()
    // R2-25: no waitForFinished() on this thread. clangd can take a second or
    // more to leave while it is indexing, and waiting for it froze the window
    // on every Kit switch, on ticking Syntax Check off, and on closing. It has
    // already been asked to leave (shutdown + exit above); if it is still there
    // in half a second, the kill comes from the event loop.
    LightCpp::App::killAfterGrace(
        LightCpp::App::StoppableProcess{
            [proc] { return proc->state() != QProcess::NotRunning; },
            [proc] { proc->kill(); },
            [](int) {}},
        kExitGraceMs, [proc](int delayMs, std::function<void()> callback) {
            // The process is the timer's context object, so a server that
            // exits first takes the pending kill with it — the callback can
            // never land on a deleted QProcess.
            QTimer::singleShot(delayMs, proc, [callback] { callback(); });
        });
    // Whichever comes first deletes it: normally the process ending, whether
    // by its own exit or by that kill.
    QObject::connect(proc,
                     QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                     proc, &QObject::deleteLater);
    if (proc->state() == QProcess::NotRunning) {
        // It never started (FailedToStart) or is already gone: no signal will
        // come, and an unparented-looking QProcess must not linger.
        proc->deleteLater();
    }
    documentVersions_.clear();
    completionRequests_.clear();
    definitionRequests_.clear();
    declarationRequests_.clear();
    implementationRequests_.clear();
    referencesRequests_.clear();
    signatureHelpRequests_.clear();
    documentSymbolRequests_.clear();
    renameRequests_.clear();
    codeActionRequests_.clear();
    formattingRequests_.clear();
    hoverRequests_.clear();
    workspaceSymbolRequests_.clear();
    rangeFormattingRequests_.clear();
    documentHighlightRequests_.clear();
    foldingRangeRequests_.clear();
    semanticTokensRequests_.clear();
    inlayHintRequests_.clear();
    serverCapabilities_ = QJsonObject();
}

void LanguageServerClient::reportServerFailure(const QString& message)
{
    QProcess* proc = process_;
    process_ = nullptr;
    initialized_ = false;
    readyGate_.drop();  // the handshake this queue was waiting for just failed
    if (proc != nullptr) {
        // Mute our own slots first: readyRead would keep parsing a dead
        // handshake, and errorOccurred/finished would re-enter this
        // method for a process that is already being discarded.
        proc->disconnect(this);
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
        }
        // Never delete directly. errorOccurred(FailedToStart) arrives
        // from inside QProcess::start(), and the process must stay
        // alive until that call has returned — the event loop deletes
        // it one iteration later.
        proc->deleteLater();
    }
    // Queued on purpose: the receiver (MainWindow) reacts by unchecking
    // Syntax Check, which re-enters stop(). Running that now would
    // delete the process while Qt is still inside start()/the finished
    // slot, and would also clear the user's check state before the
    // toggle handler had a chance to finish.
    QMetaObject::invokeMethod(
        this, [this, message] { emit serverFailed(message); },
        Qt::QueuedConnection);
}

bool LanguageServerClient::isRunning() const
{
    return process_ != nullptr && process_->state() == QProcess::Running
           && initialized_;
}

bool LanguageServerClient::isStarting() const
{
    // A process that exists but is not initialized: the handshake is in flight,
    // or about to fail. Either way "start it" is the wrong answer — start()
    // returns early while process_ is set, but a caller that saw Running here
    // would think the server is usable.
    //
    // Deliberately not `state() == Running`: start() does not wait for the
    // process, so for the first event-loop turns the state is still Starting —
    // exactly the window this predicate exists for.
    return process_ != nullptr && !initialized_;
}

void LanguageServerClient::whenReady(LightCpp::Core::ReadyGate::Callback callback)
{
    readyGate_.whenReady(std::move(callback));
}

void LanguageServerClient::requestShutdown()
{
    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", nextRequestId_++);
    request.insert("method", "shutdown");
    sendJsonRpc(request);
}

// ---------------------------------------------------------------------------
// Document synchronization
// ---------------------------------------------------------------------------

void LanguageServerClient::openDocument(const QString& filePath,
                                         const QString& languageId,
                                         const QString& text)
{
    if (process_ == nullptr || !initialized_) {
        return;
    }
    const QString uri = toFileUri(filePath);
    const int version = documentVersions_.value(uri, 0) + 1;
    documentVersions_.insert(uri, version);

    QJsonObject textDocument;
    textDocument.insert("uri", uri);
    textDocument.insert("languageId", languageId);
    textDocument.insert("version", version);
    textDocument.insert("text", text);

    QJsonObject params;
    params.insert("textDocument", textDocument);

    QJsonObject notification;
    notification.insert("jsonrpc", "2.0");
    notification.insert("method", "textDocument/didOpen");
    notification.insert("params", params);
    sendJsonRpc(notification);
}

void LanguageServerClient::changeDocument(const QString& filePath,
                                          const QString& text)
{
    if (process_ == nullptr || !initialized_) {
        return;
    }
    const QString uri = toFileUri(filePath);
    if (!documentVersions_.contains(uri)) {
        // The server requires didOpen before didChange; auto-open with the
        // language the launch was chosen for, falling back to the extension.
        const QString languageId = launch_.languageId.isEmpty()
                                       ? languageIdForExtension(filePath)
                                       : launch_.languageId;
        openDocument(filePath, languageId, text);
        if (!documentVersions_.contains(uri)) {
            return;  // openDocument early-returned (not running anymore)
        }
    }
    const int version = documentVersions_.value(uri) + 1;
    documentVersions_.insert(uri, version);

    QJsonObject textDocument;
    textDocument.insert("uri", uri);
    textDocument.insert("version", version);

    QJsonObject change;
    change.insert("text", text);  // full-text sync: single change, no range
    QJsonArray contentChanges;
    contentChanges.append(change);

    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("contentChanges", contentChanges);

    QJsonObject notification;
    notification.insert("jsonrpc", "2.0");
    notification.insert("method", "textDocument/didChange");
    notification.insert("params", params);
    sendJsonRpc(notification);
}

void LanguageServerClient::closeDocument(const QString& filePath)
{
    if (process_ == nullptr || !initialized_) {
        return;
    }
    const QString uri = toFileUri(filePath);
    if (!documentVersions_.contains(uri)) {
        return;
    }
    documentVersions_.remove(uri);

    QJsonObject textDocument;
    textDocument.insert("uri", uri);

    QJsonObject params;
    params.insert("textDocument", textDocument);

    QJsonObject notification;
    notification.insert("jsonrpc", "2.0");
    notification.insert("method", "textDocument/didClose");
    notification.insert("params", params);
    sendJsonRpc(notification);
}

QStringList LanguageServerClient::openDocuments() const
{
    QStringList paths;
    paths.reserve(documentVersions_.size());
    for (auto it = documentVersions_.constKeyValueBegin();
         it != documentVersions_.constKeyValueEnd(); ++it) {
        paths.append(fromFileUri(it->first));
    }
    return paths;
}

// ---------------------------------------------------------------------------
// Completion
// ---------------------------------------------------------------------------

int LanguageServerClient::requestCompletion(const QString& filePath, int line,
                                            int column,
                                            const QString& triggerChar)
{
    if (process_ == nullptr || !initialized_) {
        return 0;
    }
    const QString uri = toFileUri(filePath);
    if (!documentVersions_.contains(uri)) {
        // Document is not open on the server yet — clangd requires didOpen.
        return 0;
    }
    const int id = nextRequestId_++;
    completionRequests_.insert(id, filePath);

    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);

    QJsonObject textDocument;
    textDocument.insert("uri", uri);

    QJsonObject context;
    QJsonArray triggers;
    if (!triggerChar.isEmpty()) {
        triggers.append(triggerChar);
    }
    context.insert("triggerCharacters", triggers);
    context.insert("triggerKind", triggerChar.isEmpty() ? 1 : 2);  // 1=Invoked, 2=TriggerCharacter

    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);
    params.insert("context", context);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/completion");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

// ---------------------------------------------------------------------------
// Go to definition
// ---------------------------------------------------------------------------

int LanguageServerClient::requestDefinition(const QString& filePath, int line,
                                            int column)
{
    if (process_ == nullptr || !initialized_) {
        return 0;
    }
    const QString uri = toFileUri(filePath);
    if (!documentVersions_.contains(uri)) {
        // Not open on the server, so clangd has no AST to resolve against.
        return 0;
    }
    const int id = nextRequestId_++;
    definitionRequests_.insert(id, filePath);

    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);

    QJsonObject textDocument;
    textDocument.insert("uri", uri);

    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/definition");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

// ---------------------------------------------------------------------------
// Declaration / implementation / references
// ---------------------------------------------------------------------------

int LanguageServerClient::requestDeclaration(const QString& filePath,
                                             int line, int column)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    declarationRequests_.insert(id, filePath);

    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/declaration");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestImplementation(const QString& filePath,
                                                int line, int column)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    implementationRequests_.insert(id, filePath);

    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/implementation");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestReferences(const QString& filePath, int line,
                                            int column,
                                            bool includeDeclaration)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    referencesRequests_.insert(id, filePath);

    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject context;
    context.insert("includeDeclaration", includeDeclaration);
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);
    params.insert("context", context);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/references");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestSignatureHelp(const QString& filePath,
                                               int line, int column)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    signatureHelpRequests_.insert(id, filePath);

    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/signatureHelp");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestDocumentSymbols(const QString& filePath)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    documentSymbolRequests_.insert(id, filePath);

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject params;
    params.insert("textDocument", textDocument);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/documentSymbol");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestRename(const QString& filePath, int line,
                                        int column, const QString& newName)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))
        || newName.isEmpty()) {
        return 0;
    }
    const int id = nextRequestId_++;
    renameRequests_.insert(id, 0);

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);
    params.insert("newName", newName);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/rename");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestCodeActions(
    const QString& filePath, int line, int column,
    const QList<LspDiagnostic>& diagnostics)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    codeActionRequests_.insert(id, 0);

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject start;
    start.insert("line", line);
    start.insert("character", column);
    QJsonObject range;
    range.insert("start", start);
    range.insert("end", start);  // degenerate range: caret position only
    QJsonArray contextDiagnostics;
    for (const auto& d : diagnostics) {
        QJsonObject djStart;
        djStart.insert("line", d.startLine);
        djStart.insert("character", d.startColumn);
        QJsonObject djEnd;
        djEnd.insert("line", d.endLine);
        djEnd.insert("character", d.endColumn);
        QJsonObject djRange;
        djRange.insert("start", djStart);
        djRange.insert("end", djEnd);
        QJsonObject dj;
        dj.insert("range", djRange);
        dj.insert("message", d.message);
        dj.insert("severity", d.severity);
        contextDiagnostics.append(dj);
    }
    QJsonObject context;
    context.insert("diagnostics", contextDiagnostics);
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("range", range);
    params.insert("context", context);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/codeAction");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestFormatting(const QString& filePath, int tabSize,
                                            bool insertSpaces)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    formattingRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));

    // clangd applies the editor's indentation to the formatted output; the
    // tabs/spaces choice is a document option in LSP, sent with every request
    // rather than with didOpen.
    QJsonObject options;
    options.insert("tabSize", qMax(1, tabSize));
    options.insert("insertSpaces", insertSpaces);

    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("options", options);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/formatting");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

// ---------------------------------------------------------------------------
// Hover / workspace symbols / additional features
// ---------------------------------------------------------------------------

int LanguageServerClient::requestHover(const QString& filePath, int line,
                                       int column)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    hoverRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/hover");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestWorkspaceSymbols(const QString& query)
{
    if (process_ == nullptr || !initialized_) {
        return 0;
    }
    const int id = nextRequestId_++;
    workspaceSymbolRequests_.insert(id, 0);

    QJsonObject params;
    params.insert("query", query);
    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "workspace/symbol");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestRangeFormatting(
    const QString& filePath, int startLine, int startColumn, int endLine,
    int endColumn, int tabSize, bool insertSpaces)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    rangeFormattingRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject start;
    start.insert("line", startLine);
    start.insert("character", startColumn);
    QJsonObject end;
    end.insert("line", endLine);
    end.insert("character", endColumn);
    QJsonObject range;
    range.insert("start", start);
    range.insert("end", end);
    QJsonObject options;
    options.insert("tabSize", qMax(1, tabSize));
    options.insert("insertSpaces", insertSpaces);

    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("range", range);
    params.insert("options", options);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/rangeFormatting");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestDocumentHighlights(const QString& filePath,
                                                    int line, int column)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    documentHighlightRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject position;
    position.insert("line", line);
    position.insert("character", column);
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("position", position);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/documentHighlight");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestFoldingRanges(const QString& filePath)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    foldingRangeRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject params;
    params.insert("textDocument", textDocument);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/foldingRange");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestSemanticTokens(const QString& filePath)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    semanticTokensRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject params;
    params.insert("textDocument", textDocument);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/semanticTokens/full");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

int LanguageServerClient::requestInlayHints(const QString& filePath,
                                            int startLine, int startColumn,
                                            int endLine, int endColumn)
{
    if (process_ == nullptr || !initialized_
        || !documentVersions_.contains(toFileUri(filePath))) {
        return 0;
    }
    const int id = nextRequestId_++;
    inlayHintRequests_.insert(id, toFileUri(filePath));

    QJsonObject textDocument;
    textDocument.insert("uri", toFileUri(filePath));
    QJsonObject start;
    start.insert("line", startLine);
    start.insert("character", startColumn);
    QJsonObject end;
    end.insert("line", endLine);
    end.insert("character", endColumn);
    QJsonObject range;
    range.insert("start", start);
    range.insert("end", end);
    QJsonObject params;
    params.insert("textDocument", textDocument);
    params.insert("range", range);

    QJsonObject request;
    request.insert("jsonrpc", "2.0");
    request.insert("id", id);
    request.insert("method", "textDocument/inlayHint");
    request.insert("params", params);
    sendJsonRpc(request);
    return id;
}

// ---------------------------------------------------------------------------
// URI helpers
// ---------------------------------------------------------------------------
QString LanguageServerClient::toFileUri(const QString& filePath)
{
    return QUrl::fromLocalFile(QFileInfo(filePath).absoluteFilePath()).toString();
}

QString LanguageServerClient::fromFileUri(const QString& uri)
{
    return QUrl(uri).toLocalFile();
}

// ---------------------------------------------------------------------------
// Wire protocol
// ---------------------------------------------------------------------------

void LanguageServerClient::sendJsonRpc(const QJsonObject& message)
{
    if (process_ == nullptr || process_->state() != QProcess::Running) {
        return;
    }
    const QByteArray json = QJsonDocument(message).toJson(QJsonDocument::Compact);
    const QByteArray frame = "Content-Length: "
                             + QByteArray::number(json.size()) + "\r\n"
                             + "\r\n" + json;
    process_->write(frame);
}

void LanguageServerClient::onReadyRead()
{
    if (process_ == nullptr) {
        return;
    }
    buffer_.append(process_->readAllStandardOutput());
    tryParseFrames();
}

void LanguageServerClient::tryParseFrames()
{
    // Each frame: "Content-Length: N\r\n[optional headers]\r\n\r\n{json}".
    forever {
        const int headerEnd = buffer_.indexOf("\r\n\r\n");
        if (headerEnd < 0) {
            return;  // incomplete header; wait for more data
        }
        const QByteArray headerBlock = buffer_.left(headerEnd);
        int contentLength = -1;
        for (const QByteArray& line : headerBlock.split('\n')) {
            const QByteArray l = line.trimmed();
            // Qt 6 QByteArray::startsWith has no CaseInsensitive form;
            // compare against a lowercased copy instead.
            const QByteArray lower = l.toLower();
            if (lower.startsWith("content-length:")) {
                const QByteArray value = l.mid(int(strlen("Content-Length:"))).trimmed();
                bool ok = false;
                contentLength = value.toInt(&ok);
                if (!ok) contentLength = -1;
            }
        }
        if (contentLength < 0) {
            // Corrupt header — drop the frame header and try to resync.
            buffer_.remove(0, headerEnd + 4);
            continue;
        }
        const int bodyStart = headerEnd + 4;
        if (buffer_.size() - bodyStart < contentLength) {
            return;  // incomplete body; wait for more data
        }
        const QByteArray body = buffer_.mid(bodyStart, contentLength);
        buffer_.remove(0, bodyStart + contentLength);

        QJsonParseError parseError{};
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
            handleMessage(doc.object());
        }
    }
}

void LanguageServerClient::handleMessage(const QJsonObject& message)
{
    const QString method = message.value("method").toString();

    // Response to a request (no "method", has "id")?
    if (message.contains("id") && !message.contains("method")) {
        const QJsonValue idVal = message.value("id");
        const int id = idVal.toInt();
        if (id == initializeRequestId_ && !initialized_) {
            if (message.contains("error")) {
                // The server rejected the handshake (unknown options,
                // version mismatch...). Pretending this was success left a
                // running-but-dead server: no capabilities, every request
                // silently unanswered. Report it and drop the process —
                // reportServerFailure kills, detaches and queues the
                // notification, so nothing here may touch process_ again
                // (the handler synchronously calls stop()).
                const QJsonObject err = message.value("error").toObject();
                reportServerFailure(tr("language server rejected initialize: %1")
                                        .arg(err.value("message").toString()));
                return;
            }
            // initialize response — complete the handshake.
            initialized_ = true;
            everInitialized_ = true;
            serverCapabilities_ =
                message.value("result").toObject().value("capabilities").toObject();
            QJsonObject initialized;
            initialized.insert("jsonrpc", "2.0");
            initialized.insert("method", "initialized");
            initialized.insert("params", QJsonObject());
            sendJsonRpc(initialized);
            // Servers configured over LSP (not the command line) need the
            // settings pushed after the handshake; an empty settings object
            // is skipped so a server that expects no configuration is left
            // alone.
            if (!launch_.settings.isEmpty()) {
                sendDidChangeConfiguration(launch_.settings);
            }
            emit serverStarted();
            // Serve the callers that were waiting instead of polling: they run
            // after the ordinary "started" bookkeeping (this signal opens the
            // documents already in tabs), so a queued request sees a server
            // that has been told about the buffer it is asking about.
            readyGate_.open();
            return;
        }
        // R2-22: a JSON-RPC error carries no `result`, so every branch below
        // would parse it as an empty answer — "Nothing found at that position."
        // is exactly what a successful search with no hits prints, and there
        // was no way to tell the two apart. The initialize branch above has its
        // own, harsher handling (the server is unusable); for requests, name
        // what failed, unblock the waiter with the empty answer, and say why.
        const LspResponse::Error error = LspResponse::errorOf(message);
        if (completionRequests_.contains(id)) {
            const QString filePath = completionRequests_.take(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::Completion, error.message));
                emit completionReady(id, filePath, {});
                return;
            }
            QList<LspCompletionItem> items;
            QJsonArray rawItems;
            const QJsonValue result = message.value("result");
            if (result.isArray()) {
                rawItems = result.toArray();
            } else if (result.isObject()) {
                rawItems = result.toObject().value("items").toArray();
            }
            // clangd echoes the same candidate several times in
            // preprocessor contexts (ifdef/include arrive twice and more).
            // The label+kind+detail key folds those together without
            // collapsing distinct overloads (their prototypes differ).
            QSet<QString> seenItems;
            for (const QJsonValue& v : std::as_const(rawItems)) {
                const QJsonObject item = v.toObject();
                LspCompletionItem ci;
                ci.label = item.value("label").toString();
                ci.detail = item.value("detail").toString();
                ci.kind = item.value("kind").toInt();
                const QString dedupKey = ci.label + QLatin1Char('\x1F')
                                         + QString::number(ci.kind)
                                         + QLatin1Char('\x1F') + ci.detail;
                if (!seenItems.contains(dedupKey)) {
                    seenItems.insert(dedupKey);
                } else {
                    continue;
                }
                const QJsonValue doc = item.value("documentation");
                if (doc.isString()) {
                    ci.documentation = doc.toString();
                } else if (doc.isObject()) {
                    ci.documentation = doc.toObject().value("value").toString();
                }
                ci.insertText = item.value("insertText").toString();
                if (ci.insertText.isEmpty()) {
                    ci.insertText = ci.label;
                }
                const QJsonObject textEdit = item.value("textEdit").toObject();
                if (!textEdit.isEmpty()) {
                    const QString newText = textEdit.value("newText").toString();
                    if (!newText.isEmpty()) {
                        ci.insertText = newText;
                    }
                    // Keep the replace range: the editor must swap out the
                    // exact span the server chose, not guess the prefix.
                    const QJsonObject range =
                        textEdit.value("range").toObject();
                    if (!range.isEmpty()) {
                        const QJsonObject start =
                            range.value("start").toObject();
                        const QJsonObject end = range.value("end").toObject();
                        ci.hasTextEditRange = true;
                        ci.rangeStartLine =
                            start.value("line").toInt();
                        ci.rangeStartColumn =
                            start.value("character").toInt();
                        ci.rangeEndLine = end.value("line").toInt();
                        ci.rangeEndColumn =
                            end.value("character").toInt();
                    }
                }
                items.append(ci);
            }
            emit completionReady(id, filePath, items);
            return;
        }
        if (definitionRequests_.contains(id)) {
            const QString filePath = definitionRequests_.take(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::Definition, error.message));
                emit definitionReady(id, filePath, {});
                return;
            }
            // The result is Location | Location[] | LocationLink[] | null.
            // One destination is all the IDE can act on, so the first entry
            // wins; anything unparseable stays invalid ("not found").
            LspLocation location;
            const QJsonValue result = message.value("result");
            if (result.isObject()) {
                parseLocation(result.toObject(), location);
            } else if (result.isArray()) {
                const QJsonArray arr = result.toArray();
                for (const QJsonValue& v : arr) {
                    if (parseLocation(v.toObject(), location)) {
                        break;
                    }
                }
            }
            emit definitionReady(id, filePath, location);
            return;
        }
        const QString* locationOwner = nullptr;
        LspResponse::Kind locationKind = LspResponse::Kind::References;
        if (declarationRequests_.contains(id)) {
            locationOwner = &declarationRequests_[id];
            locationKind = LspResponse::Kind::Declaration;
        } else if (implementationRequests_.contains(id)) {
            locationOwner = &implementationRequests_[id];
            locationKind = LspResponse::Kind::Implementation;
        } else if (referencesRequests_.contains(id)) {
            locationOwner = &referencesRequests_[id];
        }
        if (locationOwner != nullptr) {
            const QString filePath = *locationOwner;
            declarationRequests_.remove(id);
            implementationRequests_.remove(id);
            referencesRequests_.remove(id);
            if (error.present) {
                emit requestFailed(
                    LspResponse::describe(locationKind, error.message));
                emit locationsReady(id, filePath, {});
                return;
            }
            // Declaration/implementation: Location | Location[] | LocationLink[]
            // | null. References: Location[] | null.
            QList<LspLocation> locations;
            const QJsonValue result = message.value("result");
            if (result.isObject()) {
                LspLocation location;
                if (parseLocation(result.toObject(), location)) {
                    locations.append(location);
                }
            } else if (result.isArray()) {
                const QJsonArray arr = result.toArray();
                locations.reserve(arr.size());
                for (const QJsonValue& v : arr) {
                    LspLocation location;
                    if (parseLocation(v.toObject(), location)) {
                        locations.append(location);
                    }
                }
            }
            emit locationsReady(id, filePath, locations);
            return;
        }
        if (signatureHelpRequests_.contains(id)) {
            signatureHelpRequests_.remove(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::SignatureHelp, error.message));
                emit signatureHelpReady(id, {});
                return;
            }
            // result: SignatureHelp | null. Only the ACTIVE signature is
            // shown; its activeParameter maps into the label if clangd
            // names the range as [start,end] (it does; a plain string is
            // the fallback and gets a -1 range = no bolding).
            LspSignatureHelp help;
            const QJsonObject result = message.value("result").toObject();
            const QJsonArray signatures =
                result.value("signatures").toArray();
            const int activeSignature =
                result.value("activeSignature").toInt(0);
            if (activeSignature >= 0
                && activeSignature < signatures.size()) {
                const QJsonObject signature =
                    signatures.at(activeSignature).toObject();
                help.label = signature.value("label").toString();
                const int activeParameter =
                    result.value("activeParameter").toInt(0);
                const QJsonArray parameters =
                    signature.value("parameters").toArray();
                if (activeParameter >= 0
                    && activeParameter < parameters.size()) {
                    const QJsonValue labelValue =
                        parameters.at(activeParameter).toObject()
                            .value("label");
                    if (labelValue.isArray()) {
                        help.paramStart =
                            labelValue.toArray().at(0).toInt(-1);
                        help.paramEnd =
                            labelValue.toArray().at(1).toInt(-1);
                    } else if (labelValue.isString()) {
                        help.paramStart = help.label.indexOf(
                            labelValue.toString());
                        if (help.paramStart >= 0) {
                            help.paramEnd =
                                help.paramStart
                                + labelValue.toString().size();
                        }
                    }
                }
            }
            emit signatureHelpReady(id, help);
            return;
        }
        if (documentSymbolRequests_.contains(id)) {
            const QString filePath = documentSymbolRequests_.take(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::DocumentSymbols, error.message));
                emit documentSymbolsReady(id, filePath, {});
                return;
            }
            // result: DocumentSymbol[] (hierarchical) | SymbolInformation[]
            // (flat) | null — both parsed into LspSymbol trees.
            QList<LspSymbol> symbols;
            const QJsonValue result = message.value("result");
            if (result.isArray()) {
                const QJsonArray arr = result.toArray();
                for (const QJsonValue& v : arr) {
                    LspSymbol symbol;
                    const QJsonObject obj = v.toObject();
                    // DocumentSymbol has `range`; SymbolInformation has
                    // `location`. Probe both, prefer the hierarchical shape.
                    if (obj.contains("range")
                        ? parseDocumentSymbol(obj, symbol)
                        : parseSymbolInformation(obj, symbol)) {
                        symbols.append(symbol);
                    }
                }
            }
            emit documentSymbolsReady(id, filePath, symbols);
            return;
        }
        if (renameRequests_.contains(id)) {
            renameRequests_.remove(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::Rename, error.message));
                emit renameReady(id, {});
                return;
            }
            // result: WorkspaceEdit | null (null = nothing renameable).
            emit renameReady(id, parseWorkspaceEdit(message.value("result")));
            return;
        }
        if (codeActionRequests_.contains(id)) {
            codeActionRequests_.remove(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::CodeActions, error.message));
                emit codeActionsReady(id, {});
                return;
            }
            // result: (Command | CodeAction)[] | null. Commands carry no
            // edit; only actions with a workspace edit are surfaced.
            QList<LspCodeAction> actions;
            for (const QJsonValue& v :
                 message.value("result").toArray()) {
                const QJsonObject obj = v.toObject();
                LspCodeAction action;
                action.title = obj.value("title").toString();
                action.kind = obj.value("kind").toString();
                if (action.title.isEmpty()) {
                    continue;
                }
                action.edits = parseWorkspaceEdit(obj.value("edit"));
                actions.append(action);
            }
            emit codeActionsReady(id, actions);
            return;
        }
        if (formattingRequests_.contains(id)) {
            const QString uri = formattingRequests_.take(id);
            const QString filePath = fromFileUri(uri);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::Formatting, error.message));
                emit formattingReady(id, filePath, {});
                return;
            }
            // result: TextEdit[] | null. Unlike a workspace edit there is no
            // file map — every edit belongs to the document that was asked
            // about, so the URI comes from the request table.
            QList<LspTextEdit> edits;
            for (const QJsonValue& v : message.value("result").toArray()) {
                LspTextEdit edit;
                if (parseTextEdit(v.toObject(), filePath, edit)) {
                    edits.append(edit);
                }
            }
            emit formattingReady(id, filePath, edits);
            return;
        }
        if (hoverRequests_.contains(id)) {
            const QString filePath = fromFileUri(hoverRequests_.take(id));
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::Hover, error.message));
                emit hoverReady(id, filePath, {});
                return;
            }
            LspHover hover;
            parseHoverResult(message.value("result"), hover);
            emit hoverReady(id, filePath, hover);
            return;
        }
        if (workspaceSymbolRequests_.contains(id)) {
            workspaceSymbolRequests_.remove(id);
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::WorkspaceSymbols, error.message));
                emit workspaceSymbolsReady(id, {});
                return;
            }
            // result: SymbolInformation[] | WorkspaceSymbol[] | null.
            QList<LspSymbol> symbols;
            for (const QJsonValue& v : message.value("result").toArray()) {
                const QJsonObject object = v.toObject();
                LspSymbol symbol;
                if (object.contains("location")
                    ? parseSymbolInformation(object, symbol)
                    : parseDocumentSymbol(object, symbol)) {
                    if (symbol.filePath.isEmpty() && object.contains("location")) {
                        symbol.filePath = fromFileUri(
                            object.value("location").toObject()
                                .value("uri").toString());
                    }
                    symbols.append(symbol);
                }
            }
            emit workspaceSymbolsReady(id, symbols);
            return;
        }
        if (rangeFormattingRequests_.contains(id)) {
            const QString filePath =
                fromFileUri(rangeFormattingRequests_.take(id));
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::RangeFormatting, error.message));
                emit rangeFormattingReady(id, filePath, {});
                return;
            }
            QList<LspTextEdit> edits;
            for (const QJsonValue& v : message.value("result").toArray()) {
                LspTextEdit edit;
                if (parseTextEdit(v.toObject(), filePath, edit)) {
                    edits.append(edit);
                }
            }
            emit rangeFormattingReady(id, filePath, edits);
            return;
        }
        if (documentHighlightRequests_.contains(id)) {
            const QString filePath =
                fromFileUri(documentHighlightRequests_.take(id));
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::DocumentHighlights, error.message));
                emit documentHighlightsReady(id, filePath, {});
                return;
            }
            QList<LspDocumentHighlight> highlights;
            for (const QJsonValue& v : message.value("result").toArray()) {
                const QJsonObject object = v.toObject();
                const LspRange range = parseRange(object.value("range").toObject());
                LspDocumentHighlight highlight;
                highlight.line = range.startLine;
                highlight.column = range.startColumn;
                highlight.endLine = range.endLine;
                highlight.endColumn = range.endColumn;
                highlight.kind = object.value("kind").toInt(0);
                highlights.append(highlight);
            }
            emit documentHighlightsReady(id, filePath, highlights);
            return;
        }
        if (foldingRangeRequests_.contains(id)) {
            const QString filePath = fromFileUri(foldingRangeRequests_.take(id));
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::FoldingRanges, error.message));
                emit foldingRangesReady(id, filePath, {});
                return;
            }
            QList<LspFoldingRange> ranges;
            for (const QJsonValue& v : message.value("result").toArray()) {
                const QJsonObject object = v.toObject();
                if (!object.contains("startLine")) {
                    continue;
                }
                LspFoldingRange range;
                range.startLine = object.value("startLine").toInt();
                range.endLine = object.value("endLine").toInt(range.startLine);
                range.kind = object.value("kind").toString();
                ranges.append(range);
            }
            emit foldingRangesReady(id, filePath, ranges);
            return;
        }
        if (semanticTokensRequests_.contains(id)) {
            const QString filePath =
                fromFileUri(semanticTokensRequests_.take(id));
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::SemanticTokens, error.message));
                emit semanticTokensReady(id, filePath, {});
                return;
            }
            QList<int> data;
            const QJsonArray raw = message.value("result")
                                       .toObject()
                                       .value("data")
                                       .toArray();
            data.reserve(raw.size());
            for (const QJsonValue& v : raw) {
                data.append(v.toInt());
            }
            emit semanticTokensReady(id, filePath, data);
            return;
        }
        if (inlayHintRequests_.contains(id)) {
            const QString filePath = fromFileUri(inlayHintRequests_.take(id));
            if (error.present) {
                emit requestFailed(LspResponse::describe(
                    LspResponse::Kind::InlayHints, error.message));
                emit inlayHintsReady(id, filePath, {});
                return;
            }
            QList<LspInlayHint> hints;
            for (const QJsonValue& v : message.value("result").toArray()) {
                const QJsonObject object = v.toObject();
                const QJsonObject position =
                    object.value("position").toObject();
                LspInlayHint hint;
                hint.line = position.value("line").toInt();
                hint.column = position.value("character").toInt();
                hint.label = inlayHintLabel(object.value("label"));
                hint.kind = object.value("kind").toInt(0);
                if (!hint.label.isEmpty()) {
                    hints.append(hint);
                }
            }
            emit inlayHintsReady(id, filePath, hints);
            return;
        }
        return;
    }

    if (method == "textDocument/publishDiagnostics") {
        handlePublishDiagnostics(message.value("params").toObject());
        return;
    }
    if (method == "window/logMessage" || method == "window/showMessage") {
        // Server-side chatter: surface it in the clangd log channel.
        const QJsonObject params = message.value("params").toObject();
        const QString text = params.value("message").toString().trimmed();
        if (!text.isEmpty()) {
            QString prefix;
            switch (params.value("type").toInt(4)) {
            case 1: prefix = QStringLiteral("[error] "); break;
            case 2: prefix = QStringLiteral("[warn] "); break;
            case 3: prefix = QStringLiteral("[info] "); break;
            default: break;
            }
            emit serverLog(prefix + text);
        }
        return;
    }
    // Other notifications ($/progress, telemetry, ...) are ignored — this
    // client only cares about diagnostics, completion, go-to-definition
    // and the server log.
}

void LanguageServerClient::handlePublishDiagnostics(const QJsonObject& params)
{
    const QString uri = params.value("uri").toString();
    if (uri.isEmpty()) {
        return;
    }
    const QString filePath = fromFileUri(uri);

    QList<LspDiagnostic> diagnostics;
    const QJsonArray rawDiags = params.value("diagnostics").toArray();
    for (const QJsonValue& v : rawDiags) {
        const QJsonObject d = v.toObject();
        LspDiagnostic diag;
        const LspRange range = parseRange(d.value("range").toObject());
        diag.startLine = range.startLine;
        diag.startColumn = range.startColumn;
        diag.endLine = range.endLine;
        diag.endColumn = range.endColumn;
        diag.severity = d.value("severity").toInt(1);
        diag.message = d.value("message").toString();
        diag.code = d.value("code").toVariant().toString();
        diagnostics.append(diag);
    }
    emit diagnosticsReady(filePath, diagnostics);
}

}  // namespace LightCpp::App
