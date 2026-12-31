// PluginManager — loads C++ plugins once at start-up with QPluginLoader and
// keeps them for the whole process lifetime. There is deliberately no hot
// reload: plugins are unloaded only at shutdown, which keeps ownership rules
// trivial (every plugin pointer stays valid between load and shutdown).

#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/DebuggerDialect.hpp"
#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"
#include "LightCpp/Plugin/TestFramework.hpp"
#include "LightCpp/Plugin/IdeUiExtension.hpp"
#include "LightCpp/Plugin/SurfaceBackgroundProvider.hpp"
#include "LightCpp/Plugin/ThemeProvider.hpp"
#include "LightCpp/Plugin/TitleBarContent.hpp"
#include "LightCpp/Plugin/ToolchainProvider.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"

class QPluginLoader;

namespace LightCpp::Plugin {

class IdeServices;
class Plugin;
class ProjectBackend;

class PluginManager : public QObject {
    Q_OBJECT
public:
    explicit PluginManager(QObject* parent = nullptr);
    ~PluginManager() override;

    /// One plugin that came up successfully.
    struct Loaded {
        /// Where the plugin's code came from — the driver behind the
        /// kind tag in the plugin management panel.
        enum class Kind { Cpp, Lua };

        QString path;      // the dll / registration source
        /// Stable id the plugin declared in its metadata (fallback: the file
        /// name). Dependencies are expressed in these ids.
        QString id;
        QString name;
        QString version;
        QString publisher; // empty when the plugin declares none
        /// Permissions the manifest asked for. Empty means the plugin only
        /// uses the IDE's document model.
        QStringList permissions;
        /// Capabilities the IDE's own UI is gated on ("cpp-base", ...).
        QStringList capabilities;
        /// Hard dependencies from the plugin's own manifest.
        QStringList dependencies;
        Kind kind = Kind::Cpp;
        bool hasBackend = false;  // also implements ProjectBackend
    };

    /// Scan `directory` for *.dll files and load each one, skipping the
    /// file names listed in `disabledRelativePaths` (paths relative to the
    /// plugins directory — for shared plugins that is the bare file name).
    /// A dll that does not carry the LightCpp plugin metadata is skipped
    /// with an error string, never fatal. `services` is handed to every
    /// plugin's initialize(); it must outlive the manager.
    ///
    /// Plugins are loaded dependency-first: a plugin whose manifest names a
    /// hard dependency that is disabled, missing or failed to load is not
    /// loaded, and the reason lands in lastErrors(). A dependency id listed
    /// in `coreProvidedIds` is satisfied by the IDE itself (build-core, ...).
    QStringList loadSharedPlugins(
        const QString& directory, IdeServices* services,
        const QStringList& disabledRelativePaths = {},
        const QStringList& coreProvidedIds = {});

    /// Register an already-constructed plugin that was not loaded from a
    /// shared library (the Lua host's script adapters). The manager takes
    /// ownership and destroys it at shutdownPlugins().
    void registerPlugin(std::unique_ptr<Plugin> plugin, IdeServices* services,
                        const QString& source);

    /// Call shutdown() on every loaded plugin, in reverse load order. Safe
    /// to call twice.
    void shutdownPlugins();

    /// Hot-unload one registered (non-shared, i.e. Lua) plugin by its
    /// source path: shutdown(), destroy, drop from the registry. Returns
    /// false when no registered plugin matches — shared-library plugins
    /// cannot be hot-unloaded, their disablement needs a restart.
    bool unloadRegistered(const QString& source);

    // --- project backends ---------------------------------------------------
    /// The backend that claims `filePath`, or nullptr. The highest
    /// descriptorPriority() among the claiming backends wins; ties keep load
    /// order, so this agrees with projectDescriptorIn().
    [[nodiscard]] ProjectBackend* backendFor(const QString& filePath) const;
    [[nodiscard]] const QList<ProjectBackend*>& backends() const
    {
        return backends_;
    }
    /// All backends' file-dialog filters, in load order.
    [[nodiscard]] QStringList projectFilters() const;

