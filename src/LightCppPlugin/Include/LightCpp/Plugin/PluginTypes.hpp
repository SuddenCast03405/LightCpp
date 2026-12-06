// PluginTypes — value types shared between the IDE and its plugins.
//
// They deliberately live in the plugin framework (not in LightCppProject or
// LightCppApp) so a plugin DLL never has to link more than LightCppPlugin and
// Qt Core to talk to the IDE.

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

namespace LightCpp::Plugin {

/// One external command in a project build — the plugin-side twin of the
/// MainWindow's ProjectStep. A build is a short queue of these, run one after
/// another, because an early step failing makes the later ones meaningless.
struct BuildStep {
    QString program;
    QStringList arguments;
    QString workingDirectory;
    QString label;  // echoed into the Build Log before the step runs
};

/// What a project backend reports after opening a project descriptor.
///
/// The full project model stays inside the plugin (it parsed the file, it
/// knows what the fields mean); the IDE only sees this summary plus the build
/// steps the backend produces on request. That keeps the IDE free of any
/// concrete project format.
struct ProjectSummary {
    QString filePath;         // the descriptor itself, absolute
    QString projectDir;       // the project's root directory
    QString name;             // display name, for the window title
    /// What opened it, for the build banner ("Dev-C++", "Visual Studio").
    /// Empty means the backend did not say; the banner then stays generic.
    QString formatName;
    QString targetLabel;      // what it builds, e.g. "Console Application"
    QString outputPath;       // the binary the build will produce
    int unitCount = 0;        // units listed in the file
    int buildUnitCount = 0;   // units that actually take part in the build
    bool producesExecutable = true;  // false for static/dynamic libraries
    /// The program Run Project starts. Empty means "run outputPath" — the
    /// normal case for compiled languages. Interpreted projects (Python)
    /// name their interpreter here instead, with the script in runArguments.
    QString runProgram;
    QStringList runArguments; // arguments passed when running the result
};

/// Everything a backend needs to turn the open project into build steps.
///
/// The IDE resolves tool paths and the selected configuration; the backend
/// decides how they are used. Configuration is passed as the canonical name
/// ("Debug" / "Release") so the framework does not depend on the project
/// library's enum.
struct BuildRequest {
    QString configuration;     // canonical name, e.g. "Debug"
    QString compiler;          // the kit's C++ compiler (GNU family projects)
    QString make;              // the kit's make, for custom-makefile projects
    QStringList extraMakeArgs; // kit build-tool args appended to the make step
};

/// One error/warning a build produced, as a plugin reports it.
///
/// This is the plugin-side twin of LightCpp::Project::CompilerDiagnostic.
/// It lives here so a language plugin can hand diagnostics to the IDE
/// without linking LightCppProject: a plugin that only knows how to read a
/// compiler's output should not have to pull in a project-format library to
/// do it.
///
/// Line and column are 0-based (the IDE's internal convention, matching LSP).
/// An empty `file` means the diagnostic has no source location — driver
/// errors such as "clang++: error: unknown argument" have none, and the IDE
/// shows them in the build log only.
struct PluginDiagnostic {
    QString file;
    int line = 0;
    int column = 0;
    /// LSP severity codes: 1 = Error, 2 = Warning, 3 = Information.
    int severity = 1;
    QString message;
};

/// A command line a formatter plugin wants the host to run.
///
/// The host owns the process; the plugin only describes it. `program` is the
/// executable name or path (resolved against PATH by the host), and
/// `arguments` are passed verbatim.
struct FormatCommand {
    QString program;
    QStringList arguments;
};

/// Per-request formatter configuration, resolved by the host from the
/// settings system (a kit's formatter path, the global style).
///
/// It is passed per call rather than stored on the plugin so one provider
/// instance serves every window and every kit: two projects open at once may
/// point at different toolchain builds, and a member field would make which
/// one wins depend on call order.
struct FormatOptions {
    /// Explicit executable path from the settings; empty means "let the
    /// plugin find its own tool".
    QString toolPath;
    /// Style to use when the project has no config file of its own. Empty
    /// means "use the plugin's default".
    QString fallbackStyle;
};

/// One IDE notification delivered to plugins that subscribed through
/// IdeServices::addEventListener().
///
/// `name` is one of IdeServices::eventNames() — a stable, documented id such
/// as "fileOpened" or "buildFinished". `data` carries that event's payload:
///
///   fileOpened          path
///   fileSaved           path
///   fileClosed          path
///   activeEditorChanged path (empty for an untitled buffer)
///   projectOpened       path, root, name
///   projectClosed       path
///   buildStarted        project (path, may be empty for a single file)
///   buildFinished       success ("true"/"false"), exitCode
///   programStarted      path
///   programStopped      exitCode (may be empty when the exit status is not
///                       known, e.g. a target stopped by the user)
///   debugStarted        program
///   debugPaused         file, line (0-based)
///   debugStopped        (no payload)
///   settingsChanged     (no payload)
///   themeChanged        (no payload)
///
/// Values are strings so the same event crosses the C++ and Lua boundaries
/// without a third conversion layer; a plugin that needs a number parses it.
/// New keys may be added to an event's payload without a version bump —
/// plugins must treat unknown keys as absent.
struct IdeEvent {
    QString name;
    QVariantMap data;
};

/// A plugin's event handler. It runs on the GUI thread while the IDE is
/// dispatching an IDE action; it must return quickly and must not assume the
/// event source is still alive after it returns.
using IdeEventCallback = std::function<void(const IdeEvent&)>;

/// The event ids the IDE currently emits, in documentation order. Kept here
/// (rather than only in the host) so a plugin can enumerate what it can
/// subscribe to without hard-coding a list that may drift.
inline QStringList ideEventNames()
{
    return {
        QStringLiteral("fileOpened"),
        QStringLiteral("fileSaved"),
        QStringLiteral("fileClosed"),
        QStringLiteral("activeEditorChanged"),
        QStringLiteral("projectOpened"),
        QStringLiteral("projectClosed"),
        QStringLiteral("buildStarted"),
        QStringLiteral("buildFinished"),
        QStringLiteral("programStarted"),
        QStringLiteral("programStopped"),
        QStringLiteral("debugStarted"),
        QStringLiteral("debugPaused"),
        QStringLiteral("debugStopped"),
        QStringLiteral("settingsChanged"),
        QStringLiteral("themeChanged"),
    };
}

}  // namespace LightCpp::Plugin
