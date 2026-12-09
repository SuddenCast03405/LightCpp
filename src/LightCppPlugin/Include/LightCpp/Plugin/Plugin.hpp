// Plugin — the base interface every LightC++ plugin implements, and the
// IdeServices the IDE hands back to it at initialize time.
//
// C++ plugins are loaded once at start-up with QPluginLoader and stay loaded
// until the IDE exits — there is deliberately no hot reload. A plugin's
// initialize() receives the services object; everything it can do to the IDE
// goes through it, so the surface a plugin can touch is exactly what
// IdeServices declares.

#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>
#include <functional>

// The IDE's own widgets stay behind forward declarations: this framework
// links Qt Core only, and a plugin that never touches the UI must not be
// forced to pull in Qt Widgets through this header.
class QAction;
class QMenuBar;
class QWidget;

namespace LightCpp::Plugin {

class IdeServices;

/// Which native file dialog a plugin's replacement is asked to stand in for.
enum class FileDialogKind {
    OpenFile,    ///< one file
    OpenFiles,   ///< several files
    SaveFile,    ///< a save path ("Save" on an untitled buffer, "Save As")
    Directory,   ///< a folder picker (Open Folder, project templates)
};

/// A place a plugin can add a panel to. Left is the activity bar's stack;
/// Right and Bottom are the extra strips beside/under the editor area.
enum class SideBarLocation { Left, Right, Bottom };

/// One "Create Project" entry a plugin contributes.
///
/// The dialog collects a target directory from the user; `create` fills it
/// with the template's files and returns false (after reporting through
/// IdeServices::log) when it could not.
struct ProjectTemplate {
    QString id;           ///< unique per plugin
    QString label;        ///< menu text, e.g. "Empty CMake Project"
    QString description;  ///< one line shown as the action's tooltip
    /// Files the template creates, as file-dialog filters ("CMakeLists.txt");
    /// informational, so the host can describe the result.
    QStringList filePatterns;
    std::function<bool(const QString& targetDirectory)> create;
};

/// One settings page a plugin contributes.
///
/// `replaces` names a built-in page id ("general", "toolchains", "kits") to
/// substitute it; empty appends a new page. The factory is called each time
/// the settings dialog opens, so the page reflects the settings current at
/// that moment.
struct SettingsPageSpec {
    QString id;        ///< unique per plugin
    QString title;     ///< navigation label
    QString replaces;  ///< built-in page id to replace, or empty
    std::function<QWidget*()> create;
};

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

