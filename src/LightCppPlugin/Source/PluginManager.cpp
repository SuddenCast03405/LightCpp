#include "LightCpp/Plugin/PluginManager.hpp"

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/PluginDependencyGraph.hpp"
#include "LightCpp/Plugin/PluginManifest.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QLibrary>
#include <QPluginLoader>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <exception>

namespace LightCpp::Plugin {

namespace {

/// Whether `filePath`'s file name matches any of `patterns` (glob syntax,
/// case-insensitive on every platform: the extensions people type — ".CPP"
/// next to ".cpp" — should not silently lose highlighting).
///
/// QRegularExpression::wildcardToRegularExpression anchored with
/// \A...\z, because the default wildcard translation is unanchored and "*"
/// would then match an empty substring of every name.
bool matchesAnyPattern(const QString& filePath, const QStringList& patterns)
{
    if (patterns.isEmpty() || filePath.isEmpty()) {
        return false;
    }
    const QString name = QFileInfo(filePath).fileName();
    for (const QString& pattern : patterns) {
        const QString rx =
            QStringLiteral("\\A%1\\z")
                .arg(QRegularExpression::wildcardToRegularExpression(pattern));
        if (QRegularExpression(rx, QRegularExpression::CaseInsensitiveOption)
                .match(name)
                .hasMatch()) {
            return true;
        }
    }
    return false;
}

}  // namespace

PluginManager::PluginManager(QObject* parent) : QObject(parent) {}

PluginManager::~PluginManager()
{
    shutdownPlugins();
    // The loaders are destroyed here, but the libraries stay in memory: a
    // plugin whose code still runs (e.g. from a queued signal) must not have
    // its library yanked out from under it. The process is on its way out
    // anyway — there is no hot reload to make room for.
}

QStringList PluginManager::loadSharedPlugins(
    const QString& directory, IdeServices* services,
    const QStringList& disabledRelativePaths,
    const QStringList& coreProvidedIds)
{
    errors_.clear();
    services_ = services;

    const QDir dir(directory);
    QStringList files;
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& entry : entries) {
        if (QLibrary::isLibrary(entry.filePath())) {
            files.append(entry.fileName());
        }
    }
    if (files.isEmpty()) {
        return errors_;
    }

    // Read every manifest before loading anything: reading metadata runs no
    // plugin code, so a dependency that is broken or disabled is still
    // recognised as "present but unusable" rather than silently absent.
    // Disabled files stay in the graph as unavailable nodes so a dependent
    // gets a named reason instead of a mysterious missing dependency.
    struct Pending {
        QString file;
        QString path;
        PluginManifest manifest;
    };
    QList<Pending> pending;
    PluginDependencyGraph graph(coreProvidedIds);
    for (const QString& file : files) {
        // The disable list holds paths relative to the plugins directory;
        // shared plugins sit directly in it, so the relative path is the
        // file name.
        const bool disabled =
            disabledRelativePaths.contains(file, Qt::CaseInsensitive);
        const QString path = dir.filePath(file);
        PluginNode node;
        node.key = file;
        node.manifest = readPluginManifest(path);
        node.available = !disabled;
        graph.addNode(node);
        if (!disabled) {
            pending.append(Pending{file, path, node.manifest});
        }
    }

    const auto dependencyError = [](const QString& file,
                                    const QStringList& missing) {
        return QStringLiteral("%1: requires %2, which is disabled, missing "
                              "or failed to load — not loaded")
            .arg(file, missing.join(QStringLiteral(", ")));
    };

    QSet<QString> loadedIds;
    for (const QString& id : coreProvidedIds) {
        loadedIds.insert(id);
    }

