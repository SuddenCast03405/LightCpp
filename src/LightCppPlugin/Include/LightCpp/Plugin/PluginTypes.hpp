// PluginTypes — value types shared between the IDE and its plugins.
//
// They deliberately live in the plugin framework (not in LightCppProject or
// LightCppApp) so a plugin DLL never has to link more than LightCppPlugin and
// Qt Core to talk to the IDE.

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// One external command in a project build — the plugin-side twin of the
/// MainWindow's ProjectStep. A build is a short queue of these, run one after
/// another, because an early step failing makes the later ones meaningless.
struct BuildStep {
    QString program;
    QStringList arguments;
    QString workingDirectory;
    QString label;  // echoed into the Build Log before the step runs
    /// Optional "NAME=value" entries merged into the build process
    /// environment (a language page's build.env, GOOS/GOARCH, and so on).
    QStringList environment;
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
    QString configuration;        // canonical name, e.g. "Debug"
    QString compiler;             // the kit's C++ compiler (GNU family projects)
    QString make;                 // the kit's make, for custom-makefile projects
    QString cmake;                // resolved CMake executable; empty means "cmake"
    QString ninja;                // resolved Ninja executable; empty means PATH
    QString cmakeGenerator;       // kit's preferred CMake generator (empty = auto)
    QStringList extraCmakeArgs;   // kit build-tool args for cmake configure
    QStringList extraNinjaArgs;   // kit build-tool args for ninja
    QStringList extraMakeArgs;    // kit build-tool args appended to the make step
    QStringList extraMsbuildArgs; // kit build-tool args for msbuild
    /// Selected build target (for example one executable of a multi-target
    /// CMake project). Empty means the backend's default target (all).
    QString target;
    /// How many compiler processes the build tool may run at once; 0 leaves
    /// the decision to the tool (the IDE's "Build in parallel" switch is off
    /// or the user picked "one per CPU core" and the backend passes nothing).
    int parallelJobs = 0;
    /// Cache variables the IDE's Build page adds to the configure step: the
    /// compiler options, the cross toolchain file and the compiler launcher.
    /// A backend with a configure step forwards them; one without ignores
    /// them, because there is nothing to reconfigure.
    QStringList configureArgs;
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

/// 1-based inclusive line range for partial / selection formatting (API-06).
struct FormatRange {
    int startLine = 1;
    int endLine = 1;

    [[nodiscard]] bool isValid() const
    {
        return startLine >= 1 && endLine >= startLine;
    }
};

/// Discovered formatter configuration metadata (API-06).
struct FormatConfigInfo {
    bool found = false;
    QString configPath;
    QString styleName;
};

/// Diagnostic produced while checking or applying formatting (API-06).
struct FormatDiagnostic {
    QString filePath;
    int line = 0;
    int column = 0;
    QString severity;  // "error" / "warning" / "note"
    QString message;
};

}  // namespace LightCpp::Plugin
