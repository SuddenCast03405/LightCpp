// DebuggerDialect — the extension point through which a debugger plugin
// describes the commands its debugger understands.
//
// DebuggerSupportProvider (Debugger.hpp) answers "which debuggers exist and
// how do I start one". That is enough to run a session, but not to *inspect*
// one: locals, watch expressions, the call stack, registers, memory and
// disassembly are each a different console command in GDB, LLDB and cdb, and
// each prints its answer in a different shape.
//
// This interface is the same split the LSP client uses: the host owns the
// session (QProcess, output decoding, when to ask), the plugin owns the
// dialect (what to type, how to read the reply). A plugin that does not
// implement this interface still debugs — it simply has no inspector, and the
// Debug panel says so instead of offering buttons that print "unknown
// command" into the console.
//
// Everything here is a pure function of its arguments. Commands that need a
// frame name or an address take them as parameters rather than reading a
// debugger's "current frame", because the host is the one that knows which
// frame the user clicked on.

#pragma once

#include <QList>
#include <QObject>  // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// One line of an inspection reply, already split into the fields the Debug
/// panel displays. Keeping the parse inside the plugin is what lets GDB's
/// `=locals=[{name="x",value="1"}]`, LLDB's `x = 1` and cdb's
/// `x = 0n1` all arrive here in the same shape.
struct DebugValue {
    QString name;    ///< variable / expression, e.g. "this->size"
    QString value;   ///< printed value, e.g. "42" or "{...}"
    QString type;    ///< declared type when the debugger prints one
};

/// One stack frame, innermost first.
struct DebugFrame {
    int level = 0;        ///< 0 = innermost
    QString function;     ///< e.g. "main" or "std::vector<int>::push_back"
    QString file;         ///< source path as the debugger spelled it
    int line = 0;         ///< 0-based, like every editor coordinate here
    /// Frame address as a string, e.g. "0x00005555555551a9". Empty when the
    /// backend does not print one; used to select the frame that was clicked.
    QString address;
};

/// One thread.
struct DebugThread {
    int id = 0;
    QString state;   ///< "stopped" / "running" / backend's own wording
    QString name;    ///< function or OS thread name, when known
};

/// What the host asks about. The plugin decides how to phrase it.
enum class DebugInspection {
    Locals,       ///< the current frame's arguments and locals
    Evaluate,     ///< the reply to evaluateCommands(): one value per line
    Registers,    ///< general-purpose registers
    CallStack,    ///< the whole backtrace
    Threads,      ///< every thread
};

/// The plugin side of a debug session's inspection commands.
///
/// Default implementations return false / empty, so a plugin may implement
/// only the parts its debugger does well. Returning an empty command list
/// means "I cannot do this here" and the host degrades to a message; it is
/// never an error to skip a feature.
class DebuggerDialect {
public:
    virtual ~DebuggerDialect() = default;

    /// Commands that ask for `what`, one console line per list entry.
    /// `threadId` and `frameLevel` are the host's current selection; 0 / -1
    /// mean "whatever the debugger considers current".
    [[nodiscard]] virtual QStringList
    inspectionCommands(DebugInspection what, int threadId, int frameLevel) const
    {
        Q_UNUSED(what);
        Q_UNUSED(threadId);
        Q_UNUSED(frameLevel);
        return {};
    }

    /// Commands that evaluate `expression` in the context of `frameLevel`
    /// (used by the Watch list and the Evaluate box).
    [[nodiscard]] virtual QStringList
    evaluateCommands(const QString& expression, int frameLevel) const
    {
        Q_UNUSED(expression);
        Q_UNUSED(frameLevel);
        return {};
    }

    /// A second round for values a debugger refuses to expand inline.
    ///
    /// gdb's `-stack-list-variables --simple-values` prints scalars but leaves
    /// aggregates as `{...}`; printing a std::string or std::vector is one
    /// -data-evaluate-expression away. The host sends a reply, calls this
    /// with the parsed values, then sends the returned commands and parses
    /// the answers with parseValues(Evaluate, ...) in the same order. Dialects
    /// whose values are already complete return {} — that is the default.
    [[nodiscard]] virtual QStringList
    fullValuesCommands(const QList<DebugValue>& inlineValues) const
    {
        Q_UNUSED(inlineValues);
        return {};
    }

    /// Commands that dump `length` bytes of memory at `address`.
    [[nodiscard]] virtual QStringList
    memoryCommands(const QString& address, int length) const
    {
        Q_UNUSED(address);
        Q_UNUSED(length);
        return {};
    }

    /// Commands that disassemble the current frame's function (or `address`
    /// when one is given).
    [[nodiscard]] virtual QStringList
    disassemblyCommands(const QString& address) const
    {
        Q_UNUSED(address);
        return {};
    }