    // --- start page ----------------------------------------------------------
    /// Install a factory that builds the start page, replacing the built-in
    /// one. The host owns the returned widget and deletes it with the tab.
    /// Passing a null factory clears this plugin's page again.
    virtual void setStartupPageFactory(const QString& pluginName,
                                       std::function<QWidget*()> factory)
    {
        (void)pluginName;
        (void)factory;
    }
    virtual void clearStartupPageFactory(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- editor area ---------------------------------------------------------
    /// Provide the widget that edits files matching `pattern` (a wildcard,
    /// e.g. "*.md", or "*" for every file). The factory receives the absolute
    /// path (empty for an untitled buffer) and the file's text, and returns
    /// nullptr to decline so the next factory, and finally the built-in
    /// code editor, can take it. The host owns the returned widget.
    virtual void registerEditorFactory(
        const QString& pluginName, const QString& pattern,
        std::function<QWidget*(const QString& path, const QString& text)>
            factory)
    {
        (void)pluginName;
        (void)pattern;
        (void)factory;
    }
    virtual void removeEditorFactories(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- file dialogs --------------------------------------------------------
    /// Replace the native dialogs the IDE opens for Open / Open Folder /
    /// Save / Save As. The callback receives the dialog kind, title, start
    /// directory and filter, and returns the chosen paths (empty on cancel).
    /// A null callback clears the replacement.
    virtual void setFileDialogProvider(
        const QString& pluginName,
        std::function<QStringList(FileDialogKind kind, const QString& title,
                                  const QString& directory,
                                  const QString& filter)>
            provider)
    {
        (void)pluginName;
        (void)provider;
    }
    virtual void clearFileDialogProvider(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- "create project" entries -------------------------------------------
    /// Add an entry to File > New Project. Registering the same id again
    /// replaces the entry.
    virtual void registerProjectTemplate(const QString& pluginName,
                                         const ProjectTemplate& projectTemplate)
    {
        (void)pluginName;
        (void)projectTemplate;
    }
    virtual void removeProjectTemplates(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- settings pages ------------------------------------------------------
    /// Add (or replace, see SettingsPageSpec::replaces) a page in the settings
    /// dialog. The factory runs whenever the dialog opens.
    virtual void registerSettingsPage(const QString& pluginName,
                                      const SettingsPageSpec& page)
    {
        (void)pluginName;
        (void)page;
    }
    virtual void removeSettingsPages(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- settings values -----------------------------------------------------
    /// The settings document for `scope` ("base", "overlay" or "merged") as
    /// one JSON object keyed by document ("defaults", "preferences",
    /// "toolchains", "kits"). Empty when the scope is unknown.
    [[nodiscard]] virtual QJsonObject settingsSnapshot(const QString& scope) const
    {
        (void)scope;
        return {};
    }
    /// Change one existing setting. `document` is "defaults" or
    /// "preferences"; `keyPath` is dotted ("general.showStartupPage"). For
    /// "toolchains" / "kits" the first path segment is the entry id. Returns
    /// true once the file is written and the settings were re-read.
    virtual bool setSetting(const QString& scope, const QString& document,
                            const QString& keyPath, const QJsonValue& value)
    {
        (void)scope;
        (void)document;
        (void)keyPath;
        (void)value;
        return false;
    }

    // --- files ---------------------------------------------------------------
    /// Create `path` with `content`. Refuses to overwrite unless
    /// `overwrite` is true. Creates missing parent directories.
    virtual bool createFile(const QString& path, const QString& content,
                            bool overwrite = false)
    {
        (void)path;
        (void)content;
        (void)overwrite;
        return false;
    }
    /// Replace the contents of an existing file ("change a file"). Returns
    /// false when the file does not exist or cannot be written.
    virtual bool writeFile(const QString& path, const QString& content)
    {
        (void)path;
        (void)content;
        return false;
    }
    /// Read a file's bytes as UTF-8; empty on failure.
    [[nodiscard]] virtual QString readFile(const QString& path) const
    {
        (void)path;
        return {};
    }
    /// Download `url` to `targetPath` (http/https/file). Returns false on
    /// any failure.
    virtual bool downloadFile(const QString& url, const QString& targetPath)
    {
        (void)url;
        (void)targetPath;
        return false;
    }

    // --- window chrome -------------------------------------------------------
    /// Replace the window title until restoreWindowTitle() is called (or a
    /// plugin clears it by passing an empty string).
    virtual void setWindowTitleOverride(const QString& title)
    {
        (void)title;
    }
    virtual void restoreWindowTitle() {}

    /// The live menu bar, so a plugin can add/replace menus and actions.
    /// nullptr in hosts without a menu bar.
    virtual QMenuBar* menuBarHandle() { return nullptr; }
    /// Insert `action` into the menu whose objectName is `menuId`, before
    /// the action whose objectName is `beforeActionId` (empty: append).
    virtual bool insertMenuAction(const QString& menuId, QAction* action,
                                  const QString& beforeActionId = {})
    {
        (void)menuId;
        (void)action;
        (void)beforeActionId;
        return false;
    }
    virtual bool removeMenuAction(QAction* action)
    {
        (void)action;
        return false;
    }
    /// Install `bar` as the window's menu bar, taking ownership; nullptr
    /// restores the IDE's own menu bar.
    virtual void replaceMenuBar(QMenuBar* bar) { (void)bar; }
    /// Install `widget` as a full-width row above the toolbar, i.e. a
    /// replacement title bar. nullptr removes it.
    virtual void setTitleBarWidget(QWidget* widget) { (void)widget; }

    // --- side bars -----------------------------------------------------------
    /// Add `widget` as a panel on one of the three side bars. `iconName` is a
    /// theme icon name used by the left activity bar (empty means the title's
    /// first letter). The host owns `widget`.
    virtual void addSideBarPanel(SideBarLocation location,
                                 const QString& pluginName, const QString& id,
                                 const QString& title, const QString& iconName,
                                 QWidget* widget)
    {
        (void)location;
        (void)pluginName;
        (void)id;
        (void)title;
        (void)iconName;
        (void)widget;
    }
    virtual void removeSideBarPanel(SideBarLocation location,
                                    const QString& id)
    {
        (void)location;
        (void)id;
    }
    /// Show/hide the whole strip. An empty strip stays hidden on its own.
    virtual void setSideBarVisible(SideBarLocation location, bool visible)
    {
        (void)location;
        (void)visible;
    }
    /// Replace a side bar's entire content with `widget` (nullptr restores
    /// the IDE's own panels). The host owns `widget`.
    virtual void replaceSideBar(SideBarLocation location, QWidget* widget)
    {
        (void)location;
        (void)widget;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")
