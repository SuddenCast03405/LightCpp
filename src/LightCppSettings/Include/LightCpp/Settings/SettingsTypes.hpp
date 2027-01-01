#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

/// LightCpp::Settings — the IDE's configuration model.
///
/// Configuration lives in JSON documents in a writable portable
/// <exe dir>/config directory, or falls back to the per-user application
/// config directory when the installation is read-only. Workspace config
/// directories can overlay either base. Documents are keyed by an explicit
/// "type" field instead of a dotted key namespace:
///
///   "toolchains"   — registries of discovered compilers/debuggers/tools
///   "defaults"     — which kit / configuration / tools to use by default
///   "kit"          — one build environment (compilers, flags, styles, ...)
///   "preferences"  — fonts, encodings, shortcuts, performance limits
///
/// A working directory may carry its own config/*.json on top of the
/// executable's; documents with the same type+id are merged field by field,
/// with the later layer winning (arrays replace wholesale).
namespace LightCpp::Settings {

// ---------------------------------------------------------------------------
// toolchain
// ---------------------------------------------------------------------------

/// One named toolchain: the tool paths a kit can inherit wholesale. Kits
/// either name their own tools or set inheritToolchain and reference one of
/// these by id.
struct Toolchain {
    QString id;
    QString name;

    /// Every compiler/debugger executable recognized in this toolchain,
    /// keyed by program name: "gcc", "g++", "clang", "clang++", "cl",
    /// "gdb", "lldb", "cdb". A key that is missing (or empty) means the
    /// tool is not part of this toolchain — a kit picks what its
    /// compilerFamily needs instead of the toolchain nominating "the" one
    /// compiler. A directory hosting both gcc and clang therefore carries
    /// all four keys.
    QHash<QString, QString> compilers;
    QString clangd;
    QString clangFormat;
    /// "cmake" | "ninja" | "gnuMake" | "msbuild" -> one path ("" = unset).
    QHash<QString, QString> buildTools;

    /// A toolchain is usable when it is identified and carries at least one
    /// compiler or debugger.
    [[nodiscard]] bool isValid() const noexcept
    {
        if (id.isEmpty()) {
            return false;
        }
        for (auto it = compilers.constBegin(); it != compilers.constEnd();
             ++it) {
            if (!it.value().isEmpty()) {
                return true;
            }
        }
        return false;
    }
};

// ---------------------------------------------------------------------------
// defaults
// ---------------------------------------------------------------------------

struct GlobalDefaults {
    QString defaultKitId;
    QString defaultBuildConfiguration;  // e.g. "Debug" / "Release"
    QString gitPath;
    QString clangdPath;
    QString clangFormatPath;
};

// ---------------------------------------------------------------------------
// kit
// ---------------------------------------------------------------------------

/// One entry of a kit's buildConfigurations[]: named flag sets shown in the
/// toolbar's configuration drop-down.
struct KitBuildConfiguration {
    QString name;
    bool inheritFromKit = true;  ///< false: the kit's own flags are replaced
    QStringList compileFlags;
    QStringList linkFlags;
    QString cppStandard;         ///< empty = use the kit's standard
    /// Extra build-tool arguments, used only when the project does not
    /// define its own ("cmake" | "ninja" | "gnuMake" | "msbuild").
    QHash<QString, QStringList> buildToolArgs;
};

struct Kit {
    QString id;
    QString name;
    bool enabled = true;
    bool isDefault = false;

    /// When true, the empty tool fields below are filled from the toolchain
    /// named by toolchainId (see SettingsStore::kits()). A kit that inherits
    /// still keeps its own fields as per-field overrides: anything the kit
    /// names explicitly wins over the toolchain.
    bool inheritToolchain = false;
    QString toolchainId;

    /// Which compiler driver family this kit builds with:
    ///   "gcc"  -> inherits gcc / g++ from the toolchain
    ///   "llvm" -> inherits clang / clang++
    ///   "msvc" -> inherits cl (both C and C++)
    ///   ""     -> else: nothing is inherited; the kit names its own
    ///             compilers outright (or is incomplete until it does).
    /// The compilers below keep working as per-field overrides on top of
    /// whatever the family resolves to.
    QString compilerFamily;

    // Necessary (unless inherited from a toolchain)
    QString cCompiler;
    QString cppCompiler;

