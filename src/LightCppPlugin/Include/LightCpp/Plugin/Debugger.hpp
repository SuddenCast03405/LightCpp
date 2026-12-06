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

#include <QList>
#include <QObject>  // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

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
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::DebuggerSupportProvider,
                    "org.lightcpp.DebuggerSupportProvider/1.0")
