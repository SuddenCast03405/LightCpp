// PluginStorage — the per-plugin folder the IDE hands to every plugin for
// its own configuration and data files.
//
// Why a folder and not the global preferences: a plugin's settings belong to
// the plugin. Keeping them in preferences.json meant (a) the IDE core had to
// know every plugin's keys, (b) disabling a plugin left its settings visible
// in the IDE's settings dialog, and (c) uninstalling a plugin could not offer
// to remove them, because they were indistinguishable from core settings.
//
// Layout (mirrors VSCode's globalStorage):
//
//   <config>/plugins/<plugin-id>/settings.json    declarative settings page
//   <config>/plugins/<plugin-id>/...              anything else the plugin needs
//
// The folder survives disable/close — a plugin that comes back finds its
// configuration untouched. Only an explicit uninstall (with the user's
// consent) removes it.

#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// One plugin's private storage directory.
class PluginStorage {
public:
    PluginStorage() = default;
    /// `root` is the plugins storage root (<config>/plugins), `pluginId` the
    /// manifest id. The constructor does not touch the disk.
    PluginStorage(QString root, QString pluginId);

    /// A file-name-safe directory name for `pluginId`: lowercase ASCII
    /// letters, digits, '-' and '_' survive, everything else becomes '-'.
    /// Ids that are already safe are returned unchanged.
    [[nodiscard]] static QString sanitizeId(const QString& pluginId);

    [[nodiscard]] bool isValid() const noexcept
    {
        return !root_.isEmpty() && !id_.isEmpty();
    }
    [[nodiscard]] QString pluginId() const noexcept { return id_; }
    [[nodiscard]] QString root() const noexcept { return root_; }
    /// <root>/<id> — absolute, no trailing separator.
    [[nodiscard]] QString directory() const;

    /// mkpath() the directory. Returns false and fills `error` when the
    /// path cannot be created (read-only install, permissions).
    bool ensure(QString* error = nullptr) const;

    /// <directory>/<name>. Empty when `name` tries to escape the folder
    /// (absolute paths, "..", separators) — a plugin must not be able to
    /// read or write outside its own storage through this helper.
    [[nodiscard]] QString filePath(const QString& name) const;

    /// Reads a JSON object from `name` inside the folder. A missing file is
    /// not an error: it yields an empty object so callers can treat "never
    /// saved" and "empty" the same way.
    [[nodiscard]] QJsonObject readJson(const QString& name,
                                       QString* error = nullptr) const;
    /// Writes `object` as indented JSON, creating the folder when needed.
    /// The write is atomic (QSaveFile), so a crash cannot leave a truncated
    /// settings file behind.
    bool writeJson(const QString& name, const QJsonObject& object,
                   QString* error = nullptr) const;

    /// Every regular file in the folder, sorted, for the "delete this
    /// plugin's data?" prompt to list what would go.
    [[nodiscard]] QStringList files() const;

    /// Removes the whole folder recursively. Used only when the user
    /// explicitly agreed to delete a plugin's data during uninstall.
    bool removeAll(QString* error = nullptr) const;

private:
    QString root_;
    QString id_;
};

}  // namespace LightCpp::Plugin
