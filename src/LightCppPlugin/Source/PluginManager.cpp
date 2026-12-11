#include "LightCpp/Plugin/PluginManager.hpp"

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManifest.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include <QDir>
#include <QJsonObject>
#include <QLibrary>
#include <QFileInfo>
#include <QPluginLoader>
#include <QSet>

namespace LightCpp::Plugin {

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
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase);
    QList<QFileInfo> files;
    for (const QFileInfo& entry : entries) {
        if (QLibrary::isLibrary(entry.filePath())) {
            files.append(entry);
        }
    }
    if (files.isEmpty()) {
        return errors_;
    }

    // Read the manifest of every file that is allowed to load, then load
    // dependency-first. Reading a manifest does not run plugin code, so a
    // dependency that is itself broken is still recognised as "present but
    // unusable" rather than silently treated as absent.
    struct Pending {
        QFileInfo file;
        PluginManifest manifest;
        bool started = false;
    };
    QList<Pending> pending;
    QSet<QString> providedIds;
    for (const QString& id : coreProvidedIds) {
        providedIds.insert(id);
    }
    for (const QFileInfo& entry : files) {
        // The disable list holds paths relative to the plugins directory;
        // shared plugins sit directly in it, so the relative path is the
        // file name.
        if (disabledRelativePaths.contains(entry.fileName(),
                                           Qt::CaseInsensitive)) {
            continue;
        }
        PluginManifest manifest = readPluginManifest(entry.filePath());
        pending.append(Pending{entry, manifest, false});
        // A dependency can name the plugin id or one of its capabilities
        // (qt-cpp depends on the capability cpp-base, which CppSupport
        // provides).
        providedIds.insert(manifest.id);
        for (const QString& capability : manifest.capabilities) {
            providedIds.insert(capability);
        }
    }

    // A dependency id no file provides and the IDE does not implement can
    // never be satisfied; it is reported up front instead of letting the
    // pass loop run out of progress without saying why.
    const auto neverSatisfiable = [&](const Pending& entry) {
        QStringList missing;
        for (const QString& dependency : entry.manifest.dependencies) {
            if (!providedIds.contains(dependency)) {
                missing.append(dependency);
            }
        }
        return missing;
    };

    QSet<QString> loadedIds;
    for (const QString& id : coreProvidedIds) {
        loadedIds.insert(id);
    }
    bool progress = true;
    while (progress) {
        progress = false;
        for (Pending& entry : pending) {
            if (entry.started) {
                continue;
            }
            // Permanently unsatisfiable entries are reported by the tail
            // loop; skipping them here keeps one bad plugin from stalling
            // everything that does not depend on it.
            if (!neverSatisfiable(entry).isEmpty()) {
                continue;
            }
            bool ready = true;
            for (const QString& dependency : entry.manifest.dependencies) {
                if (!loadedIds.contains(dependency)) {
                    ready = false;
                    break;
                }
            }
            if (!ready) {
                continue;
            }
            entry.started = true;
            progress = true;

            const QString file = entry.file.fileName();
            const QString path = entry.file.filePath();
            auto loader = std::make_unique<QPluginLoader>(path);

            // What reaches this branch is a file that is not a plugin at all,
            // or one whose dependencies are missing. (The Qt build and the
            // plugin's IID are checked by Qt itself: an IID mismatch never
            // produces a Plugin* and falls out of the qobject_cast below.)
            if (!loader->load()) {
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
                errors_.append(QStringLiteral(
                                   "%1: not a LightC++ plugin (missing "
                                   "org.lightcpp.Plugin/1.0 interface)")
                                   .arg(file));
                continue;
            }

            Loaded record;
            record.path = path;
            record.id = entry.manifest.id;
            record.name = plugin->name();
            record.version = plugin->version();
            record.kind = Loaded::Kind::Cpp;
            record.capabilities = entry.manifest.capabilities;
            record.dependencies = entry.manifest.dependencies;
            // Publisher comes straight from the plugin's metadata.json.
            record.publisher =
                loader->metaData()
                    .value(QStringLiteral("MetaData"))
                    .toObject()
                    .value(QStringLiteral("publisher"))
                    .toString();

            if (auto* backend = qobject_cast<ProjectBackend*>(instance);
                backend != nullptr) {
                backends_.append(backend);
                record.hasBackend = true;
            }

            if (!plugin->initialize(services_)) {
                errors_.append(
                    QStringLiteral("%1: initialize() failed").arg(file));
                if (record.hasBackend) {
                    backends_.removeLast();
                }
                // Anything the plugin registered before refusing would
                // outlive it: a menu entry whose callback points into the
                // plugin's code. It cannot clean up after returning false,
                // so the host does.
                removeCommandsFor(plugin->name());
                continue;
            }

            sharedEntries_.push_back(SharedEntry{std::move(loader), plugin});
            loaded_.append(record);
            loadedIds.insert(record.id);
            for (const QString& capability : record.capabilities) {
                loadedIds.insert(capability);
            }
        }
    }

    // Whatever never started: a dependency nothing provides, a dependency
    // that was refused, or a cycle. Naming the culprit beats a bare "not
    // loaded" — this is the answer to "why did my plugin silently vanish?".
    for (const Pending& entry : pending) {
        if (entry.started) {
            continue;
        }
        QStringList missing = neverSatisfiable(entry);
        if (missing.isEmpty()) {
            for (const QString& dependency : entry.manifest.dependencies) {
                if (!loadedIds.contains(dependency)) {
                    missing.append(dependency);
                }
            }
        }
        errors_.append(
            missing.isEmpty()
                ? QStringLiteral("%1: dependency cycle, not loaded")
                      .arg(entry.file.fileName())
                : QStringLiteral("%1: requires %2, which is disabled, missing "
                                 "or failed to load — not loaded")
                      .arg(entry.file.fileName(),
                           missing.join(QStringLiteral(", "))));
    }
    return errors_;
}