    // Dependency-first order from the graph; plugins that cannot be ordered
    // (missing dependency or a cycle) are reported after the loop.
    const QStringList order = graph.loadOrder();
    QSet<QString> ordered;
    for (const QString& key : order) {
        ordered.insert(key);
    }
    for (const QString& file : order) {
        const auto it = std::find_if(
            pending.cbegin(), pending.cend(),
            [&file](const Pending& entry) { return entry.file == file; });
        if (it == pending.cend()) {
            continue;
        }
        const Pending& entry = *it;
        const QString path = entry.path;
        const PluginManifest manifest = entry.manifest;

        QStringList missing = graph.missingDependencies(file);
        if (missing.isEmpty()) {
            // A dependency may be present in the graph yet failed to load a
            // moment ago (load error or initialize() refused).
            for (const QString& dependency : manifest.dependencies) {
                if (!loadedIds.contains(dependency)
                    && !missing.contains(dependency)) {
                    missing.append(dependency);
                }
            }
        }
        if (!missing.isEmpty()) {
            errors_.append(dependencyError(file, missing));
            continue;
        }
        auto loader = std::make_unique<QPluginLoader>(path);

        // What reaches this branch is a file that is not a plugin at all, or
        // one whose dependencies are missing. (The Qt build and the plugin's
        // IID are checked by Qt itself: an IID mismatch never produces a
        // Plugin* and falls out of the qobject_cast below.)
        if (!loader->load()) {
            // Ask for the reason *after* the attempt, from one place. The old
            // expression read errorString() up front into `loadError`, called
            // it twice more inside a ternary whose two branches were meant to
            // be the same value, and fell back to the pre-load snapshot. It
            // happened to report the truth — measured with
            // .workbuddy/_errprobe.cpp, a constructed QPluginLoader whose path
            // exists has already tried to read the file's metadata, so
            // errorString() is not empty even before load() and the post-load
            // branch is the one that wins — but nothing about it said so, and
            // the fallback only ever activated when the answer was empty
            // anyway. One read, one explicit fallback.
            const QString reason = loader->errorString();
            errors_.append(QStringLiteral("%1: %2").arg(
                file, reason.isEmpty()
                          ? QStringLiteral("the loader gave no reason")
                          : reason));
            continue;
        }

        QObject* instance = loader->instance();
        auto* plugin = qobject_cast<Plugin*>(instance);
        if (plugin == nullptr) {
            // Say which interface the binary declares. "Not a LightC++ plugin"
            // alone hid the real cause when the plugin was built against a
            // different plugin-interface IID: Qt rejects the cast before any
            // plugin code runs, and the user had no way to tell that from a
            // file that is not a plugin at all.
            const QString actualIid = loader->metaData()
                                          .value(QStringLiteral("IID"))
                                          .toString();
            const QString expected =
                QString::fromLatin1(qobject_interface_iid<Plugin*>());
            if (!actualIid.isEmpty() && actualIid != expected) {
                errors_.append(
                    QStringLiteral("%1: built against plugin interface %2, "
                                   "this IDE expects %3 — rebuild the plugin "
                                   "against the current SDK")
                        .arg(file, actualIid, expected));
            } else {
                errors_.append(QStringLiteral(
                                   "%1: not a LightC++ plugin (missing %2 "
                                   "interface)")
                                   .arg(file, expected));
            }
            continue;
        }

        const QString pluginId =
            manifest.id.isEmpty() ? fallbackPluginId(file) : manifest.id;

        Loaded record;
        record.path = path;
        record.id = pluginId;
        record.name = plugin->name();
        record.version = plugin->version();
        record.kind = Loaded::Kind::Cpp;
        // Publisher comes straight from the plugin's metadata.json.
        record.publisher = manifest.publisher;
        record.permissions = manifest.permissions;
        record.capabilities = manifest.capabilities;
        record.dependencies = manifest.dependencies;

        if (auto* backend = qobject_cast<ProjectBackend*>(instance);
            backend != nullptr) {
            backends_.append(backend);
            record.hasBackend = true;
        }

        // A plugin may implement several extension points at once (cpp-base
        // both highlights and parses compiler output, for example), so these
        // are independent casts rather than an else-if chain.
        auto* highlighter = qobject_cast<SyntaxHighlighterProvider*>(instance);
        auto* formatter = qobject_cast<DocumentFormatter*>(instance);
        auto* parser = qobject_cast<DiagnosticsParser*>(instance);
        auto* server = qobject_cast<LanguageServerProvider*>(instance);
        auto* debugger = qobject_cast<DebuggerSupportProvider*>(instance);
        auto* inspector = qobject_cast<DebuggerInspectorProvider*>(instance);
        auto* testFramework = qobject_cast<TestFrameworkProvider*>(instance);
        auto* coverage = qobject_cast<CoverageProvider*>(instance);
        if (highlighter != nullptr) {
            highlighters_.append(highlighter);
        }
        if (formatter != nullptr) {
            formatters_.append(formatter);
        }
        if (parser != nullptr) {
            diagnosticsParsers_.append(parser);
        }
        if (server != nullptr) {
            languageServers_.append(server);
        }
        if (debugger != nullptr) {
            debuggerSupports_.append(debugger);
        }
        if (inspector != nullptr) {
            debuggerInspectors_.append(inspector);
        }
        if (testFramework != nullptr) {
            testFrameworks_.append(testFramework);
        }
        if (coverage != nullptr) {
            coverageProviders_.append(coverage);
        }

        // Shell/UI extensions. Independent casts, same reason as above: one
        // plugin may contribute a start page, a creator and a settings page.
        auto* startupPage = qobject_cast<StartupPageProvider*>(instance);
        auto* editor = qobject_cast<EditorProvider*>(instance);
        auto* fileDialog = qobject_cast<FileDialogProvider*>(instance);
        auto* creator = qobject_cast<ProjectCreator*>(instance);
        auto* templates = qobject_cast<ProjectTemplateProvider*>(instance);
        auto* settingsPage = qobject_cast<SettingsPageProvider*>(instance);
        auto* sidebarPanel = qobject_cast<SidebarPanelProvider*>(instance);
        auto* menuBar = qobject_cast<MenuBarProvider*>(instance);
        auto* editorTopBar = qobject_cast<EditorTopBarProvider*>(instance);
        auto* statusBar = qobject_cast<StatusBarProvider*>(instance);
        auto* menuBarAction = qobject_cast<MenuBarActionProvider*>(instance);
        auto* titleBar = qobject_cast<TitleBarContent*>(instance);
        auto* themeProvider = qobject_cast<ThemeProvider*>(instance);
        auto* bgProvider = qobject_cast<SurfaceBackgroundProvider*>(instance);
        auto* ideUiExt = qobject_cast<IdeUiExtension*>(instance);
        auto* toolchain = qobject_cast<ToolchainProvider*>(instance);
        auto* schemaProvider = qobject_cast<SettingsSchemaProvider*>(instance);
        if (startupPage != nullptr) {
            startupPages_.append(startupPage);
        }
        if (editor != nullptr) {
            editors_.append(editor);
        }
        if (fileDialog != nullptr) {
            fileDialogs_.append(fileDialog);
        }
        if (creator != nullptr) {
            projectCreators_.append(creator);
        }
        if (templates != nullptr) {
            projectTemplateProviders_.append(templates);
        }
        if (settingsPage != nullptr) {
            settingsPageProviders_.append(settingsPage);
        }
        if (sidebarPanel != nullptr) {
            sidebarPanelProviders_.append(sidebarPanel);
        }
        if (menuBar != nullptr) {
            menuBarProviders_.append(menuBar);
        }
        if (editorTopBar != nullptr) {
            editorTopBarProviders_.append(editorTopBar);
        }
        if (statusBar != nullptr) {
            statusBarProviders_.append(statusBar);
        }
        if (menuBarAction != nullptr) {
            menuBarActionProviders_.append(menuBarAction);
        }
        if (titleBar != nullptr) {
            titleBarContents_.append(titleBar);
        }
        if (themeProvider != nullptr) {
            themeProviders_.append(themeProvider);
            for (const auto& desc : themeProvider->themes()) {
                if (desc.isValid()) {
                    upsertThemeSnapshot(desc);
                }
            }
        }
        if (bgProvider != nullptr) {
            surfaceBackgroundProviders_.append(bgProvider);
        }
        if (ideUiExt != nullptr) {
            ideUiExtensions_.append(ideUiExt);
        }
        if (toolchain != nullptr) {
            toolchainProviders_.append(toolchain);
            toolchainPluginIds_.insert(toolchain, pluginId);
        }
        if (schemaProvider != nullptr) {
            settingsSchemaProviders_.append(schemaProvider);
            settingsSchemaPluginIds_.insert(schemaProvider, pluginId);
        }

        // Make the record visible before initialize(): a plugin that runs an
        // external program from initialize() asks IdeServices::runProcess(),
        // which checks this record's permissions. The record is withdrawn
        // again when initialize() refuses.
        loaded_.append(record);
        if (!plugin->initialize(services_)) {
            loaded_.removeLast();
            errors_.append(
                QStringLiteral("%1: initialize() failed").arg(file));
            // Undo every registration this plugin made before refusing: the
            // pointers below would dangle once the plugin is dropped.
            if (record.hasBackend) {
                backends_.removeLast();
            }
            if (highlighter != nullptr) {
                highlighters_.removeLast();
            }
            if (formatter != nullptr) {
                formatters_.removeLast();
            }
            if (parser != nullptr) {
                diagnosticsParsers_.removeLast();
            }
            if (server != nullptr) {
                languageServers_.removeLast();
            }
            if (debugger != nullptr) {
                debuggerSupports_.removeLast();
            }
            if (inspector != nullptr) {
                debuggerInspectors_.removeLast();
            }
            if (testFramework != nullptr) {
                testFrameworks_.removeLast();
            }
            if (coverage != nullptr) {
                coverageProviders_.removeLast();
            }
            if (startupPage != nullptr) {
                startupPages_.removeLast();
            }
            if (editor != nullptr) {
                editors_.removeLast();
            }
            if (fileDialog != nullptr) {
                fileDialogs_.removeLast();
            }
            if (creator != nullptr) {
                projectCreators_.removeLast();
            }
            if (templates != nullptr) {
                projectTemplateProviders_.removeLast();
            }
            if (settingsPage != nullptr) {
                settingsPageProviders_.removeLast();
            }
            if (sidebarPanel != nullptr) {
                sidebarPanelProviders_.removeLast();
            }
            if (menuBar != nullptr) {
                menuBarProviders_.removeLast();
            }
            if (editorTopBar != nullptr) {
                editorTopBarProviders_.removeLast();
            }
            if (statusBar != nullptr) {
                statusBarProviders_.removeLast();
            }
            if (menuBarAction != nullptr) {
                menuBarActionProviders_.removeLast();
            }
            if (titleBar != nullptr) {
                titleBarContents_.removeLast();
            }
            if (themeProvider != nullptr) {
                themeProviders_.removeLast();
            }
            if (bgProvider != nullptr) {
                surfaceBackgroundProviders_.removeLast();
            }
            if (ideUiExt != nullptr) {
                ideUiExtensions_.removeLast();
            }
            if (toolchain != nullptr) {
                toolchainProviders_.removeLast();
                toolchainPluginIds_.remove(toolchain);
            }
            if (schemaProvider != nullptr) {
                settingsSchemaProviders_.removeLast();
                settingsSchemaPluginIds_.remove(schemaProvider);
            }
            // Anything the plugin registered before refusing would outlive
            // it: a menu entry whose callback points into the plugin's code.
            // It cannot clean up after returning false, so the host does.
            removeCommandsFor(plugin->name());
            continue;
        }

        sharedEntries_.push_back(SharedEntry{std::move(loader), plugin});
        loadedIds.insert(record.id);
        for (const QString& capability : record.capabilities) {
            loadedIds.insert(capability);
        }
    }

