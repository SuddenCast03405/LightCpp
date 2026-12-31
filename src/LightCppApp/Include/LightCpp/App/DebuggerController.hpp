// DebuggerController — drives an external debugger over its console
// interface, one process per debug session:
//
//   GDB   — gdb --interpreter=mi2: GDB/MI framed commands (-break-insert,
//           -exec-run, -exec-next ...), *stopped events parsed for the
//           breakpoint's file:line. Any GDB 12+ works.
//   LLDB  — lldb with classic commands (breakpoint set / run / n / s /
//           finish / quit); the (lldb) prompt delimits the output. Any
//           LLDB 15+ works.
//   cdb   — the Windows debuggers console (cdb.exe, ships with the Windows
//           SDK debuggers and with Visual Studio): .lines, bp `file:line`,
//           g / p / t / gu / q. This is what debugs MSVC-built binaries;
//           anything VS2012 (toolset v11.0) or newer produces is fine.
//
// Breakpoints: GDB deletes one breakpoint by location, cdb and LLDB cannot
// (see removeBreakpointCommands() for the sessions that established that), so
// removal there is "clear all, re-arm the rest". That needs the controller to
// remember what it planted: armed_.
//
// The controller is deliberately thin: it maps menu actions to commands,
// parses just enough output to know "paused here" / "resumed" / "exited",
// and forwards every console line to the log signal. Inspection lives in
// DebugInspector (the questions) and in each plugin's DebuggerDialect (the
// command spelling); writeCommand() keeps the raw console available.

#pragma once

#include <QObject>
#include <QHash>
#include <QJsonObject>
#include <QPair>
#include <QProcess>
#include <QString>
#include <QStringList>

#include <memory>

#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Settings/SettingsTypes.hpp"
#include "LightCpp/Workbench/DebugSymbols.hpp"

class QTcpSocket;

namespace LightCpp::App {

/// One source breakpoint, 0-based line like every editor coordinate here.
struct DebugBreakpoint {
    QString filePath;
    int line = 0;
};

class DebuggerController : public QObject {
    Q_OBJECT
public:
    enum class Backend {
        Unknown,
        Gdb,   ///< GDB/MI (gdb --interpreter=mi2)
        Lldb,  ///< LLDB command line
        Cdb,   ///< cdb.exe (Windows debuggers / MSVC)
        Dap,   ///< Debug Adapter Protocol over stdio (any language)
    };

    explicit DebuggerController(QObject* parent = nullptr);
    ~DebuggerController() override;

    /// The debugger executable to launch on the next start(). The backend is
    /// derived from the file name (gdb/lldb/cdb).
    void setDebuggerPath(const QString& path);
    [[nodiscard]] QString debuggerPath() const { return debuggerPath_; }
    [[nodiscard]] Backend backend() const { return backend_; }
    /// The backend the live session actually speaks. Differs from backend()
    /// only before the first start(): derived from the path set last.
    [[nodiscard]] Backend sessionBackend() const { return sessionBackend_; }

    /// Arguments placed before the debug target's path, supplied by the
    /// plugin that owns this debugger (e.g. {"--interpreter=mi2","--quiet"}
    /// for gdb). Empty keeps the built-in arguments, so a session behaves
    /// exactly as before when no plugin answers.
    void setLaunchArguments(const QStringList& arguments)
    {
        launchArguments_ = arguments;
    }
    [[nodiscard]] const QStringList& launchArguments() const
    {
        return launchArguments_;
    }

    /// Extra command-line arguments from the Debugger settings page. They are
    /// inserted after the plugin's arguments and before the target path, so
    /// the debugger reads them as its own options.
    void setExtraLaunchArguments(const QStringList& arguments)
    {
        extraLaunchArguments_ = arguments;
    }
    [[nodiscard]] const QStringList& extraLaunchArguments() const
    {
        return extraLaunchArguments_;
    }

    /// Environment variables added to the debugger process, as name/value
    /// pairs. Entries without a usable name are the caller's problem; the
    /// session skips them.
    void setEnvironment(const QList<QPair<QString, QString>>& environment)
    {
        environment_ = environment;
    }
    [[nodiscard]] const QList<QPair<QString, QString>>& environment() const
    {
        return environment_;
    }

    /// "gdb" / "lldb" / "cdb" / "dap", or empty when the path names no known
    /// backend. This is the key the Debugger settings page stores settings
    /// under.
    [[nodiscard]] QString backendKey() const;