    // Optional
    QString debugger;
    QString clangd;
    QString clangFormat;
    /// "cmake" | "ninja" | "gnuMake" | "msbuild" -> one path ("" = unset).
    QHash<QString, QString> buildTools;
    /// Preferred CMake generator (e.g. "Ninja", "Unix Makefiles",
    /// "MinGW Makefiles", "NMake Makefiles"). Empty = auto-detect.
    QString cmakeGenerator;
    QString cppStandard;         ///< e.g. "gnu++20"; empty = compiler default
    QStringList compileFlags;    ///< kit-global compile flags
    QStringList linkFlags;       ///< kit-global link flags
    QString gitPath;             ///< kit-specific git, empty = default
    QStringList gitArgs;
    QString clangFormatStyle;    ///< "file" or a preset (LLVM, Microsoft, ...)
    QString clangdFallbackStyle;
    QList<KitBuildConfiguration> buildConfigurations;

    /// A kit is usable when it is identified and names at least one compiler
    /// (C-only or C++-only installations are valid kits).
    [[nodiscard]] bool isValid() const noexcept
    {
        return !id.isEmpty()
               && (!cCompiler.isEmpty() || !cppCompiler.isEmpty());
    }
};

// ---------------------------------------------------------------------------
// preferences
// ---------------------------------------------------------------------------

struct FontSpec {
    QString family;
    double size = 0;  ///< points; 0 = unset (keep the built-in default)
    [[nodiscard]] bool isValid() const noexcept
    {
        return !family.isEmpty() && size > 0;
    }
};

/// File-size limits (in MB) above which expensive per-file features switch
/// themselves off. 0 = no limit.
struct LargeFileLimits {
    int syntaxHighlightDisabledAboveMB = 0;
    int indexDisabledAboveMB = 0;
    int parseDisabledAboveMB = 0;
};

struct ClangdService {
    bool enabledByDefault = true;
    bool completion = true;
    bool diagnostics = true;
    /// Gates the index-dependent navigation (go-to-definition). clangd's own
    /// background index stays off regardless — it writes caches into the
    /// user's source tree, which this IDE does not do.
    bool indexing = true;
    /// clang-tidy live diagnostics. Off by default: clang-tidy doubles the
    /// parse cost on every keystroke, which is the wrong trade for a large
    /// project until someone asks for it. Turning it on adds --clang-tidy to
    /// the launch line, so the switch needs a server restart to take effect.
    bool tidy = false;
    QString fallbackStyle;  ///< "" or "file" = clangd's own default
};

/// Which engine answers code-completion requests, and how stubbornly the IDE
/// retries when it cannot.
struct CompletionService {
    /// "clangd" (default) | "libclang" | "ccls".
    QString backend = QStringLiteral("clangd");
    /// How many times a failed completion request (empty answer, server that
    /// would not start or died) is retried before giving up. 0 = no retry.
    int retryCount = 2;
};

struct ClangFormatService {
    bool enabled = true;
    bool formatOnSave = false;
    /// "file" = keep the built-in fallback; otherwise a preset name used
    /// when the file has no .clang-format of its own.
    QString style;
};

/// One user-editable "run program in ..." terminal from the run.output
/// list. The launcher `command` is split command-line style and the program
/// path is appended as one final (quoted as needed) argument, e.g.
/// `cmd.exe /k` + `D:\demo.exe` -> `cmd.exe /k D:\demo.exe`.
struct RunTerminal {
    /// Stable key referenced by Preferences::programOutput. Built-in ids are
    /// host-specific ("cmd"/"powershell" on Windows, "sh"/"bash" on POSIX);
    /// user-added entries get a generated id.
    QString id;
    QString name;         ///< display name, e.g. "Windows Command Prompt"
    QString command;      ///< launcher; the program path is appended
    bool embedded = true; ///< true: captured in the Program Output channel
};

/// One debugger backend's user settings, edited on the settings dialog's
/// Debugger page.
///
/// The three console debuggers accept different command-line options and
/// different symbol commands, so every field belongs to exactly one backend
/// instead of being shared and guessed at run time.
struct DebuggerBackendSettings {
    /// Extra command-line arguments, inserted before the target path so they
    /// are read as debugger options rather than as the inferior's arguments.
    QStringList extraArguments;
    /// Directories searched for separate debug info / symbols.
    QStringList symbolSearchPaths;
    /// Environment for the debugger process, one "NAME=VALUE" per entry.
    QStringList environment;
    /// Ask the backend to pretty-print containers and smart pointers.
    /// cdb has no equivalent (its visualisers are natvis); stored but unused.
    bool prettyPrinting = true;
};

/// The per-backend blocks behind the Debugger settings page.
struct DebuggerService {
    DebuggerBackendSettings gdb;
    DebuggerBackendSettings lldb;
    DebuggerBackendSettings cdb;