    // Whatever never reached load order: a dependency nothing provides (or
    // one that is disabled) and cycles. Name the culprits — "why did my
    // plugin vanish?" is answered here, not by a silent empty panel.
    for (const Pending& entry : pending) {
        if (ordered.contains(entry.file)) {
            continue;
        }
        const QStringList missing = graph.missingDependencies(entry.file);
        errors_.append(missing.isEmpty()
                           ? QStringLiteral("%1: dependency cycle, not loaded")
                                 .arg(entry.file)
                           : dependencyError(entry.file, missing));
    }
    return errors_;
}

void PluginManager::registerPlugin(std::unique_ptr<Plugin> plugin,
                                   IdeServices* services,
                                   const QString& source)
{
    services_ = services;
    const PluginManifest manifest = readPluginManifest(source);
    Loaded record;
    record.path = source;
    record.id = manifest.id;
    record.name = plugin->name();
    record.version = plugin->version();
    record.kind = Loaded::Kind::Lua;
    record.publisher = plugin->publisher();
    record.permissions = manifest.permissions;
    record.capabilities = manifest.capabilities;
    record.dependencies = manifest.dependencies;
    // Same ordering as the shared-library path: a script's onInit may call
    // runProcess(), which needs to see this record's permissions.
    loaded_.append(record);
    if (!plugin->initialize(services_)) {
        loaded_.removeLast();
        errors_.append(QStringLiteral("%1: initialize() failed").arg(source));
        // Same reason as the shared-library path. The Lua host also cleans up
        // under the script's file name from inside its own initialize(); this
        // second call covers a script whose plugin.name differs from that
        // stem, and removing nothing is a no-op.
        removeCommandsFor(plugin->name());
        return;  // unique_ptr drops the failed plugin here
    }
    // A registered plugin may implement ProjectBackend too. It used to be
    // documented as impossible because only shared libraries reach the
    // extension points — but the cast is a plain qobject_cast on an object in
    // this process, identical to the shared-library path above, and skipping
    // it silently dropped the backend (a real hazard for tests and for any
    // in-process plugin host that does not use a .so per plugin).
    // ProjectBackend is a non-QObject interface, so the cast has to go through
    // the QObject side (Q_INTERFACES on the concrete class makes it work).
    QObject* instance = dynamic_cast<QObject*>(plugin.get());
    if (auto* backend = instance != nullptr
                            ? qobject_cast<ProjectBackend*>(instance)
                            : nullptr;
        backend != nullptr) {
        backends_.append(backend);
        record.hasBackend = true;
        if (!loaded_.isEmpty()) {
            loaded_.last().hasBackend = true;
        }
    }
    // The same applies to the other language-support interfaces. A registered
    // (in-process) plugin is a normal QObject, so the casts work identically;
    // skipping them would make "plugin" mean two different things depending on
    // how it was loaded.
    if (instance != nullptr) {
        if (auto* highlighter = qobject_cast<SyntaxHighlighterProvider*>(instance);
            highlighter != nullptr) {
            highlighters_.append(highlighter);
        }
        if (auto* formatter = qobject_cast<DocumentFormatter*>(instance);
            formatter != nullptr) {
            formatters_.append(formatter);
        }
        if (auto* parser = qobject_cast<DiagnosticsParser*>(instance);
            parser != nullptr) {
            diagnosticsParsers_.append(parser);
        }
        if (auto* server = qobject_cast<LanguageServerProvider*>(instance);
            server != nullptr) {
            languageServers_.append(server);
        }
        if (auto* debugger = qobject_cast<DebuggerSupportProvider*>(instance);
            debugger != nullptr) {
            debuggerSupports_.append(debugger);
        }
        if (auto* inspector = qobject_cast<DebuggerInspectorProvider*>(instance);
            inspector != nullptr) {
            debuggerInspectors_.append(inspector);
        }
        if (auto* testFramework = qobject_cast<TestFrameworkProvider*>(instance);
            testFramework != nullptr) {
            testFrameworks_.append(testFramework);
        }
        if (auto* coverage = qobject_cast<CoverageProvider*>(instance);
            coverage != nullptr) {
            coverageProviders_.append(coverage);
        }
        if (auto* startupPage = qobject_cast<StartupPageProvider*>(instance);
            startupPage != nullptr) {
            startupPages_.append(startupPage);
        }
        if (auto* editor = qobject_cast<EditorProvider*>(instance);
            editor != nullptr) {
            editors_.append(editor);
        }
        if (auto* fileDialog = qobject_cast<FileDialogProvider*>(instance);
            fileDialog != nullptr) {
            fileDialogs_.append(fileDialog);
        }
        if (auto* creator = qobject_cast<ProjectCreator*>(instance);
            creator != nullptr) {
            projectCreators_.append(creator);
        }
        if (auto* templates =
                qobject_cast<ProjectTemplateProvider*>(instance);
            templates != nullptr) {
            projectTemplateProviders_.append(templates);
        }
        if (auto* settingsPage = qobject_cast<SettingsPageProvider*>(instance);
            settingsPage != nullptr) {
            settingsPageProviders_.append(settingsPage);
        }
        if (auto* sidebarPanel = qobject_cast<SidebarPanelProvider*>(instance);
            sidebarPanel != nullptr) {
            sidebarPanelProviders_.append(sidebarPanel);
        }
        if (auto* menuBar = qobject_cast<MenuBarProvider*>(instance);
            menuBar != nullptr) {
            menuBarProviders_.append(menuBar);
        }
        if (auto* editorTopBar = qobject_cast<EditorTopBarProvider*>(instance);
            editorTopBar != nullptr) {
            editorTopBarProviders_.append(editorTopBar);
        }
        if (auto* statusBar = qobject_cast<StatusBarProvider*>(instance);
            statusBar != nullptr) {
            statusBarProviders_.append(statusBar);
        }
        if (auto* menuBarAction =
                qobject_cast<MenuBarActionProvider*>(instance);
            menuBarAction != nullptr) {
            menuBarActionProviders_.append(menuBarAction);
        }
        if (auto* titleBar = qobject_cast<TitleBarContent*>(instance);
            titleBar != nullptr) {
            titleBarContents_.append(titleBar);
        }
        if (auto* themeProvider = qobject_cast<ThemeProvider*>(instance);
            themeProvider != nullptr) {
            themeProviders_.append(themeProvider);
            for (const auto& desc : themeProvider->themes()) {
                if (desc.isValid()) {
                    upsertThemeSnapshot(desc);
                }
            }
        }
        if (auto* bgProvider = qobject_cast<SurfaceBackgroundProvider*>(instance);
            bgProvider != nullptr) {
            surfaceBackgroundProviders_.append(bgProvider);
        }
        if (auto* ideUiExt = qobject_cast<IdeUiExtension*>(instance);
            ideUiExt != nullptr) {
            ideUiExtensions_.append(ideUiExt);
        }
        if (auto* toolchain = qobject_cast<ToolchainProvider*>(instance);
            toolchain != nullptr) {
            toolchainProviders_.append(toolchain);
            toolchainPluginIds_.insert(
                toolchain, fallbackPluginId(source));
        }
        if (auto* schemaProvider =
                qobject_cast<SettingsSchemaProvider*>(instance);
            schemaProvider != nullptr) {
            settingsSchemaProviders_.append(schemaProvider);
            settingsSchemaPluginIds_.insert(
                schemaProvider, fallbackPluginId(source));
        }
    }
    registeredEntries_.push_back(RegisteredEntry{std::move(plugin), source});
}