    /// The project descriptor sitting directly in `dir`, if any.
    ///
    /// The IDE must not know what a project file is called — that is the
    /// whole point of the backend split. It asks here instead, and this
    /// method is what used to be a hard-coded suffix table inside
    /// LightCppProject (`vcxproj`, `vcproj`, `dsw`, `dsp`, `dev`), which
    /// meant a folder holding a format no plugin could open still counted as
    /// a project. CMake stays special-cased by the caller because CMake is
    /// the one format the IDE core implements itself.
    ///
    /// Only one level is examined: the user who opens a *folder* has named
    /// the root they want, and quietly climbing out of it would open
    /// something they did not ask for. When several descriptors are present
    /// the backend with the highest descriptorPriority() wins; ties go to
    /// the alphabetically first file name so the answer never depends on
    /// directory order.
    [[nodiscard]] QString projectDescriptorIn(const QString& dir) const;

    // --- language support ---------------------------------------------------
    //
    // Each list holds every provider of that kind, in load order. When two
    // plugins claim the same pattern the first loaded wins, which matches how
    // project backends resolve: an explicit user-installed plugin should not
    // be shadowed by a later one, and "first loaded" is the only order the
    // manager can promise without a dependency graph between plugins.

    [[nodiscard]] const QList<SyntaxHighlighterProvider*>&
    highlighterProviders() const
    {
        return highlighters_;
    }
    /// The first provider whose filePatterns() claim `filePath`, or nullptr.
    [[nodiscard]] SyntaxHighlighterProvider*
    highlighterFor(const QString& filePath) const;

    [[nodiscard]] const QList<DocumentFormatter*>& formatters() const
    {
        return formatters_;
    }
    [[nodiscard]] DocumentFormatter* formatterFor(const QString& filePath) const;

    [[nodiscard]] const QList<DiagnosticsParser*>& diagnosticsParsers() const
    {
        return diagnosticsParsers_;
    }
    /// The first parser for a language; the build log has no file name to
    /// match, so the caller passes the toolchain's language id ("cpp").
    [[nodiscard]] DiagnosticsParser*
    diagnosticsParserFor(const QString& languageId) const;

    [[nodiscard]] const QList<LanguageServerProvider*>& languageServers() const
    {
        return languageServers_;
    }

    /// The server to launch for `filePath`.
    ///
    /// `preferredId` is the user's engine choice ("clangd" / "ccls"), which
    /// is how two servers for one language coexist: both plugins load, both
    /// claim C/C++ files, and the preference picks between them. A named
    /// engine is returned even when isAvailable() is false — the host then
    /// says the binary is missing instead of quietly running the other one.
    ///
    /// Without a preference, availability outranks priority: the engines
    /// ship the same rank on purpose, so load order would otherwise route
    /// every C++ file to whichever plugin sorted first, installed or not.
    /// When no claimant is available the highest priority still wins, so the
    /// host can report a real "not found" rather than "no C/C++ support".
    /// nullptr when nothing claims the file, which is the honest answer for a
    /// language with no server.
    [[nodiscard]] LanguageServerProvider*
    languageServerFor(const QString& filePath,
                      const QString& preferredId = QString()) const;

    // --- debuggers ---------------------------------------------------------

    [[nodiscard]] const QList<DebuggerSupportProvider*>& debuggerSupports() const
    {
        return debuggerSupports_;
    }

    /// Every debugger profile the loaded plugins contribute, highest
    /// priority first. Empty means no plugin knows a debugger — and then the
    /// IDE has none, which is what "debug support is a cpp-base feature"
    /// means in practice.
    [[nodiscard]] QList<DebuggerProfile> debuggerProfiles() const;

    [[nodiscard]] const QList<DebuggerInspectorProvider*>&
    debuggerInspectors() const
    {
        return debuggerInspectors_;
    }