    /// The block for "gdb" / "lldb" / "cdb" (case-insensitive; a trailing
    /// ".exe" is ignored), or nullptr for anything else — callers that do not
    /// know the backend must not silently edit another one's settings.
    [[nodiscard]] DebuggerBackendSettings* forBackend(const QString& backendId)
    {
        switch (backendIndex(backendId)) {
        case 1:  return &gdb;
        case 2:  return &lldb;
        case 3:  return &cdb;
        default: return nullptr;
        }
    }
    [[nodiscard]] const DebuggerBackendSettings* forBackend(
        const QString& backendId) const
    {
        switch (backendIndex(backendId)) {
        case 1:  return &gdb;
        case 2:  return &lldb;
        case 3:  return &cdb;
        default: return nullptr;
        }
    }

    /// The canonical id used by this struct and by the settings page.
    [[nodiscard]] static QString backendKey(const QString& backendId)
    {
        QString id = backendId.trimmed().toLower();
        if (id.endsWith(QLatin1String(".exe"))) {
            id.chop(4);
        }
        return id;
    }

private:
    /// 1 = gdb, 2 = lldb, 3 = cdb, 0 = anything else.
    [[nodiscard]] static int backendIndex(const QString& backendId)
    {
        const QString id = backendKey(backendId);
        if (id == QLatin1String("gdb")) {
            return 1;
        }
        if (id == QLatin1String("lldb")) {
            return 2;
        }
        if (id == QLatin1String("cdb")) {
            return 3;
        }
        return 0;
    }
};

/// A cross build's toolchain, as the Build page edits it.
///
/// CMake expresses cross-compilation in a toolchain file and nowhere else:
/// the cache variables alone are read after the compiler has already been
/// detected, so a missing CMAKE_SYSTEM_NAME silently produces host binaries
/// that look like a successful cross build. The IDE therefore stores the
/// fields, generates the file, and remembers where it was written.
///
/// This mirrors LightCpp::Workbench::Build::CrossToolchain but lives here so
/// the settings library stays independent of the workbench library; the
/// conversion is the app's job.
struct CrossBuildSettings {
    bool enabled = false;
    QString name;           ///< display name, e.g. "aarch64-linux-gnu"
    QString systemName;     ///< CMAKE_SYSTEM_NAME, e.g. "Linux"
    QString systemVersion;  ///< CMAKE_SYSTEM_VERSION, optional
    QString processor;      ///< CMAKE_SYSTEM_PROCESSOR, e.g. "aarch64"
    QString cCompiler;      ///< absolute path or a name on PATH
    QString cxxCompiler;
    QString sysroot;
    /// Where the generated toolchain file was written. The configure step
    /// passes this as -DCMAKE_TOOLCHAIN_FILE; empty means "not generated
    /// yet", which is a host build whatever `enabled` says.
    QString toolchainFile;
};

/// The Build page's settings: what the IDE adds to the configure and build
/// commands on top of the kit's own toolchain.
///
/// Everything here is a setting a GUI has to *construct* rather than pass
/// through — the compiler options a CMake project would otherwise only get
/// from a hand-edited CMakeLists.txt, the cross toolchain file, the compiler
/// launcher (ccache/sccache), the build's parallelism, and where the build
/// log is written. The spellings live in LightCpp::Workbench::Build (the
/// CompileOptions and CrossToolchain helpers) so they are testable without a
/// widget; this struct only carries the user's choices.
struct BuildService {
    /// Compiler options applied at configure time as CMake cache variables.
    /// Empty lists change nothing.
    QStringList defines;       ///< `NAME` or `NAME=VALUE`, without -D
    QStringList includePaths;  ///< directories, without -I
    QStringList libraries;     ///< `fmt` or /path/to/libfmt.a, without -l
    QStringList libraryPaths;  ///< directories, without -L
    QStringList compileFlags;  ///< everything else, verbatim

    /// build.exec.parallel — pass an explicit job count to the build tool.
    /// `parallelJobs == 0` means "one job per hardware thread", which is what
    /// the build tools would pick anyway; turning this off passes nothing at
    /// all and leaves the tool's own default in charge.
    bool parallelBuild = true;
    int parallelJobs = 0;