void PluginManager::removeCommandsFor(const QString& pluginName)
{
    if (services_ != nullptr) {
        services_->removePluginCommands(pluginName);
    }
}

void PluginManager::shutdownPlugins()
{
    if (shutDown_) {
        return;
    }
    shutDown_ = true;
    // Reverse order: a later plugin may have built on an earlier one.
    for (auto it = registeredEntries_.rbegin();
         it != registeredEntries_.rend(); ++it) {
        it->plugin->shutdown();
    }
    for (auto it = sharedEntries_.rbegin(); it != sharedEntries_.rend(); ++it) {
        it->plugin->shutdown();
    }
    registeredEntries_.clear();
    backends_.clear();
    highlighters_.clear();
    formatters_.clear();
    diagnosticsParsers_.clear();
    languageServers_.clear();
    debuggerSupports_.clear();
    debuggerInspectors_.clear();
    testFrameworks_.clear();
    coverageProviders_.clear();
    startupPages_.clear();
    editors_.clear();
    fileDialogs_.clear();
    projectCreators_.clear();
    projectTemplateProviders_.clear();
    settingsPageProviders_.clear();
    sidebarPanelProviders_.clear();
    menuBarProviders_.clear();
    editorTopBarProviders_.clear();
    statusBarProviders_.clear();
    menuBarActionProviders_.clear();
    titleBarContents_.clear();
    themeProviders_.clear();
    surfaceBackgroundProviders_.clear();
    ideUiExtensions_.clear();
    quarantinedBackgroundProviders_.clear();
    toolchainProviders_.clear();
    toolchainPluginIds_.clear();
    settingsSchemaProviders_.clear();
    settingsSchemaPluginIds_.clear();
    loaded_.clear();
}