    /// Which wire protocol the plugin says this profile speaks.
    ///
    /// A DAP adapter is not recognisable by its file name (debugpy is
    /// `python`, delve is `dlv`, and both are also ordinary tools), so the
    /// backend is selected from the plugin's answer, not from the path.
    /// Setting `Dap` makes backend() report Backend::Dap regardless of name.
    void setProtocolKind(LightCpp::Plugin::DebugProtocolKind kind);
    [[nodiscard]] LightCpp::Plugin::DebugProtocolKind protocolKind() const
    {
        return protocolKind_;
    }

    /// The protocol id sent in DAP's `initialize` request (the plugin's
    /// profile id, e.g. "debugpy" / "delve" / "vscode-js").
    void setDapAdapterId(const QString& adapterId) { dapAdapterId_ = adapterId; }
    [[nodiscard]] const QString& dapAdapterId() const { return dapAdapterId_; }

    /// How a new session should print values: pretty-printing, path
    /// rewriting, symbol search paths, extra symbol files and natvis.
    ///
    /// The commands themselves are the symbol layer's business
    /// (LightCppWorkbench's DebugSymbols); this controller only decides where
    /// they go in the start batch — after the backend's own prologue and
    /// before the first breakpoint and the run/resume, because a display
    /// switch applied after the target stopped would leave the tree the user
    /// is looking at in raw form.
    ///
    /// A live session keeps the settings it started with; DAP sessions
    /// ignore them, as the adapter owns its own display options.
    void setSymbolSettings(
        const LightCpp::Workbench::Debug::SymbolSettings& settings)
    {
        symbolSettings_ = settings;
    }
    [[nodiscard]] const LightCpp::Workbench::Debug::SymbolSettings&
    symbolSettings() const
    {
        return symbolSettings_;
    }

    /// Static launch/attach fields the adapter needs (`type`, `mode`, ...).
    /// startDap() merges these under the caller's arguments.
    void setDapLaunchDefaults(const QJsonObject& defaults)
    {
        dapLaunchDefaults_ = defaults;
    }

    /// How the adapter is reached. Most adapters (debugpy, dlv, js-debug)
    /// listen on a TCP port; a few speak the framed protocol on stdio. The
    /// port is allocated by the host and substituted for `{dapPort}` in the
    /// profile's launch arguments.
    enum class DapTransport { Stdio, Tcp };
    void setDapTransport(DapTransport transport) { dapTransport_ = transport; }
    [[nodiscard]] DapTransport dapTransport() const { return dapTransport_; }
    [[nodiscard]] quint16 dapPort() const { return dapPort_; }

    /// Replace the framing adapter. A plugin may supply one when its adapter
    /// speaks a vendor dialect of DAP; nullptr means the host's built-in
    /// Content-Length framing. The controller takes ownership.
    void setProtocolAdapter(
        std::unique_ptr<LightCpp::Plugin::DebugProtocolAdapter> adapter);

    /// Start a DAP session. `arguments` is the body of the `launch` (or
    /// `attach`) request; the controller adds `program`/`cwd` when absent.
    /// Unlike startAttached(), this does not pretend the request is a console
    /// command list.
    bool startDap(const QString& program, const QString& workDir,
                  const QJsonObject& arguments, bool attach,
                  const QList<DebugBreakpoint>& breakpoints);

    /// Send one DAP request on a live DAP session and return its sequence
    /// number. Returns 0 when the session is not DAP. `dapResponse` carries
    /// the matching answer; the controller handles the requests it needs and
    /// forwards every answer, so an inspector can share the same stream.
    qint64 sendDapRequest(const QString& command,
                          const QJsonObject& arguments = {});

    /// The thread the adapter last reported as stopped. 0 until the first
    /// stop; the inspector uses it when no thread has been selected.
    [[nodiscard]] int dapThreadId() const { return dapThreadId_; }
    [[nodiscard]] bool isDapSession() const
    {
        return sessionBackend_ == Backend::Dap;
    }

    /// Human-readable name for logs ("GDB (mi2)", "LLDB", "cdb").
    [[nodiscard]] QString backendName() const;

    /// True when the exe name maps to a supported backend.
    [[nodiscard]] static bool isSupportedDebugger(const QString& exePath);

    /// Launch the debugger on `exePath` with `breakpoints` already planted.
    /// Returns false (and logs why) when the debugger path is missing.
    bool start(const QString& exePath, const QString& workDir,
               const QList<DebugBreakpoint>& breakpoints);