    /// build.advanced.cache — route the compiler through ccache/sccache.
    /// `launcherPath` is the executable the Build page detected or the user
    /// chose; empty means "look for ccache, then sccache, at build time".
    bool launcherEnabled = false;
    QString launcherPath;

    /// build.toolchain.cross — the cross toolchain file to configure with.
    CrossBuildSettings cross;

    /// build.diagnostics.log — write every project build's output to
    /// `<directory>/<project>-<operation>-<timestamp>.log`. An empty
    /// directory means the project folder (the App layer does not know where a
    /// plugin put its build tree).
    bool saveBuildLog = false;
    QString buildLogDirectory;
};

/// Two host-native shells every configuration starts with (deletable
/// copies in the user's list; the function returns fresh values each call).
inline QList<RunTerminal> defaultRunTerminals()
{
#ifdef Q_OS_WIN
    return {
        {QStringLiteral("cmd"),
         QStringLiteral("Windows Command Prompt"),
         QStringLiteral("cmd.exe /k"),
         true},
        {QStringLiteral("powershell"),
         QStringLiteral("Windows PowerShell"),
         QStringLiteral("powershell.exe -NoExit -Command"),
         true},
    };
#else
    return {
        {QStringLiteral("sh"),
         QStringLiteral("POSIX Shell"),
         QStringLiteral("sh -i"),
         true},
        {QStringLiteral("bash"),
         QStringLiteral("Bash"),
         QStringLiteral("bash -i"),
         true},
    };
#endif
}

/// One `sourceMappings[]` entry of the debugger's symbol layer: the path the
/// debug info spells (a build server's `/build/src`) to the path on this
/// machine (`C:/proj/src`).
struct SourceMapping {
    QString from;
    QString to;
};

/// One `natvisFiles[]` entry. The origin is kept next to the path because it
/// *is* the precedence order: a user's visualiser wins over the project's,
/// which wins over the toolchain's.
struct NatvisFile {
    QString path;
    /// "toolchain" | "public" | "private" | "project" | "user".
    QString origin = QStringLiteral("user");
};

/// debug.symbols — how a debug session is told to print variables readably
/// (lightcpp.1.md §五): enumerators by name, the real type of polymorphic
/// objects, where sources and symbols really live, and which visualisers to
/// load. Pretty-printing and the symbol search paths are per backend and live
/// in DebuggerService (the Debugger's own page).
///
/// These are the *user's* switches, kept away from the per-backend command
/// spelling: the debugger's console syntax lives in LightCppWorkbench's
/// symbol layer (`DebugSymbols.hpp`), and this document only says what to
/// ask for.
struct DebugSymbols {
    /// Print `Color::Red` rather than `1`.
    bool showEnumerators = true;
    /// Resolve the real type of a polymorphic object instead of its static
    /// type.
    bool dynamicType = true;
    QList<SourceMapping> sourceMappings;
    /// Extra binaries whose symbols are loaded into the session.
    QStringList symbolFiles;
    QList<NatvisFile> natvisFiles;
};

struct Preferences {
    FontSpec toolbarFont;
    FontSpec editorFont;
    FontSpec outputFont;

    QString defaultEncoding;         ///< e.g. "UTF-8"; canonical Text name
    QStringList detectionPriority;   ///< modelled; detection order is fixed
    QString lineEndingDefault;       ///< "auto" | "LF" | "CRLF"

    /// files.defaultFileType — the plugin-provided file type a new Untitled
    /// buffer starts as. "plaintext" is the only built-in type; every other
    /// value must be offered by a loaded language plugin, otherwise the
    /// buffer falls back to plain text.
    QString defaultFileType = QStringLiteral("plaintext");

    /// general.language — "system" (follow the OS), "en", "zh_CN". Applied
    /// through QTranslator at start-up; changing it needs a restart for the
    /// already-built widgets to retranslate.
    QString language = QStringLiteral("system");

    /// What the editor does with a line too long to fit the viewport.
    /// "scroll" (default) keeps one line per row and scrolls it sideways;
    /// "wrap" breaks it at the viewport edge. Unknown values fall back to
    /// "scroll".
    QString longLineMode = QStringLiteral("scroll");