bool PluginManager::unloadRegistered(const QString& source)
{
    if (shutDown_) {
        return false;
    }
    // Registered plugins (the Lua host's script adapters) can be torn down
    // safely: shutdown() runs plugin.onShutdown() and closes the state.
    // Shared-library plugins are not touchable this way — the disablement
    // of those needs a restart.
    for (auto it = registeredEntries_.rbegin();
         it != registeredEntries_.rend(); ++it) {
        if (it->source != source) {
            continue;
        }
        it->plugin->shutdown();
        // Its ProjectBackend (if any) points into the object about to be
        // destroyed, so drop it before the erase — an unloaded plugin must
        // stop claiming project files.
        QObject* instance = dynamic_cast<QObject*>(it->plugin.get());
        if (auto* backend = instance != nullptr
                                ? qobject_cast<ProjectBackend*>(instance)
                                : nullptr;
            backend != nullptr) {
            backends_.removeAll(backend);
        }
        // Every other interface the plugin registered points into the same
        // object; leaving one behind would route the next request into freed
        // memory.
        if (instance != nullptr) {
            if (auto* highlighter = qobject_cast<SyntaxHighlighterProvider*>(instance);
                highlighter != nullptr) {
                highlighters_.removeAll(highlighter);
            }
            if (auto* formatter = qobject_cast<DocumentFormatter*>(instance);
                formatter != nullptr) {
                formatters_.removeAll(formatter);
            }
            if (auto* parser = qobject_cast<DiagnosticsParser*>(instance);
                parser != nullptr) {
                diagnosticsParsers_.removeAll(parser);
            }
            if (auto* server = qobject_cast<LanguageServerProvider*>(instance);
                server != nullptr) {
                languageServers_.removeAll(server);
            }
            if (auto* debugger = qobject_cast<DebuggerSupportProvider*>(instance);
                debugger != nullptr) {
                debuggerSupports_.removeAll(debugger);
            }
            if (auto* inspector = qobject_cast<DebuggerInspectorProvider*>(instance);
                inspector != nullptr) {
                debuggerInspectors_.removeAll(inspector);
            }
            if (auto* testFramework = qobject_cast<TestFrameworkProvider*>(instance);
                testFramework != nullptr) {
                testFrameworks_.removeAll(testFramework);
            }
            if (auto* coverage = qobject_cast<CoverageProvider*>(instance);
                coverage != nullptr) {
                coverageProviders_.removeAll(coverage);
            }
            if (auto* startupPage = qobject_cast<StartupPageProvider*>(instance);
                startupPage != nullptr) {
                startupPages_.removeAll(startupPage);
            }
            if (auto* editor = qobject_cast<EditorProvider*>(instance);
                editor != nullptr) {
                editors_.removeAll(editor);
            }
            if (auto* fileDialog = qobject_cast<FileDialogProvider*>(instance);
                fileDialog != nullptr) {
                fileDialogs_.removeAll(fileDialog);
            }
            if (auto* creator = qobject_cast<ProjectCreator*>(instance);
                creator != nullptr) {
                projectCreators_.removeAll(creator);
            }
            if (auto* templates =
                    qobject_cast<ProjectTemplateProvider*>(instance);
                templates != nullptr) {
                projectTemplateProviders_.removeAll(templates);
            }
            if (auto* settingsPage = qobject_cast<SettingsPageProvider*>(instance);
                settingsPage != nullptr) {
                settingsPageProviders_.removeAll(settingsPage);
            }
            if (auto* sidebarPanel = qobject_cast<SidebarPanelProvider*>(instance);
                sidebarPanel != nullptr) {
                sidebarPanelProviders_.removeAll(sidebarPanel);
            }
            if (auto* menuBar = qobject_cast<MenuBarProvider*>(instance);
                menuBar != nullptr) {
                menuBarProviders_.removeAll(menuBar);
            }
            if (auto* editorTopBar =
                    qobject_cast<EditorTopBarProvider*>(instance);
                editorTopBar != nullptr) {
                editorTopBarProviders_.removeAll(editorTopBar);
            }
            if (auto* statusBar = qobject_cast<StatusBarProvider*>(instance);
                statusBar != nullptr) {
                statusBarProviders_.removeAll(statusBar);
            }
            if (auto* menuBarAction =
                    qobject_cast<MenuBarActionProvider*>(instance);
                menuBarAction != nullptr) {
                menuBarActionProviders_.removeAll(menuBarAction);
            }
            if (auto* titleBar = qobject_cast<TitleBarContent*>(instance);
                titleBar != nullptr) {
                titleBarContents_.removeAll(titleBar);
            }
            if (auto* themeProvider = qobject_cast<ThemeProvider*>(instance);
                themeProvider != nullptr) {
                themeProviders_.removeAll(themeProvider);
            }
            if (auto* bgProvider = qobject_cast<SurfaceBackgroundProvider*>(instance);
                bgProvider != nullptr) {
                surfaceBackgroundProviders_.removeAll(bgProvider);
            }
            if (auto* ideUiExt = qobject_cast<IdeUiExtension*>(instance);
                ideUiExt != nullptr) {
                ideUiExtensions_.removeAll(ideUiExt);
            }
            if (auto* toolchain = qobject_cast<ToolchainProvider*>(instance);
                toolchain != nullptr) {
                toolchainProviders_.removeAll(toolchain);
                toolchainPluginIds_.remove(toolchain);
            }
            if (auto* schemaProvider =
                    qobject_cast<SettingsSchemaProvider*>(instance);
                schemaProvider != nullptr) {
                settingsSchemaProviders_.removeAll(schemaProvider);
                settingsSchemaPluginIds_.remove(schemaProvider);
            }
        }
        for (auto lit = loaded_.begin(); lit != loaded_.end(); ++lit) {
            if (lit->kind == Loaded::Kind::Lua && lit->path == source) {
                loaded_.erase(lit);
                break;
            }
        }
        // rbegin() iterator -> forward erase position.
        registeredEntries_.erase(std::next(it).base());
        return true;
    }
    return false;
}