    /// Start a session that attaches instead of running a program.
    ///
    /// `exePath` is still required: attach-to-process reads symbols from it
    /// (gdb can derive them from the pid, but the backtrace is nameless
    /// without them), and it is the only way the panel can map a frame to a
    /// file. `attachCommands` come from the plugin's dialect, in order; this
    /// function neither knows nor reorders them. `resumeAfterAttach` is true
    /// for a live process (attach leaves it stopped, the user expects to run)
    /// and false for a core file (there is nothing to run).
    bool startAttached(const QString& exePath, const QString& workDir,
                       const QStringList& attachCommands,
                       bool resumeAfterAttach);

    /// Pause the running target (the Pause button).
    ///
    /// `interruptCommand` is the plugin's spelling of it; a DAP session
    /// ignores it and sends the protocol's `pause` request instead. The
    /// controller gates the call — only a session that is running and not
    /// already stopped may be interrupted — because "interrupt" on an idle
    /// debugger produces an error record that would surface as a spurious
    /// failure.
    void interrupt(const QString& interruptCommand);

    /// True while the target is stopped at a breakpoint / after a pause.
    [[nodiscard]] bool isPaused() const { return paused_; }

    /// Kill the session: disconnect, kill the process, wait. Safe to call
    /// when nothing is running.
    void stop();

    [[nodiscard]] bool isRunning() const;

    /// Add/remove one breakpoint while the session is live (no-op otherwise).
    /// Removing one breakpoint must never remove another: what the backend
    /// cannot do by location is done by re-arming the rest (armed_).
    void addBreakpoint(const DebugBreakpoint& bp);
    void removeBreakpoint(const DebugBreakpoint& bp);

    // --- execution control ------------------------------------------------
    void cont();      ///< resume after a pause
    void stepOver();  ///< next line, over calls
    void stepInto();  ///< next line, into calls
    void stepOut();   ///< run to the caller

    /// Send a raw console command (GDB/MI when the backend is GDB).
    void writeCommand(const QString& command);

signals:
    /// Every console line the debugger produced (before parsing).
    ///
    /// For GDB this is the *unwrapped* text of console records: the raw
    /// ~"...\n" form goes to rawLine() instead. Without that split the same
    /// text arrived on this signal twice (once raw, once unwrapped), and a
    /// consumer building an answer out of it saw every line duplicated.
    void logLine(const QString& line);
    /// The MI record exactly as gdb printed it, before any unwrapping. Only
    /// for the raw console window: nothing should parse this.
    void rawLine(const QString& line);
    /// The debuggee's own stdout, when the backend can separate it.
    void targetOutput(const QString& text);
    /// The session is live and the breakpoints are planted.
    void started();
    /// The debugger process ended.
    void stopped();
    /// The target paused: breakpoint hit or signal. `file` may be empty when
    /// the backend did not report a position; line is 0-based.
    void paused(const QString& file, int line);
    /// The target is executing again.
    void resumed();

    /// One DAP response, after the controller has matched it to a request.
    /// Emitted for every answer (including the handshake ones), so a consumer
    /// that shares the request stream can update its own state. `body` is the
    /// response body; `message` is DAP's error text on failure.
    void dapResponse(qint64 requestSequence, const QString& command,
                     bool success, const QJsonObject& body,
                     const QString& message);
    /// One DAP event (stopped / continued / output / terminated / ...).
    void dapEvent(const QString& event, const QJsonObject& body);

private:
    void onReadyRead();
    void handleLine(const QString& line);

    /// Disconnect and delete process_ without asking it to quit. Used by
    /// stop() once the graceful quit was written, and by the failed-start
    /// path where there is nothing to talk to.
    void discardProcess();
    /// Undo what start() had already set up when the process never came up
    /// (FailedToStart). Reports the failure and returns false for it.
    bool abortStart();

    // --- per-backend output parsing ---------------------------------------
    void handleGdbLine(const QString& line);
    void handleLldbLine(const QString& line);
    void handleCdbLine(const QString& line);