    /// The inspection dialect for `profileId` (a DebuggerProfile id such as
    /// "gdb"), or nullptr when no loaded plugin knows how to inspect that
    /// debugger. The pointer is owned by the plugin and lives as long as it
    /// is loaded.
    [[nodiscard]] const DebuggerDialect*
    debuggerDialectFor(const QString& profileId) const;

    /// The profile id for `program` (full path or bare name), or empty.
    /// The host uses it to pick how to talk to a debugger the user configured
    /// explicitly in a kit.
    /// The command that interrupts a running target, spelled by the plugin
    /// that owns `profileId`. Empty when that debugger cannot be interrupted
    /// from its console (or no plugin has a dialect for it) — the host then
    /// keeps the Pause action disabled rather than sending a guess.
    [[nodiscard]] QString debuggerInterruptCommand(const QString& profileId) const;

    /// The wire protocol the plugin owning `profileId` declares. The default
    /// for an unknown profile is GDB/MI: that is what a console debugger was
    /// assumed to speak before DAP existed, and it keeps old plugins working.
    [[nodiscard]] DebugProtocolKind
    debuggerProtocolKind(const QString& profileId) const;

    /// A plugin-supplied framing adapter for `profileId`, or nullptr when the
    /// host's built-in framing applies. The caller owns the result.
    [[nodiscard]] std::unique_ptr<DebugProtocolAdapter>
    createDebugProtocolAdapter(const QString& profileId) const;

    /// The transport the profile's adapter listens on. Only meaningful for
    /// profiles whose protocolKind() is Dap.
    [[nodiscard]] DebugAdapterTransport
    debuggerTransport(const QString& profileId) const;

    /// Static fields every launch/attach request for this profile needs
    /// (`type`, `request`, `mode`). Explicit caller arguments win.
    [[nodiscard]] QJsonObject
    debuggerLaunchDefaults(const QString& profileId) const;

    /// The attach plan for `request`, as `profileId`'s plugin spells it.
    /// An empty startCommands list with a reason is a real answer: "this
    /// debugger cannot attach that way".
    [[nodiscard]] DebuggerDialect::AttachPlan
    debuggerAttachPlan(const QString& profileId,
                       const DebuggerDialect::AttachRequest& request) const;

    [[nodiscard]] QString identifyDebugger(const QString& program) const;

    /// Resolve `profileId` to an executable via the plugin that owns it.
    /// `searchDirectories` are tried before PATH; empty entries are ignored.
    [[nodiscard]] QString
    resolveDebugger(const QString& profileId,
                    const QStringList& searchDirectories) const;

    // --- test frameworks ----------------------------------------------------

    [[nodiscard]] const QList<TestFrameworkProvider*>& testFrameworks() const
    {
        return testFrameworks_;
    }

    /// The adapter whose id matches `id` (case-insensitively), or nullptr.
    ///
    /// Unlike the language-server lookup there is no availability ranking: a
    /// test adapter is never "installed" or "missing" — it either parsed the
    /// binary's output or it did not, and the user picks the framework the
    /// project was built with. nullptr is the honest "no adapter for this".
    [[nodiscard]] TestFrameworkProvider*
    testFramework(const QString& id) const;

    [[nodiscard]] const QList<CoverageProvider*>& coverageProviders() const
    {
        return coverageProviders_;
    }

    // --- shell/UI extensions -------------------------------------------------

    /// The highest-priority start-page provider, or nullptr for the built-in.
    [[nodiscard]] StartupPageProvider* startupPageProvider() const;

    /// The highest-priority editor provider claiming `filePath`, or nullptr
    /// (the host then uses its built-in code editor).
    [[nodiscard]] EditorProvider* editorFor(const QString& filePath) const;

    /// The highest-priority active file-dialog provider, or nullptr.
    [[nodiscard]] FileDialogProvider* fileDialogProvider() const;