ProjectBackend* PluginManager::backendFor(const QString& filePath) const
{
    ProjectBackend* best = nullptr;
    int bestPriority = 0;
    for (ProjectBackend* backend : backends_) {
        if (!backend->canOpenProject(filePath)) {
            continue;
        }
        const int priority = backend->descriptorPriority();
        // Only a strictly higher rank displaces the current pick, so a tie
        // keeps load order — the same rule projectDescriptorIn() uses.
        if (best == nullptr || priority > bestPriority) {
            best = backend;
            bestPriority = priority;
        }
    }
    return best;
}

QStringList PluginManager::projectFilters() const
{
    QStringList filters;
    for (ProjectBackend* backend : backends_) {
        const QString filter = backend->projectFilter();
        if (!filter.isEmpty()) {
            filters.append(filter);
        }
    }
    return filters;
}

QString PluginManager::projectDescriptorIn(const QString& dir) const
{
    if (dir.isEmpty()) {
        return {};
    }
    const QDir directory(dir);
    if (!directory.exists()) {
        return {};
    }
    // Readable files only, alphabetical and case-insensitive, so the tie-break
    // inside one format is stable on every platform.
    const QStringList names =
        directory.entryList(QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);

    QString best;
    int bestPriority = 0;
    for (ProjectBackend* backend : backends_) {
        const int priority = backend->descriptorPriority();
        // Only a strictly higher rank may displace what is already there:
        // between two equally ranked candidates the first one seen wins, and
        // "first" is alphabetical because that is the order `names` is in.
        if (!best.isEmpty() && priority <= bestPriority) {
            continue;
        }
        for (const QString& name : names) {
            const QString path = directory.absoluteFilePath(name);
            // canOpenProject() is the backend's own name-based check — the
            // same one Open Project uses, so the two can never disagree about
            // what a given plugin can open.
            if (!backend->canOpenProject(path)) {
                continue;
            }
            best = path;
            bestPriority = priority;
            break;  // this backend's alphabetically first match only
        }
    }
    return best;
}

SyntaxHighlighterProvider*
PluginManager::highlighterFor(const QString& filePath) const
{
    for (SyntaxHighlighterProvider* provider : highlighters_) {
        if (matchesAnyPattern(filePath, provider->filePatterns())) {
            return provider;
        }
    }
    return nullptr;
}

DocumentFormatter* PluginManager::formatterFor(const QString& filePath) const
{
    for (DocumentFormatter* formatter : formatters_) {
        if (matchesAnyPattern(filePath, formatter->filePatterns())) {
            return formatter;
        }
    }
    return nullptr;
}

DiagnosticsParser*
PluginManager::diagnosticsParserFor(const QString& languageId) const
{
    for (DiagnosticsParser* parser : diagnosticsParsers_) {
        if (parser->languageId().compare(languageId, Qt::CaseInsensitive) == 0) {
            return parser;
        }
    }
    return nullptr;
}

LanguageServerProvider*
PluginManager::languageServerFor(const QString& filePath,
                                const QString& preferredId) const
{
    LanguageServerProvider* highest = nullptr;
    LanguageServerProvider* highestAvailable = nullptr;
    for (LanguageServerProvider* server : languageServers_) {
        if (!matchesAnyPattern(filePath, server->filePatterns())) {
            continue;
        }
        // The preference is checked per file, not once for the process: a
        // project can hold both C++ and, say, CMake files, and only the
        // C/C++ ones should be routed to the C/C++ engine. An explicit choice
        // is answered as asked, even when its binary is missing — the host
        // reports that, which is more useful than silently running the other
        // engine while the menu still says "ccls".
        if (!preferredId.isEmpty()
            && server->id().compare(preferredId, Qt::CaseInsensitive) == 0) {
            return server;
        }
        if (highest == nullptr || server->priority() > highest->priority()) {
            highest = server;
        }
        // Between engines the user did *not* name, "installed" outranks
        // "higher priority": clangd and ccls ship the same priority, and
        // load order would otherwise hand every project to whichever plugin
        // sorted first even when its executable is nowhere on the machine.
        if (!server->isAvailable()) {
            continue;
        }
        if (highestAvailable == nullptr
            || server->priority() > highestAvailable->priority()) {
            highestAvailable = server;
        }
    }
    return highestAvailable != nullptr ? highestAvailable : highest;
}

const DebuggerDialect*
PluginManager::debuggerDialectFor(const QString& profileId) const
{
    for (DebuggerInspectorProvider* inspector : debuggerInspectors_) {
        if (const DebuggerDialect* dialect =
                inspector->debuggerDialect(profileId);
            dialect != nullptr) {
            return dialect;
        }
    }
    return nullptr;
}

QString PluginManager::debuggerInterruptCommand(const QString& profileId) const
{
    if (const DebuggerDialect* dialect = debuggerDialectFor(profileId);
        dialect != nullptr) {
        return dialect->interruptCommand();
    }
    return {};
}

DebugProtocolKind PluginManager::debuggerProtocolKind(const QString& profileId) const
{
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        for (const DebuggerProfile& profile : support->debuggerProfiles()) {
            if (profile.id.compare(profileId, Qt::CaseInsensitive) == 0) {
                return support->protocolKind(profile.id);
            }
        }
    }
    return DebugProtocolKind::GdbMi;
}

DebugAdapterTransport
PluginManager::debuggerTransport(const QString& profileId) const
{
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        for (const DebuggerProfile& profile : support->debuggerProfiles()) {
            if (profile.id.compare(profileId, Qt::CaseInsensitive) == 0) {
                return profile.transport;
            }
        }
    }
    return DebugAdapterTransport::Stdio;
}

QJsonObject
PluginManager::debuggerLaunchDefaults(const QString& profileId) const
{
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        for (const DebuggerProfile& profile : support->debuggerProfiles()) {
            if (profile.id.compare(profileId, Qt::CaseInsensitive) == 0) {
                return profile.launchRequestDefaults;
            }
        }
    }
    return {};
}