void PluginManager::registerPlugin(std::unique_ptr<Plugin> plugin,
                                   IdeServices* services,
                                   const QString& source)
{
    services_ = services;
    // The script's own header carries the id/capabilities; without it the
    // file-name fallback keeps the panel's dependency view stable.
    const PluginManifest manifest = readPluginManifest(source);
    Loaded record;
    record.path = source;
    record.id = manifest.id;
    record.name = plugin->name();
    record.version = plugin->version();
    record.kind = Loaded::Kind::Lua;
    record.publisher = plugin->publisher();
    record.capabilities = manifest.capabilities;
    record.dependencies = manifest.dependencies;
    if (!plugin->initialize(services_)) {
        errors_.append(QStringLiteral("%1: initialize() failed").arg(source));
        // Same reason as the shared-library path. The Lua host also cleans up
        // under the script's file name from inside its own initialize(); this
        // second call covers a script whose plugin.name differs from that
        // stem, and removing nothing is a no-op.
        removeCommandsFor(plugin->name());
        return;  // unique_ptr drops the failed plugin here
    }
    // Note: dynamically registered plugins (the Lua host's script adapters)
    // never carry a ProjectBackend — project backends only come from shared
    // libraries, where qobject_cast across the plugin boundary works.
    registeredEntries_.push_back(RegisteredEntry{std::move(plugin), source});
    loaded_.append(record);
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

QList<PluginSettingsSchema> PluginManager::settingsSchemas() const
{
    QList<PluginSettingsSchema> schemas;
    for (const SharedEntry& entry : sharedEntries_) {
        if (entry.plugin == nullptr) {
            continue;
        }
        // Match the load record by path: sharedEntries_ and loaded_ are
        // appended in the same order, but a path lookup cannot drift if one
        // of them ever skips an entry.
        const QString loaderPath =
            QFileInfo(entry.loader->fileName()).absoluteFilePath();
        QString id;
        for (const Loaded& record : loaded_) {
            if (record.kind == Loaded::Kind::Cpp
                && QFileInfo(record.path).absoluteFilePath() == loaderPath) {
                id = record.id;
                break;
            }
        }
        if (id.isEmpty()) {
            continue;
        }
        PluginSettingsSchema schema = entry.plugin->settingsSchema();
        if (schema.isEmpty()) {
            continue;
        }
        schema.pluginId = id;
        if (schema.fileName.isEmpty()) {
            schema.fileName = QStringLiteral("settings.json");
        }
        schemas.append(schema);
    }
    for (const RegisteredEntry& entry : registeredEntries_) {
        if (entry.plugin == nullptr) {
            continue;
        }
        PluginSettingsSchema schema = entry.plugin->settingsSchema();
        if (schema.isEmpty()) {
            continue;
        }
        for (const Loaded& record : loaded_) {
            if (record.kind == Loaded::Kind::Lua && record.path == entry.source) {
                schema.pluginId = record.id;
                break;
            }
        }
        if (schema.pluginId.isEmpty()) {
            continue;
        }
        if (schema.fileName.isEmpty()) {
            schema.fileName = QStringLiteral("settings.json");
        }
        schemas.append(schema);
    }
    return schemas;
}

ProjectBackend* PluginManager::backendFor(const QString& filePath) const
{
    for (ProjectBackend* backend : backends_) {
        if (backend->canOpenProject(filePath)) {
            return backend;
        }
    }
    return nullptr;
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

QObject* PluginManager::instanceForPath(const QString& path) const
{
    const QString absolute = QFileInfo(path).absoluteFilePath();
    for (const SharedEntry& entry : sharedEntries_) {
        if (entry.plugin == nullptr || entry.loader == nullptr) {
            continue;
        }
        if (QFileInfo(entry.loader->fileName()).absoluteFilePath() == absolute) {
            // Plugin is not a QObject; the concrete classes are QObject
            // subclasses, and dynamic_cast crosses that safely.
            return dynamic_cast<QObject*>(entry.plugin);
        }
    }
    for (const RegisteredEntry& entry : registeredEntries_) {
        if (entry.plugin != nullptr && entry.source == path) {
            return dynamic_cast<QObject*>(entry.plugin.get());
        }
    }
    return nullptr;
}

}  // namespace LightCpp::Plugin
