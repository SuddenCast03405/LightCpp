// Plugin — the base interface every LightC++ plugin implements, and the
// IdeServices the IDE hands back to it at initialize time.
//
// C++ plugins are loaded once at start-up with QPluginLoader and stay loaded
// until the IDE exits — there is deliberately no hot reload. A plugin's
// initialize() receives the services object; everything it can do to the IDE
// goes through it, so the surface a plugin can touch is exactly what
// IdeServices declares.

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>
#include <functional>

#include "LightCpp/Plugin/UiExtension.hpp"

class QAction;
class QWidget;

namespace LightCpp::Plugin {

class IdeServices;

class Plugin {
public:
    virtual ~Plugin() = default;

    /// Human-readable plugin name, shown in the Plugins output channel.
    [[nodiscard]] virtual QString name() const = 0;
    [[nodiscard]] virtual QString version() const = 0;
    /// Publisher shown as a tag in the plugin management panel. C++ plugins
    /// get it from their metadata.json ("publisher"); Lua scripts from
    /// plugin.publisher. Empty means "no publisher declared".
    [[nodiscard]] virtual QString publisher() const { return {}; }

    /// Called once, right after loading, before the main window is shown.
    /// Return false to refuse loading (the reason is returned as an error
    /// string to the host).
    virtual bool initialize(IdeServices* services) = 0;

    /// Called once when the IDE shuts down, while the window and its widgets
    /// are still alive. After this the plugin must not call services again.
    virtual void shutdown() = 0;
};

/// The IDE's face towards plugins. Implemented by MainWindow; every method
/// here is a whitelisted capability — plugins can do exactly this and
/// nothing else. The interface grows with the IDE; new capabilities are
/// added here, never by reaching into the window's internals.
class IdeServices {
public:
    virtual ~IdeServices() = default;

    // --- logging -----------------------------------------------------------
    /// Append a line to the Plugins output channel.
    virtual void log(const QString& message) = 0;

    // --- the active editor ---------------------------------------------------
    /// Path of the file in the active tab, or empty for an untitled buffer.
    [[nodiscard]] virtual QString activeEditorPath() const = 0;
    /// The active editor's whole text.
    [[nodiscard]] virtual QString editorText() const = 0;
    /// Replace the active editor's whole text (marks the buffer modified).
    virtual void setEditorText(const QString& text) = 0;
    /// Insert text at the caret without moving it.
    virtual void insertAtCursor(const QString& text) = 0;
    /// Jump the active editor's cursor to `line` (0-based).
    virtual void gotoLine(int line) = 0;

    // --- UI customization ----------------------------------------------------
    /// Every action's objectName (the ids the setters below accept).
    [[nodiscard]] virtual QStringList actionIds() const = 0;
    [[nodiscard]] virtual QString actionText(const QString& id) const = 0;
    /// Set an action's visible text (menus and toolbar update immediately).
    virtual void setActionText(const QString& id, const QString& text) = 0;
    /// Every top-level and nested menu's objectName.
    [[nodiscard]] virtual QStringList menuIds() const = 0;
    [[nodiscard]] virtual QString menuTitle(const QString& id) const = 0;
    virtual void setMenuTitle(const QString& id, const QString& title) = 0;