    [[nodiscard]] const QList<ProjectCreator*>& projectCreators() const
    {
        return projectCreators_;
    }
    /// Declarative templates: the host writes the files, so a plugin that
    /// only knows its language's starter files needs no dialog code.
    [[nodiscard]] const QList<ProjectTemplateProvider*>&
    projectTemplateProviders() const
    {
        return projectTemplateProviders_;
    }
    [[nodiscard]] const QList<SettingsPageProvider*>& settingsPageProviders() const
    {
        return settingsPageProviders_;
    }
    [[nodiscard]] const QList<SidebarPanelProvider*>& sidebarPanelProviders() const
    {
        return sidebarPanelProviders_;
    }
    [[nodiscard]] const QList<MenuBarProvider*>& menuBarProviders() const
    {
        return menuBarProviders_;
    }
    [[nodiscard]] const QList<EditorTopBarProvider*>& editorTopBarProviders() const
    {
        return editorTopBarProviders_;
    }
    [[nodiscard]] const QList<StatusBarProvider*>& statusBarProviders() const
    {
        return statusBarProviders_;
    }
    [[nodiscard]] const QList<MenuBarActionProvider*>&
    menuBarActionProviders() const
    {
        return menuBarActionProviders_;
    }
    /// The first plugin that supplies window title text, or nullptr.
    [[nodiscard]] TitleBarContent* titleBarContent() const;

    // ---- Visual / unified UI extension registries (API-01..API-04) ----
    [[nodiscard]] QList<ThemeProvider*> themeProviders() const;
    [[nodiscard]] QList<PluginThemeDescriptor> pluginThemes() const;
    [[nodiscard]] QList<SurfaceBackgroundProvider*>
    surfaceBackgroundProviders() const;
    [[nodiscard]] QList<IdeUiExtension*> ideUiExtensions() const;
    [[nodiscard]] QList<IdeUiExtension*>
    ideUiExtensionsFor(IdeUiExtension::Area area) const;

    /// Decoupled host-owned snapshots of theme descriptors (safe even if a
    /// plugin is later unloaded).
    [[nodiscard]] QList<PluginThemeDescriptor> themeSnapshots() const;
    void upsertThemeSnapshot(const PluginThemeDescriptor& descriptor);
    void removeThemeSnapshot(const QString& themeId);
    [[nodiscard]] bool findThemeSnapshot(const QString& themeId,
                                         PluginThemeDescriptor* out) const;

    /// Fault-isolated background provider lookup and paint helper (API-02).
    [[nodiscard]] SurfaceBackdropSpec
    activeSurfaceBackdrop(SurfaceRole role, QString* providerId = nullptr) const;
    bool safePaintSurfaceBackdrop(class QPainter& painter, const QRect& rect,
                                  SurfaceRole role,
                                  QString* errorOut = nullptr);
    [[nodiscard]] bool
    isBackgroundProviderQuarantined(const QString& providerId) const;
    void quarantineBackgroundProvider(const QString& providerId);
    void clearQuarantinedBackgroundProviders();

    /// Whether the plugin named `pluginName` (its manifest id, its display
    /// name or its file stem) declared `permission`. Unknown plugins and
    /// undeclared permissions both answer false: a plugin cannot claim a
    /// capability it did not put in its manifest.
    [[nodiscard]] bool hasPermission(const QString& pluginName,
                                     const QString& permission) const;

    // --- toolchains ---------------------------------------------------------

    [[nodiscard]] const QList<ToolchainProvider*>& toolchainProviders() const
    {
        return toolchainProviders_;
    }

    /// Every declarative settings page the loaded plugins offer, with
    /// pluginId filled in by the manager (a plugin never chooses where its
    /// own file lands). A disabled plugin contributes nothing.
    [[nodiscard]] QList<PluginSettingsSchema> settingsSchemas() const;

    /// Ask the loaded toolchain plugins what compiler `path` is. Returns the
    /// first non-empty answer, or an empty CompilerInfo when no plugin knows
    /// — the core does not guess a version or an ABI from a file name.
    [[nodiscard]] CompilerInfo describeCompiler(const QString& path,
                                                const QString& family) const;