    /// files.showWhitespaces — draw spaces and tabs as visible glyphs.
    bool showWhitespaces = false;
    /// files.showIndentGuides — vertical lines at the indent stops of every
    /// indented line.
    bool showIndentGuides = false;

    /// general.autoSave — periodically write every modified, already-named
    /// buffer back to disk. Untitled buffers are never auto-saved (there is
    /// no path to write to and prompting would defeat the purpose).
    bool autoSave = false;
    /// general.autoSaveSeconds — the auto-save period in seconds.
    int autoSaveSeconds = 30;

    /// When true (default), the start-up page checks every toolchain and
    /// enabled kit when it opens (compiler files exist, kit toolchain
    /// references resolve) and shows the progress inline.
    bool checkToolchainsAtStartup = true;

    /// When true, start-up checks the default kit's compilers and offers to
    /// open the settings when one cannot be found.
    bool checkCompilersAtStartup = true;

    QString shortcutClangd;      ///< Syntax Check toggle; empty = none
    QString shortcutClangFormat; ///< Format Document; empty = built-ins

    LargeFileLimits largeFile;

    /// build.singleFileOutputDirectory — where a single-file compile (F7 /
    /// F5) writes its executable. Empty (the default) keeps the old
    /// behaviour: next to the source file. A relative path is resolved
    /// against the directory of the source file.
    QString singleFileOutputDirectory;

    /// The Build page's settings (compiler options, parallelism, compiler
    /// launcher, cross toolchain, build log).
    BuildService build;

    ClangdService clangd;
    ClangFormatService clangFormat;
    /// Code-completion engine selection + failure retry policy.
    CompletionService completion;

    /// Per-backend debugger launch/symbol settings (Debugger page).
    DebuggerService debugger;

    /// Global formatting style: "file" = keep the built-in fallback,
    /// otherwise the --fallback-style passed to clang-format.
    QString globalStyle;
    /// Reserved: content for a generated .clang-format (not consumed yet).
    QString defaultStyleContent;

    /// run.output — how the built program is launched. "program" (default)
    /// captures its output in the IDE's Program Output channel (with the
    /// stdin input row); "consolePauser" runs it via ConsolePauser.exe in
    /// its own console window; any other value names a terminal from
    /// `terminals` by id. Unknown values fall back to "program".
    QString programOutput = QStringLiteral("program");
    /// The editable run.output list. Program Output and Console Pauser are
    /// fixed options outside it; every entry here can be edited, added or
    /// removed. Seeded with the host's two native shells on first run.
    QList<RunTerminal> terminals = defaultRunTerminals();

    /// debug.symbols — the debugger's symbol layer: readable values, real
    /// source paths, extra symbols and visualisers. Applied when a session
    /// starts (a running session keeps the options it started with).
    DebugSymbols debugSymbols;

    /// Plugins the user disabled, as paths relative to the plugins
    /// directory ("hello.dll", "lua/timer.lua"). Skipped at load time; a
    /// Lua plugin disabled while running is hot-unloaded immediately, a
    /// C++ one needs a restart.
    QStringList disabledPlugins;
    /// Plugins whose files the user asked to uninstall while they were
    /// still loaded (the locked dll): deleted on the next start, before
    /// loading. Lua scripts are deleted right away and never listed here.
    QStringList pendingPluginDeletes;
    /// External-access grants the user approved at install time, as
    /// "<relative path>#<manifest version>" entries. A plugin that asks for
    /// filesystem/program access is only loaded after the user saw the list;
    /// a version change asks again because the code that gets the access is
    /// no longer the code that was approved.
    QStringList approvedPluginPermissions;

    /// Files and project descriptors opened recently, most recent first
    /// (absolute paths). Feeds the start-up page; capped at a short list.
    QStringList recentFiles;
    /// When true (default), the start-up page shows once at launch.
    bool showStartupPage = true;
    /// general.restoreSession — when true, the tabs open at exit are
    /// recorded (config/session.json) and reopened at the next launch,
    /// replacing the start page when there is anything to restore.
    bool restoreSession = true;
};

// ---------------------------------------------------------------------------
// Effective (resolved) values
// ---------------------------------------------------------------------------

/// The flags one named build configuration contributes on top of a kit —
/// what the compiler command line is actually built from.
struct EffectiveBuildConfig {
    QString name;
    QStringList compileFlags;
    QStringList linkFlags;
    QString cppStandard;
    QHash<QString, QStringList> buildToolArgs;
};

}  // namespace LightCpp::Settings