    /// Commands that select a thread — run before a per-thread inspection.
    [[nodiscard]] virtual QString threadSelectionCommands(int threadId) const
    {
        Q_UNUSED(threadId);
        return {};
    }

    /// Commands that select the frame the host's inspection is about.
    [[nodiscard]] virtual QString frameSelectionCommands(int frameLevel) const
    {
        Q_UNUSED(frameLevel);
        return {};
    }

    /// The command that pauses a *running* target (the Pause button).
    ///
    /// This is the one request that may be sent while the debugger is busy
    /// executing, so it must not be a plain MI command for gdb: MI commands
    /// queue behind the running program, while `-exec-interrupt` is handled
    /// out of band. Each backend spells it differently and the difference
    /// matters — that is why it lives here rather than next to cont().
    /// Empty means "this debugger cannot be interrupted from here".
    [[nodiscard]] virtual QString interruptCommand() const { return {}; }

    /// How this debugger attaches to something already running, or to a
    /// post-mortem image. Empty `startCommands` means "cannot attach".
    ///
    /// A plugin's answer, because the three disagree on almost everything:
    /// gdb needs a fixed order of `file` / `core-file`, lldb uses
    /// `process attach`, cdb takes `.attach` / `.opendump` and then `g`.
    /// Parsing the `pid`/`host`/`port` text into the plugin's own syntax is
    /// exactly the kind of knowledge this interface exists for.
    struct AttachRequest {
        enum class Kind {
            Process,  ///< attach to a running process
            Core,     ///< post-mortem: load a core file
            Remote,   ///< connect to a gdbserver / debug stub
        };
        Kind kind = Kind::Process;
        /// Process id for Process; the core file path for Core; the target
        /// (e.g. "host:1234", "/dev/ttyUSB0") for Remote.
        QString target;
        /// The executable to debug. Needed by Core and Remote (gdb has to
        /// read symbols from somewhere); may be empty for Process.
        QString executable;
    };

    struct AttachPlan {
        /// Console lines to send, in order. Empty = cannot attach this way.
        QStringList startCommands;
        /// Why not, when startCommands is empty. Shown to the user verbatim.
        QString reason;
    };

    [[nodiscard]] virtual AttachPlan
    attachCommands(const AttachRequest& request) const
    {
        Q_UNUSED(request);
        return {};
    }

    /// Parse the concatenated console lines produced by the commands above
    /// into values. `what` says which reply shape to expect.
    [[nodiscard]] virtual QList<DebugValue>
    parseValues(DebugInspection what, const QStringList& outputLines) const
    {
        Q_UNUSED(what);
        Q_UNUSED(outputLines);
        return {};
    }

    /// Parse the backtrace printed by inspectionCommands(CallStack, ...).
    [[nodiscard]] virtual QList<DebugFrame>
    parseFrames(const QStringList& outputLines) const
    {
        Q_UNUSED(outputLines);
        return {};
    }

    /// Parse the thread list printed by inspectionCommands(Threads, ...).
    [[nodiscard]] virtual QList<DebugThread>
    parseThreads(const QStringList& outputLines) const
    {
        Q_UNUSED(outputLines);
        return {};
    }

    /// Raw text for the Memory / Disassembly views: already printable, but not
    /// split into columns by the host (each debugger lays these out its own
    /// way, and re-flowing them would only lose information).
    [[nodiscard]] virtual QString
    formatMemoryDump(const QStringList& outputLines) const
    {
        Q_UNUSED(outputLines);
        return {};
    }

    [[nodiscard]] virtual QString
    formatDisassembly(const QStringList& outputLines) const
    {
        Q_UNUSED(outputLines);
        return {};
    }
};

/// Implemented by a debugger plugin that also knows its inspection dialect.
/// A plugin may implement this *and* DebuggerSupportProvider; the host looks
/// for both on the same instance.
class DebuggerInspectorProvider {
public:
    virtual ~DebuggerInspectorProvider() = default;

    /// The dialect for the debugger with `profileId` (the id the same plugin
    /// returned from DebuggerSupportProvider::debuggerProfiles()). nullptr
    /// when this plugin has no dialect for that id.
    [[nodiscard]] virtual const DebuggerDialect*
    debuggerDialect(const QString& profileId) const = 0;

    /// True when this plugin can at least list locals and frames. The Debug
    /// panel uses it to decide between showing the panes and showing one
    /// explanatory line.
    [[nodiscard]] virtual bool supportsInspection(const QString& profileId) const
    {
        return debuggerDialect(profileId) != nullptr;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::DebuggerInspectorProvider,
                    "org.lightcpp.DebuggerInspectorProvider/1.0")