    /// The first coverage reader that recognises `text`, or nullptr.
    ///
    /// The host reads the report into memory before asking, because picking a
    /// reader is a question about the file's syntax, not its name (a gcov
    /// file is named after its source, and an lcov report is whatever the
    /// caller called it).
    [[nodiscard]] CoverageProvider* coverageProviderFor(const QString& text) const;

    [[nodiscard]] const QList<Loaded>& loaded() const { return loaded_; }    [[nodiscard]] const QStringList& lastErrors() const { return errors_; }

private:
    /// Ask the host to drop every command registered under `pluginName`.
    /// Called when a plugin is about to be dropped after a failed
    /// initialize(): its callbacks point into the plugin's own code, so a
    /// menu entry that survives would be a dangling click. No-op when there
    /// is no services object (a headless load).
    void removeCommandsFor(const QString& pluginName);

    QList<Loaded> loaded_;
    QList<ProjectBackend*> backends_;
    /// Language-support providers, one list per extension point. They are
    /// raw pointers into plugin objects owned by sharedEntries_ /
    /// registeredEntries_; both die in shutdownPlugins(), which clears these
    /// lists in the same pass.
    QList<SyntaxHighlighterProvider*> highlighters_;
    QList<DocumentFormatter*> formatters_;
    QList<DiagnosticsParser*> diagnosticsParsers_;
    QList<LanguageServerProvider*> languageServers_;
    QList<DebuggerSupportProvider*> debuggerSupports_;
    QList<DebuggerInspectorProvider*> debuggerInspectors_;
    QList<TestFrameworkProvider*> testFrameworks_;
    QList<CoverageProvider*> coverageProviders_;
    QList<StartupPageProvider*> startupPages_;
    QList<EditorProvider*> editors_;
    QList<FileDialogProvider*> fileDialogs_;
    QList<ProjectCreator*> projectCreators_;
    QList<ProjectTemplateProvider*> projectTemplateProviders_;
    QList<SettingsPageProvider*> settingsPageProviders_;
    QList<SidebarPanelProvider*> sidebarPanelProviders_;
    QList<MenuBarProvider*> menuBarProviders_;
    QList<EditorTopBarProvider*> editorTopBarProviders_;
    QList<StatusBarProvider*> statusBarProviders_;
    QList<MenuBarActionProvider*> menuBarActionProviders_;
    QList<TitleBarContent*> titleBarContents_;
    QList<ThemeProvider*> themeProviders_;
    QList<SurfaceBackgroundProvider*> surfaceBackgroundProviders_;
    QList<IdeUiExtension*> ideUiExtensions_;
    QList<PluginThemeDescriptor> themeSnapshots_;
    QStringList quarantinedBackgroundProviders_;
    QList<ToolchainProvider*> toolchainProviders_;
    QList<SettingsSchemaProvider*> settingsSchemaProviders_;
    /// Manifest id per provider, so a settings page lands in the folder the
    /// manifest names rather than in one derived from the class name.
    QHash<ToolchainProvider*, QString> toolchainPluginIds_;
    QHash<SettingsSchemaProvider*, QString> settingsSchemaPluginIds_;
    QStringList errors_;
    IdeServices* services_ = nullptr;
    bool shutDown_ = false;

    struct SharedEntry {
        std::unique_ptr<QPluginLoader> loader;
        Plugin* plugin = nullptr;
    };
    // std::vector, not QList: both containers hold move-only entries (the
    // unique_ptr loader / owned plugin) and QList's growth path
    // instantiates the copy constructor regardless of use.
    std::vector<SharedEntry> sharedEntries_;
    /// An owned, non-shared plugin (the Lua host's script adapters) plus
    /// the source it was registered from — the key hot-unload works by.
    struct RegisteredEntry {
        std::unique_ptr<Plugin> plugin;
        QString source;
    };
    std::vector<RegisteredEntry> registeredEntries_;
};

}  // namespace LightCpp::Plugin