std::unique_ptr<DebugProtocolAdapter>
PluginManager::createDebugProtocolAdapter(const QString& profileId) const
{
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        const QList<DebuggerProfile> profiles = support->debuggerProfiles();
        const bool owns = std::any_of(
            profiles.begin(), profiles.end(),
            [&profileId](const DebuggerProfile& profile) {
                return profile.id.compare(profileId, Qt::CaseInsensitive) == 0;
            });
        if (!owns) {
            continue;
        }
        // The provider hands out ownership; wrapping it here keeps the caller
        // from having to remember which lookup returned a raw pointer.
        return std::unique_ptr<DebugProtocolAdapter>(
            support->createProtocolAdapter(profileId));
    }
    return nullptr;
}

DebuggerDialect::AttachPlan PluginManager::debuggerAttachPlan(
    const QString& profileId, const DebuggerDialect::AttachRequest& request) const
{
    if (const DebuggerDialect* dialect = debuggerDialectFor(profileId);
        dialect != nullptr) {
        return dialect->attachCommands(request);
    }
    return {QStringList(),
            QStringLiteral("no plugin provides attach commands for '%1'")
                .arg(profileId)};
}

QList<DebuggerProfile> PluginManager::debuggerProfiles() const
{
    QList<DebuggerProfile> all;
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        all.append(support->debuggerProfiles());
    }
    // Highest priority first, stable for equal ranks so a plugin's own
    // preference order survives the merge.
    std::stable_sort(all.begin(), all.end(),
                     [](const DebuggerProfile& a, const DebuggerProfile& b) {
                         return a.priority > b.priority;
                     });
    return all;
}

QString PluginManager::identifyDebugger(const QString& program) const
{
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        const QString id = support->identify(program);
        if (!id.isEmpty()) {
            return id;
        }
    }
    return {};
}

QString PluginManager::resolveDebugger(
    const QString& profileId, const QStringList& searchDirectories) const
{
    if (profileId.isEmpty()) {
        return {};
    }
    for (DebuggerSupportProvider* support : debuggerSupports_) {
        // Ask only the plugin that published the profile: another one would
        // have to guess what "gdb" means, which is the knowledge this split
        // is trying to keep in one place.
        const QList<DebuggerProfile> profiles = support->debuggerProfiles();
        const bool owns = std::any_of(
            profiles.begin(), profiles.end(),
            [&profileId](const DebuggerProfile& profile) {
                return profile.id.compare(profileId, Qt::CaseInsensitive) == 0;
            });
        if (!owns) {
            continue;
        }
        const QString program =
            support->resolveExecutable(profileId, searchDirectories);
        if (!program.isEmpty()) {
            return program;
        }
    }
    return {};
}

TestFrameworkProvider* PluginManager::testFramework(const QString& id) const
{
    if (id.isEmpty()) {
        return nullptr;
    }
    const auto found = std::find_if(
        testFrameworks_.begin(), testFrameworks_.end(),
        [&id](const TestFrameworkProvider* provider) {
            return provider->id().compare(id, Qt::CaseInsensitive) == 0;
        });
    return found == testFrameworks_.end() ? nullptr : *found;
}

CoverageProvider* PluginManager::coverageProviderFor(const QString& text) const
{
    if (text.isEmpty()) {
        return nullptr;
    }
    for (CoverageProvider* provider : coverageProviders_) {
        if (provider->canParse(text)) {
            return provider;
        }
    }
    return nullptr;
}

StartupPageProvider* PluginManager::startupPageProvider() const
{
    StartupPageProvider* best = nullptr;
    for (StartupPageProvider* provider : startupPages_) {
        if (best == nullptr || provider->priority() > best->priority()) {
            best = provider;
        }
    }
    return best;
}

EditorProvider* PluginManager::editorFor(const QString& filePath) const
{
    EditorProvider* best = nullptr;
    for (EditorProvider* provider : editors_) {
        if (!matchesAnyPattern(filePath, provider->filePatterns())) {
            continue;
        }
        if (best == nullptr || provider->priority() > best->priority()) {
            best = provider;
        }
    }
    return best;
}

FileDialogProvider* PluginManager::fileDialogProvider() const
{
    FileDialogProvider* best = nullptr;
    for (FileDialogProvider* provider : fileDialogs_) {
        if (!provider->isActive()) {
            continue;
        }
        if (best == nullptr || provider->priority() > best->priority()) {
            best = provider;
        }
    }
    return best;
}

TitleBarContent* PluginManager::titleBarContent() const
{
    return titleBarContents_.isEmpty() ? nullptr : titleBarContents_.first();
}

QList<ThemeProvider*> PluginManager::themeProviders() const
{
    return themeProviders_;
}

QList<PluginThemeDescriptor> PluginManager::pluginThemes() const
{
    QList<ThemeProvider*> ordered = themeProviders_;
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const ThemeProvider* a, const ThemeProvider* b) {
                         return a->priority() > b->priority();
                     });
    QList<PluginThemeDescriptor> result;
    QSet<QString> seen;
    for (const auto* provider : ordered) {
        if (provider == nullptr) {
            continue;
        }
        for (const auto& desc : provider->themes()) {
            if (!desc.isValid() || seen.contains(desc.id)) {
                continue;
            }
            seen.insert(desc.id);
            result.append(desc);
        }
    }
    return result;
}

QList<SurfaceBackgroundProvider*>
PluginManager::surfaceBackgroundProviders() const
{
    return surfaceBackgroundProviders_;
}

QList<IdeUiExtension*> PluginManager::ideUiExtensions() const
{
    return ideUiExtensions_;
}

QList<IdeUiExtension*>
PluginManager::ideUiExtensionsFor(IdeUiExtension::Area area) const
{
    QList<IdeUiExtension*> matching;
    for (auto* ext : ideUiExtensions_) {
        if (ext != nullptr && ext->area() == area) {
            matching.append(ext);
        }
    }
    return matching;
}

QList<PluginThemeDescriptor> PluginManager::themeSnapshots() const
{
    return themeSnapshots_;
}

void PluginManager::upsertThemeSnapshot(const PluginThemeDescriptor& descriptor)
{
    if (!descriptor.isValid()) {
        return;
    }
    for (auto& existing : themeSnapshots_) {
        if (existing.id == descriptor.id) {
            existing = descriptor;
            return;
        }
    }
    themeSnapshots_.append(descriptor);
}