    // --- DAP --------------------------------------------------------------
    /// First request after the process is up: initialize.
    void beginDapSession();
    [[nodiscard]] QJsonObject initializeArguments() const;
    /// Feed one decoded message to the DAP state machine.
    void handleDapMessage(const LightCpp::Plugin::DebugProtocolEvent& message);
    void handleDapResponse(const LightCpp::Plugin::DebugProtocolEvent& message);
    void handleDapEvent(const LightCpp::Plugin::DebugProtocolEvent& message);
    /// Adapter-to-client request; `startDebugging` opens the child session
    /// js-debug uses for the actual Node/browser target.
    void handleDapReverseRequest(
        const LightCpp::Plugin::DebugProtocolEvent& message);
    void respondToDapRequest(const LightCpp::Plugin::DebugProtocolEvent& message,
                             bool success, const QString& error = {});
    void beginDapChildSession();
    void connectDapChildSocket();
    void closeDapChildSocket();
    /// Send setBreakpoints for everything armed, then configurationDone.
    /// Called as soon as the adapter says it is ready for it.
    void applyDapBreakpointsIfReady();
    /// Send configurationDone once every setBreakpoints answer is in.
    void finishDapConfigurationIfReady();
    /// `setBreakpoints` for the file `bp.filePath` belongs to, rebuilt from
    /// the controller's armed list so one removal cannot drop another.
    void sendDapBreakpointsFor(const QString& filePath);
    [[nodiscard]] QList<int> dapBreakpointLines(const QString& filePath) const;
    void resetDapState();
    void sendDapExecution(const QString& command);
    void connectDapSocket();
    void closeDapSocket();
    void writeDapPacket(const QByteArray& packet);
    [[nodiscard]] QString expandDapArgument(const QString& argument) const;

    // --- per-backend command building -------------------------------------
    // Breakpoints are not here: they are the three free functions below, so a
    // test can check the dialect without a debugger to talk to.
    QStringList startCommands(const QList<DebugBreakpoint>& breakpoints) const;
    /// The symbol layer's commands for the session backend, in the order they
    /// must be written. Empty for DAP (no console) and for a backend with no
    /// equivalent of a setting — the log then shows nothing was attempted.
    [[nodiscard]] QStringList symbolStartupCommands() const;
    /// Shared tail of start()/startAttached(): process setup, launch, the
    /// initial command batch. `commands` replaces startCommands() entirely.
    bool launch(const QString& exePath, const QString& workDir,
                const QList<DebugBreakpoint>& breakpoints,
                const QStringList& commands);
    QString contCommand() const;
    QString stepOverCommand() const;
    QString stepIntoCommand() const;
    QString stepOutCommand() const;
    QString quitCommand() const;

    enum class PendingBreakpointKind { Add, Remove };
    struct PendingBreakpointOperation {
        PendingBreakpointKind kind;
        DebugBreakpoint breakpoint;
    };

    QProcess* process_ = nullptr;
    QTcpSocket* dapSocket_ = nullptr;
    /// The js-debug target session. It is a second connection to the same
    /// adapter process; once up it replaces the parent as the request target.
    QTcpSocket* dapChildSocket_ = nullptr;
    std::unique_ptr<LightCpp::Plugin::DebugProtocolAdapter> dapChildAdapter_;
    bool dapChildActive_ = false;
    QJsonObject dapChildLaunchConfiguration_;
    QString dapChildLaunchRequest_ = QStringLiteral("launch");
    DapTransport dapTransport_ = DapTransport::Stdio;
    quint16 dapPort_ = 0;
    QString debuggerPath_;
    /// Plugin-supplied prefix arguments; empty = built-in defaults.
    QStringList launchArguments_;
    /// Settings-page arguments, inserted before the target path.
    QStringList extraLaunchArguments_;
    /// Environment additions for the debugger process.
    QList<QPair<QString, QString>> environment_;
    /// Symbol-layer switches sent at session start.
    LightCpp::Workbench::Debug::SymbolSettings symbolSettings_;
    Backend backend_ = Backend::Unknown;  // selected for the next session
    Backend sessionBackend_ = Backend::Unknown;  // immutable while process_ is live
    QString exePath_;
    bool running_ = false;       // start() succeeded, stop() not yet
    /// errorOccurred(FailedToStart) is delivered from inside start(), so the
    /// handler cannot clean up without freeing process_ under start()'s own
    /// feet. It raises this flag and start() does the cleanup instead.
    bool startFailed_ = false;
    bool paused_ = false;        // target currently stopped
    bool executionCommandPending_ = false;  // GDB command awaiting *running/*stopped/^error
    QStringList pendingCommands_;         // sent once the process is up
    QByteArray outputBuffer_;             // partial line accumulation
    /// cdb prints the breakpoint-hit banner first and the source line
    /// (file:line) several lines later — remember to look for it.
    bool pendingCdbBreakpoint_ = false;
    /// Every breakpoint this session believes is planted, in planting order.
    /// cdb and LLDB can only delete all breakpoints at once, so removing one
    /// means re-arming these afterwards; without the list the removal would
    /// have to be "clear everything", which is what used to happen.
    QList<DebugBreakpoint> armed_;
    /// GDB changes are committed to armed_ only after the matching MI result.
    QHash<quint64, PendingBreakpointOperation> pendingBreakpointOperations_;
    quint64 nextMiToken_ = 1;

