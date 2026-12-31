// Debugger support — the part of debugging a plugin owns.
//
// lightcpp.1.md §1 puts "调试功能底层支持" in cpp-base and every other
// debugging feature (views, variable inspection, watch windows) behind it.
// The boundary follows the one drawn for language servers: the *protocol* is
// the host's, the *knowledge of a particular debugger* is the plugin's.
//
// What stays in the host: one QProcess per session, the MI / classic-console
// command set, output parsing, breakpoint bookkeeping. That code is identical
// whichever debugger runs, and a plugin implementing it would need the whole
// controller, not an interface.
//
// What moves here: which debuggers exist, what they are called on PATH, how
// they are started. With no plugin answering, the IDE has no debugger at all —
// which is the honest meaning of "debug support ships with cpp-base".

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>  // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// Wire protocol family spoken by a debugger backend (API-07).
enum class DebugProtocolKind {
    GdbMi,
    Dap,
    Console,
};

/// How a DAP adapter is reached. debugpy, delve and js-debug listen on a TCP
/// port; a few adapters speak Content-Length framing on stdin/stdout. The host
/// allocates the port and substitutes it for `{dapPort}` in the profile's
/// launchArguments, so a plugin never has to guess a free one.
enum class DebugAdapterTransport {
    Stdio,
    Tcp,
};

/// Capability flags advertised by a debugger profile/adapter (API-07).
struct DebugSessionCapabilities {
    bool supportsConditionalBreakpoints = true;
    bool supportsFunctionBreakpoints = false;
    bool supportsWatchpoints = false;
    bool supportsEvaluateHover = true;
    bool supportsDisassembly = false;
    bool supportsMemoryRead = false;
    bool supportsPrettyPrinters = false;
};

/// Declarative rule describing how to display a complex variable type (API-07).
struct DataVisualizerRule {
    QString typePattern;
    QString summaryExpression;
    QString childrenExpression;
};

/// Structured event decoded from a debugger protocol stream (API-07).
///
/// The console protocols have no second channel, so an "event" was all there
/// was. DAP distinguishes responses (the answer to one numbered request) from
/// events (something the adapter reports unprompted). Both arrive through the
/// same decoder, so the shape carries enough to tell them apart:
/// `requestSequence`, `command` and `success` are filled for a response and
/// left empty for an event.
enum class DebugProtocolMessageKind {
    Event,
    Response,
    /// A request the adapter sends to the client (DAP reverse request),
    /// e.g. js-debug's `startDebugging`.
    Request,
};

struct DebugProtocolEvent {
    QString event;
    /// Event body, response body, or reverse-request arguments.
    QJsonObject body;
    qint64 sequence = 0;
    DebugProtocolMessageKind kind = DebugProtocolMessageKind::Event;
    qint64 requestSequence = 0;
    QString command;
    bool success = true;
    QString message;

    [[nodiscard]] bool isValid() const
    {
        if (kind == DebugProtocolMessageKind::Response
            || kind == DebugProtocolMessageKind::Request) {
            return !command.isEmpty();
        }
        return !event.isEmpty();
    }
};

/// Optional protocol framing adapter (e.g., DAP Content-Length packets).
class DebugProtocolAdapter {
public:
    virtual ~DebugProtocolAdapter() = default;

    [[nodiscard]] virtual DebugProtocolKind protocolKind() const = 0;
    [[nodiscard]] virtual QByteArray
    encodeRequest(const QString& command, const QJsonObject& arguments,
                  qint64 sequence) const = 0;
    [[nodiscard]] virtual QList<DebugProtocolEvent>
    decodeStream(const QByteArray& chunk) = 0;
};

/// One debugger engine a plugin knows how to drive.
struct DebuggerProfile {
    /// Stable id, e.g. "gdb" / "lldb" / "cdb". Also the key the host maps to
    /// its own session backend.
    QString id;
    /// Human-readable name for logs and menus: "GDB (MI)", "LLDB", "cdb".
    QString displayName;
    /// Executable file names to look for, in order, without directories:
    /// {"gdb", "gdb.exe"}. The host searches each directory it was given.
    QStringList executableNames;
    /// Arguments placed *before* the debug target's path, e.g.
    /// {"--interpreter=mi2", "--quiet"}. The target is always appended by the
    /// host, so a plugin never has to know which binary is being debugged.
    QStringList launchArguments;
    /// Higher wins when several profiles could serve the same executable.
    int priority = 0;
    /// Transport used when protocolKind() is Dap; ignored otherwise.
    DebugAdapterTransport transport = DebugAdapterTransport::Stdio;
    /// Defaults merged into the DAP launch/attach body when the host did not
    /// supply them. This is where an adapter's `type`, `request` and other
    /// mandatory-but-static fields live (e.g. {"type": "go"} for delve).
    QJsonObject launchRequestDefaults;
};

/// Supplies debugger discovery for the executables it knows.
class DebuggerSupportProvider {
public:
    virtual ~DebuggerSupportProvider() = default;

    /// Every profile this plugin contributes, in its preferred order.
    [[nodiscard]] virtual QList<DebuggerProfile> debuggerProfiles() const = 0;

    /// The profile id whose executableNames match `program` (a full path or
    /// a bare name), or empty when this plugin does not recognise it. Used by
    /// the host to decide how to talk to a debugger the user configured
    /// explicitly.
    [[nodiscard]] virtual QString identify(const QString& program) const = 0;

    /// Resolve `profileId` to an executable. `searchDirectories` are absolute
    /// directories to try first (a kit's bin directory, the IDE's own folder);
    /// an empty entry means "ask PATH". Empty result = not installed.
    [[nodiscard]] virtual QString
    resolveExecutable(const QString& profileId,
                      const QStringList& searchDirectories) const = 0;

    /// Protocol family spoken by `profileId` (defaults to GDB/MI).
    [[nodiscard]] virtual DebugProtocolKind
    protocolKind(const QString& profileId) const
    {
        (void)profileId;
        return DebugProtocolKind::GdbMi;
    }

    /// Capabilities advertised for `profileId`.
    [[nodiscard]] virtual DebugSessionCapabilities
    sessionCapabilities(const QString& profileId) const
    {
        (void)profileId;
        return {};
    }

    /// Optional type visualizers (natvis / pretty-printer hints) for `profileId`.
    [[nodiscard]] virtual QList<DataVisualizerRule>
    dataVisualizers(const QString& profileId) const
    {
        (void)profileId;
        return {};
    }

    /// Optional custom protocol adapter instance (caller owns if non-null).
    [[nodiscard]] virtual DebugProtocolAdapter*
    createProtocolAdapter(const QString& profileId) const
    {
        (void)profileId;
        return nullptr;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::DebuggerSupportProvider,
                    "org.lightcpp.DebuggerSupportProvider/1.0")