    // --- commands ------------------------------------------------------------
    /// Register a command: an entry under the Plugins menu that calls
    /// `callback` when triggered. An empty `shortcut` registers it without a
    /// keybinding. The id must be unique per plugin.
    virtual void registerCommand(const QString& pluginName, const QString& id,
                                 const QString& label, const QString& shortcut,
                                 std::function<void()> callback) = 0;
    /// Remove every command previously registered under `pluginName`.
    /// A plugin that fails to load or to initialize must call this: its
    /// callbacks point into memory that is about to be freed, and a menu
    /// entry that survives would crash the IDE when clicked. The default
    /// does nothing, so simple hosts and test stubs stay unaffected.
    virtual void removePluginCommands(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- widget-level UI extension points -------------------------------------
    //
    // Each registration keeps a raw pointer owned by the plugin. The host
    // picks the highest-priority provider when it builds the corresponding
    // UI, and removePluginUiExtensions() drops everything registered under a
    // plugin name (used when a Lua plugin is hot-unloaded). Defaults are
    // no-ops so the many test stubs stay source-compatible.

    virtual void registerStartupPageProvider(const QString& pluginName,
                                             StartupPageProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void registerEditorProvider(const QString& pluginName,
                                        EditorProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void registerFileDialogProvider(const QString& pluginName,
                                            FileDialogProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void registerProjectTemplateProvider(
        const QString& pluginName, ProjectTemplateProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void registerSettingsPageProvider(const QString& pluginName,
                                              SettingsPageProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void registerSideBarProvider(const QString& pluginName,
                                         SideBarProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void registerTitleBarProvider(const QString& pluginName,
                                          TitleBarProvider* provider)
    {
        (void)pluginName;
        (void)provider;
    }
    /// Drop every UI provider registered under `pluginName`.
    virtual void removePluginUiExtensions(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- menu bar contributions ---------------------------------------------
    /// Add a top-level menu named `id`, before `beforeMenuId` (or at the end
    /// when that is empty/unknown). Returns the menu id, or empty on failure.
    virtual QString addMenu(const QString& pluginName, const QString& id,
                            const QString& title,
                            const QString& beforeMenuId = QString())
    {
        (void)pluginName;
        (void)id;
        (void)title;
        (void)beforeMenuId;
        return {};
    }
    /// Remove a menu previously added by a plugin. Built-in menus are refused
    /// (use setMenuVisible to hide one).
    virtual bool removeMenu(const QString& id)
    {
        (void)id;
        return false;
    }
    virtual bool setMenuVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
        return false;
    }
    /// Add a command to any menu, built-in or plugin-created.
    virtual bool addMenuAction(const QString& pluginName, const QString& menuId,
                               const QString& id, const QString& label,
                               const QString& shortcut,
                               std::function<void()> callback)
    {
        (void)pluginName;
        (void)menuId;
        (void)id;
        (void)label;
        (void)shortcut;
        (void)callback;
        return false;
    }
    virtual bool removeMenuAction(const QString& id)
    {
        (void)id;
        return false;
    }

    // --- window / title bar ---------------------------------------------------
    /// Replace the visible title text (the project/file suffix rule still
    /// applies inside the IDE). Empty restores the IDE-generated title.
    virtual void setTitleText(const QString& text) { (void)text; }
    /// Replace the native title bar with a plugin widget; nullptr restores it.
    virtual void setTitleBarWidget(const QString& pluginName, QWidget* widget)
    {
        (void)pluginName;
        (void)widget;
    }
    virtual void setTitleBarVisible(bool visible) { (void)visible; }

    // --- settings -------------------------------------------------------------
    /// Read one preference through a dot path, e.g. "files.autoSave".
    /// Returns an undefined value when the key does not exist.
    [[nodiscard]] virtual QJsonValue settingValue(const QString& keyPath) const
    {
        (void)keyPath;
        return {};
    }
    /// Write one preference through a dot path into the base preferences
    /// layer and reload the settings. Returns false when the document cannot
    /// be written.
    virtual bool writeSetting(const QString& keyPath, const QJsonValue& value)
    {
        (void)keyPath;
        (void)value;
        return false;
    }
    /// The merged preferences document (read-only snapshot).
    [[nodiscard]] virtual QJsonObject settingsSnapshot() const { return {}; }

    // --- files -----------------------------------------------------------------
    /// Read a whole file. Returns an empty array and fills `error` on failure.
    virtual QByteArray readFile(const QString& path, QString* error) const
    {
        (void)path;
        if (error != nullptr) {
            *error = QStringLiteral("file access is not available");
        }
        return {};
    }
    /// Write a whole file. When `createDirectories` is true the parent
    /// directory chain is created first. Returns false and fills `error` on
    /// failure.
    virtual bool writeFile(const QString& path, const QByteArray& data,
                           bool createDirectories, QString* error)
    {
        (void)path;
        (void)data;
        (void)createDirectories;
        if (error != nullptr) {
            *error = QStringLiteral("file access is not available");
        }
        return false;
    }
    /// Download `url` into `destination` asynchronously. `finished` is called
    /// on the UI thread with success and, on failure, a message. Returns false
    /// when the request could not be started at all.
    virtual bool downloadFile(
        const QString& url, const QString& destination,
        std::function<void(bool success, const QString& error)> finished)
    {
        (void)url;
        (void)destination;
        if (finished) {
            finished(false, QStringLiteral("download is not available"));
        }
        return false;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")