    // --- DAP session state ------------------------------------------------
    LightCpp::Plugin::DebugProtocolKind protocolKind_ =
        LightCpp::Plugin::DebugProtocolKind::GdbMi;
    std::unique_ptr<LightCpp::Plugin::DebugProtocolAdapter> protocolAdapter_;
    QString dapAdapterId_;
    QJsonObject dapLaunchDefaults_;
    /// Body of the launch/attach request. `program` and `cwd` are filled in
    /// by startDap() when the caller did not supply them.
    QJsonObject dapSessionArguments_;
    bool dapAttachSession_ = false;
    qint64 nextDapSequence_ = 1;
    /// Requests sent but not yet answered: sequence -> command.
    QHash<qint64, QString> dapPendingRequests_;
    bool dapInitialized_ = false;
    bool dapLaunchSent_ = false;
    bool dapLaunchAnswered_ = false;
    bool dapInitializedEventSeen_ = false;
    bool dapBreakpointsSent_ = false;
    int dapBreakpointsPending_ = 0;
    bool dapConfigurationDone_ = false;
    bool dapSessionStarted_ = false;
    int dapThreadId_ = 0;
    /// The stackTrace request whose answer carries the pause position.
    qint64 dapPauseRequest_ = 0;
};

// --- breakpoint dialects ---------------------------------------------------
//
// Free functions rather than members: each one is a claim about what a
// debugger's console accepts, and the only way to check such a claim is to
// ask the debugger. The sessions behind each line are recorded in
// DebuggerControllerTests.cpp and in the batch report.

/// The symbol layer's backend for a controller backend. DAP and Unknown map
/// to Unknown so no console command is generated for them.
[[nodiscard]] LightCpp::Workbench::Debug::Backend symbolBackend(
    DebuggerController::Backend backend);

/// Parse an LLDB frame line into a normalized source path and 0-based line.
/// Handles POSIX paths, Windows drive-letter paths and LLDB's optional column.
[[nodiscard]] bool parseLldbFrameLocation(const QString& outputLine,
                                          QString& filePath,
                                          int& zeroBasedLine);

/// "file:line" with a 1-based line and forward slashes — the form GDB and cdb
/// accept. DebugBreakpoint::line is 0-based like every editor coordinate here.
[[nodiscard]] QString breakpointLocation(const DebugBreakpoint& bp);

/// The command that plants `bp` in a live session.
[[nodiscard]] QString addBreakpointCommand(DebuggerController::Backend backend,
                                           const DebugBreakpoint& bp);

/// The commands that take `target` out of a live session while leaving
/// `stillArmed` planted, in the order they must be written.
///
/// GDB has a delete-by-location (`clear`), so it answers with one command.
/// cdb and LLDB do not, and their breakpoint ids are not addressable from a
/// location — so they clear *all* breakpoints and re-arm the rest. A removal
/// that returned only the clear-all would silently drop every other
/// breakpoint the user still has.
[[nodiscard]] QStringList removeBreakpointCommands(
    DebuggerController::Backend backend, const DebugBreakpoint& target,
    const QList<DebugBreakpoint>& stillArmed);

// --- symbol layer ----------------------------------------------------------

/// The symbol layer's dialect for `backend`. `Dap` maps to `Unknown`: its
/// adapter formats values itself, so there is no console to write to.
[[nodiscard]] LightCpp::Workbench::Debug::Backend
symbolBackend(DebuggerController::Backend backend);

/// Translate the `debug.symbols` preferences into the symbol layer's own
/// shape. The natvis list is not copied as written: the search order is
/// applied here, because "later files win" is the rule the user is relying on
/// when the same type is visualised twice.
[[nodiscard]] LightCpp::Workbench::Debug::SymbolSettings symbolSettingsFrom(
    const LightCpp::Settings::DebugSymbols& settings);

/// The settings a session actually starts with: `backendBlock` (the per-backend
/// block behind the Debugger page — pretty-printing, symbol search paths) plus
/// the global `debug.symbols` preferences, which own the disjoint rest (source
/// mappings, natvis, extra symbol files, the two display switches).
///
/// The two documents must not overlap: a switch with two owners has no answer
/// to "which one did the session use".
[[nodiscard]] LightCpp::Workbench::Debug::SymbolSettings mergeSymbolSettings(
    const LightCpp::Workbench::Debug::SymbolSettings& backendBlock,
    const LightCpp::Settings::DebugSymbols& preferences);

}  // namespace LightCpp::App