void PluginManager::removeThemeSnapshot(const QString& themeId)
{
    themeSnapshots_.erase(
        std::remove_if(themeSnapshots_.begin(), themeSnapshots_.end(),
                       [&themeId](const PluginThemeDescriptor& d) {
                           return d.id == themeId;
                       }),
        themeSnapshots_.end());
}

bool PluginManager::findThemeSnapshot(const QString& themeId,
                                      PluginThemeDescriptor* out) const
{
    for (const auto& d : themeSnapshots_) {
        if (d.id == themeId) {
            if (out != nullptr) {
                *out = d;
            }
            return true;
        }
    }
    return false;
}

SurfaceBackdropSpec
PluginManager::activeSurfaceBackdrop(SurfaceRole role,
                                     QString* providerId) const
{
    QList<SurfaceBackgroundProvider*> ordered = surfaceBackgroundProviders_;
    std::stable_sort(
        ordered.begin(), ordered.end(),
        [](const SurfaceBackgroundProvider* a,
           const SurfaceBackgroundProvider* b) {
            return a->priority() > b->priority();
        });
    for (auto* provider : ordered) {
        if (provider == nullptr) {
            continue;
        }
        const QString id = provider->id();
        if (isBackgroundProviderQuarantined(id)) {
            continue;
        }
        if (!provider->hasBackdropFor(role)) {
            continue;
        }
        const SurfaceBackdropSpec spec = provider->backdropFor(role);
        if (!spec.isEmpty()) {
            if (providerId != nullptr) {
                *providerId = id;
            }
            return spec;
        }
    }
    if (providerId != nullptr) {
        providerId->clear();
    }
    return {};
}

bool PluginManager::safePaintSurfaceBackdrop(QPainter& painter,
                                             const QRect& rect,
                                             SurfaceRole role,
                                             QString* errorOut)
{
    QList<SurfaceBackgroundProvider*> ordered = surfaceBackgroundProviders_;
    std::stable_sort(
        ordered.begin(), ordered.end(),
        [](const SurfaceBackgroundProvider* a,
           const SurfaceBackgroundProvider* b) {
            return a->priority() > b->priority();
        });
    for (auto* provider : ordered) {
        if (provider == nullptr) {
            continue;
        }
        const QString id = provider->id();
        if (isBackgroundProviderQuarantined(id)) {
            continue;
        }
        try {
            if (provider->paintBackdrop(painter, rect, role)) {
                return true;
            }
        } catch (const std::exception& ex) {
            quarantineBackgroundProvider(id);
            if (errorOut != nullptr) {
                *errorOut = QString::fromUtf8(ex.what());
            }
        } catch (...) {
            quarantineBackgroundProvider(id);
            if (errorOut != nullptr) {
                *errorOut = QStringLiteral(
                    "Unknown exception in SurfaceBackgroundProvider");
            }
        }
    }
    return false;
}

bool PluginManager::isBackgroundProviderQuarantined(
    const QString& providerId) const
{
    return quarantinedBackgroundProviders_.contains(providerId);
}

void PluginManager::quarantineBackgroundProvider(const QString& providerId)
{
    if (!providerId.isEmpty()
        && !quarantinedBackgroundProviders_.contains(providerId)) {
        quarantinedBackgroundProviders_.append(providerId);
    }
}

void PluginManager::clearQuarantinedBackgroundProviders()
{
    quarantinedBackgroundProviders_.clear();
}

QList<PluginSettingsSchema> PluginManager::settingsSchemas() const
{
    QList<PluginSettingsSchema> schemas;
    QSet<QString> seen;
    const auto add = [&schemas, &seen](PluginSettingsSchema schema,
                                       const QString& manifestId) {
        if (schema.isEmpty()) {
            return;
        }
        // The page is stored under the plugin's own folder. The manifest id
        // wins (it is the identity dependency resolution uses); a provider
        // without one falls back to its plugin name.
        if (schema.pluginId.isEmpty()) {
            schema.pluginId = manifestId;
        }
        if (schema.pluginId.isEmpty() || seen.contains(schema.pluginId)) {
            return;
        }
        seen.insert(schema.pluginId);
        schemas.append(schema);
    };

    for (SettingsSchemaProvider* provider : settingsSchemaProviders_) {
        if (provider != nullptr) {
            add(provider->settingsSchema(),
                settingsSchemaPluginIds_.value(provider));
        }
    }
    for (ToolchainProvider* provider : toolchainProviders_) {
        if (provider == nullptr) {
            continue;
        }
        // A plugin may implement both interfaces; its schema was added above.
        if (auto* object = dynamic_cast<QObject*>(provider);
            object != nullptr
            && qobject_cast<SettingsSchemaProvider*>(object) != nullptr) {
            continue;
        }
        add(provider->settingsSchema(), toolchainPluginIds_.value(provider));
    }

    // There is deliberately no "page for every highlighter" fallback here.
    // A page is a promise that the plugin on the other side reads the value;
    // auto-generated Compiler / Interpreter path boxes were written to disk
    // and read by nobody, and the auto page for the C++ highlighter showed a
    // second, empty C++ toolchain page next to cpp-toolchain's real one.
    // Language plugins that need settings declare them themselves through
    // SettingsSchemaProvider and read them back from their own settings.json.
    return schemas;
}

CompilerInfo PluginManager::describeCompiler(const QString& path,
                                             const QString& family) const
{
    for (ToolchainProvider* provider : toolchainProviders_) {
        if (provider == nullptr) {
            continue;
        }
        const CompilerInfo info = provider->describeCompiler(path, family);
        if (!info.isEmpty()) {
            return info;
        }
    }
    return {};
}

bool PluginManager::hasPermission(const QString& pluginName,
                                  const QString& permission) const
{
    if (pluginName.isEmpty() || permission.isEmpty()) {
        return false;
    }
    for (const Loaded& entry : loaded_) {
        const QString stem = QFileInfo(entry.path).completeBaseName();
        const bool matches = entry.name.compare(pluginName, Qt::CaseInsensitive) == 0
                             || stem.compare(pluginName, Qt::CaseInsensitive) == 0;
        if (!matches) {
            continue;
        }
        for (const QString& declared : entry.permissions) {
            if (declared.compare(permission, Qt::CaseInsensitive) == 0) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace LightCpp::Plugin
