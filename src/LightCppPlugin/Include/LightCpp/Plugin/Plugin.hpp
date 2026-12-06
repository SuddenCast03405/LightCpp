// Plugin — the base interface every LightC++ plugin implements, and the
// IdeServices the IDE hands back to it at initialize time.
//
// C++ plugins are loaded once at start-up with QPluginLoader and stay loaded
// until the IDE exits — there is deliberately no hot reload. A plugin's
// initialize() receives the services object; everything it can do to the IDE
// goes through it, so the surface a plugin can touch is exactly what
// IdeServices declares.

#pragma once

#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QMap>
#include <QString>
#include <QStringList>
#include <functional>

#include "LightCpp/Plugin/PluginTypes.hpp"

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

    // ---------------------------------------------------------------------
    // Everything below is the wider IDE surface. Each member keeps a default
    // no-op/empty answer so a host (or a test stub) that does not implement a
    // capability still compiles: a plugin should feature-detect with a query
    // such as eventNames() before relying on a newer entry point.
    //
    // Names follow the IDE's two id spaces:
    //   * actions / menus are addressed by objectName (the same ids
    //     actionIds() / menuIds() return), and
    //   * widgets are addressed by objectName as well.
    // A plugin-created element gets an id returned by the add* method; pass
    // that id back to the matching setter.
    // ---------------------------------------------------------------------

    // --- status line -------------------------------------------------------
    /// Show `text` in the window's status bar for `timeoutMs` milliseconds.
    /// A non-positive timeout leaves the message up until something else
    /// replaces it.
    virtual void showStatusMessage(const QString& text, int timeoutMs)
    {
        (void)text;
        (void)timeoutMs;
    }

    // --- widget / action text ---------------------------------------------
    /// Every named widget in the main window (objectName).
    [[nodiscard]] virtual QStringList widgetIds() const { return {}; }
    /// The primary text of the named widget: a label's text, a button's
    /// label, a group box's title, a tab's label, and so on. Empty when the
    /// id is unknown.
    [[nodiscard]] virtual QString widgetText(const QString& id) const
    {
        (void)id;
        return {};
    }
    /// Set the primary text of the named widget. Returns false when no
    /// widget carries that id.
    virtual bool setWidgetText(const QString& id, const QString& text)
    {
        (void)id;
        (void)text;
        return false;
    }
    /// Translate every visible text in the main window (and in dialogs the
    /// IDE opens later) that exactly matches a key in `translations`. This is
    /// the language-pack entry point: a pack submits one map and the IDE
    /// applies it to labels, buttons, group boxes, menus, menu items, tab
    /// labels, combo entries and table headers. Unknown keys are ignored.
    /// The map is remembered under `pluginName` and undone when that plugin
    /// calls removePluginUi().
    virtual void setWidgetTexts(const QString& pluginName,
                                const QMap<QString, QString>& translations)
    {
        (void)pluginName;
        (void)translations;
    }
    virtual bool setActionVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
        return false;
    }
    virtual bool setActionEnabled(const QString& id, bool enabled)
    {
        (void)id;
        (void)enabled;
        return false;
    }
    /// Set an action's keyboard shortcut; an empty `shortcut` removes it.
    virtual bool setActionShortcut(const QString& id, const QString& shortcut)
    {
        (void)id;
        (void)shortcut;
        return false;
    }
    virtual bool setMenuVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
        return false;
    }

    // --- structural UI -----------------------------------------------------
    /// Create a menu. An empty `parentMenuId` makes it a top-level menu
    /// (inserted before Help); otherwise it becomes a submenu of that menu.
    /// Returns the new menu's objectName, or empty on failure. Every menu a
    /// plugin creates is removed by removePluginUi(pluginName).
    virtual QString addMenu(const QString& pluginName, const QString& parentMenuId,
                            const QString& title)
    {
        (void)pluginName;
        (void)parentMenuId;
        (void)title;
        return {};
    }
    /// Add one command entry to `menuId`. `id` must be unique within the
    /// plugin. Returns false when the menu does not exist.
    virtual bool addMenuItem(const QString& pluginName, const QString& menuId,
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
    /// Add a button to the main toolbar. `iconName` is a theme icon name
    /// (QIcon::fromTheme); empty means a text-only button.
    virtual bool addToolBarAction(const QString& pluginName, const QString& id,
                                  const QString& label, const QString& iconName,
                                  std::function<void()> callback)
    {
        (void)pluginName;
        (void)id;
        (void)label;
        (void)iconName;
        (void)callback;
        return false;
    }
    /// Add a page to the left activity bar. The IDE takes ownership of
    /// `content` (it must be parentless); a null `content` creates an empty
    /// page that the plugin can fill through the other APIs. Returns false
    /// when the host cannot host plugin pages.
    virtual bool addSidePanel(const QString& pluginName, const QString& id,
                              const QString& title, QWidget* content)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        (void)content;
        return false;
    }
    /// Add a read-only text page to the activity bar, for plugins that have
    /// no widgets of their own (the Lua host). Returns the page id to pass to
    /// setTextPanelText(), or empty on failure.
    virtual QString addTextPanel(const QString& pluginName, const QString& id,
                                 const QString& title, const QString& text)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        (void)text;
        return {};
    }
    virtual bool setTextPanelText(const QString& panelId, const QString& text)
    {
        (void)panelId;
        (void)text;
        return false;
    }
    /// Add a widget to the status bar. The IDE takes ownership of `widget`.
    /// `permanent` keeps it on the right, next to the cursor position.
    virtual bool addStatusBarWidget(const QString& pluginName, const QString& id,
                                    QWidget* widget, bool permanent)
    {
        (void)pluginName;
        (void)id;
        (void)widget;
        (void)permanent;
        return false;
    }
    /// Create an output channel and return its id, or empty on failure.
    virtual QString addOutputChannel(const QString& pluginName,
                                     const QString& id, const QString& title)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        return {};
    }
    virtual bool appendOutput(const QString& channelId, const QString& text)
    {
        (void)channelId;
        (void)text;
        return false;
    }
    virtual bool showOutputChannel(const QString& channelId)
    {
        (void)channelId;
        return false;
    }
    /// Add a command to the editor's context menu. It is enabled for every
    /// editor tab and runs against whichever tab was right-clicked.
    virtual bool addEditorContextAction(const QString& pluginName,
                                        const QString& id,
                                        const QString& label,
                                        std::function<void()> callback)
    {
        (void)pluginName;
        (void)id;
        (void)label;
        (void)callback;
        return false;
    }
    /// Remove every menu, menu entry, toolbar button, side page, status
    /// widget and context-menu entry the plugin created; clear and retitle
    /// its output channels. A plugin that unloads at run time (Lua) must
    /// call this.
    virtual void removePluginUi(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- panels / layout ---------------------------------------------------
    /// Every addressable panel: the activity bar itself, the explorer, the
    /// output area, the editor area and each side page (see panelIds()).
    [[nodiscard]] virtual QStringList panelIds() const { return {}; }
    [[nodiscard]] virtual bool panelVisible(const QString& id) const
    {
        (void)id;
        return false;
    }
    /// Show or hide a panel. Hiding the activity bar also hides whatever it
    /// currently shows. Returns false for an unknown id.
    virtual bool setPanelVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
        return false;
    }
    /// Bring a panel to the front: a side page becomes the active activity
    /// tab, the output area switches to it, and an editor tab is focused.
    virtual bool showPanel(const QString& id)
    {
        (void)id;
        return false;
    }
    /// The panel's current width/height in pixels (0 when it has none).
    [[nodiscard]] virtual int panelSize(const QString& id) const
    {
        (void)id;
        return 0;
    }
    /// Resize a panel inside its splitter. Values are clamped by the
    /// splitter's own minimum sizes. Returns false when the panel is not in
    /// a splitter.
    virtual bool setPanelSize(const QString& id, int size)
    {
        (void)id;
        (void)size;
        return false;
    }

    // --- editor depth ------------------------------------------------------
    [[nodiscard]] virtual QString editorSelection() const { return {}; }
    /// Caret position, both 0-based. -1 when no editor is active.
    [[nodiscard]] virtual int cursorLine() const { return -1; }
    [[nodiscard]] virtual int cursorColumn() const { return -1; }
    virtual void setCursorPosition(int line, int column)
    {
        (void)line;
        (void)column;
    }
    /// Replace the selection with `text`; with no selection, insert at the
    /// caret.
    virtual void replaceSelection(const QString& text) { (void)text; }
    [[nodiscard]] virtual int editorLineCount() const { return 0; }
    [[nodiscard]] virtual QString editorLineText(int line) const
    {
        (void)line;
        return {};
    }
    /// Replace one whole line (0-based). Returns false when the line is out
    /// of range.
    virtual bool setEditorLineText(int line, const QString& text)
    {
        (void)line;
        (void)text;
        return false;
    }
    /// Open `path` in a tab, focusing it when it is already open. Returns
    /// false when the file cannot be read.
    virtual bool openFile(const QString& path)
    {
        (void)path;
        return false;
    }
    virtual bool saveActiveEditor() { return false; }
    /// Close the active tab. Returns false when the close was cancelled (an
    /// unsaved-buffer prompt) or no editor is active.
    virtual bool closeActiveEditor() { return false; }
    [[nodiscard]] virtual QStringList openEditorPaths() const { return {}; }
    [[nodiscard]] virtual int activeTabIndex() const { return -1; }
    virtual bool setActiveTabIndex(int index)
    {
        (void)index;
        return false;
    }
    /// Apply a font to every open editor and to tabs opened later.
    virtual void setEditorFont(const QString& family, int pointSize)
    {
        (void)family;
        (void)pointSize;
    }
    /// Recolour the editor chrome. Recognised keys:
    ///   background, foreground, selection, currentLine,
    ///   lineNumberBackground, lineNumberText, gutterBorder.
    /// Unknown keys are ignored; a later call replaces only the keys it
    /// names. Token colours belong to the syntax-highlighting plugin.
    virtual void setEditorTheme(const QMap<QString, QString>& colors)
    {
        (void)colors;
    }
    virtual void setSyntaxHighlightingEnabled(bool enabled)
    {
        (void)enabled;
    }

    // --- project / build / run / debug ------------------------------------
    [[nodiscard]] virtual QString projectPath() const { return {}; }
    [[nodiscard]] virtual QString projectRoot() const { return {}; }
    [[nodiscard]] virtual QString projectName() const { return {}; }
    virtual bool openProject(const QString& path)
    {
        (void)path;
        return false;
    }
    virtual void closeProject() {}
    /// True when a build was started (the build itself is asynchronous).
    virtual bool buildProject() { return false; }
    /// True when a runnable target exists and the run was started.
    virtual bool runProject() { return false; }
    virtual bool buildActiveFile() { return false; }
    virtual bool runActiveFile() { return false; }
    virtual bool stopProgram() { return false; }
    virtual bool startDebugging() { return false; }
    virtual bool stopDebugging() { return false; }
    virtual bool toggleBreakpoint() { return false; }
    /// The active build configuration's display name (empty when none).
    [[nodiscard]] virtual QString currentBuildConfiguration() const { return {}; }
    [[nodiscard]] virtual QStringList buildConfigurations() const { return {}; }
    virtual bool setBuildConfiguration(const QString& name)
    {
        (void)name;
        return false;
    }

    // --- settings ----------------------------------------------------------
    /// Every addressable leaf in the resolved settings documents:
    /// preferences keys are bare ("files.encoding.default"), and the other
    /// documents use a prefix ("defaults.defaultKitId", "kits[0].name",
    /// "toolchains[0].compilers.g++"). Array positions use [N]; values are
    /// read from the fully-resolved view, so built-in defaults are included.
    [[nodiscard]] virtual QStringList settingKeys() const { return {}; }
    /// Read one setting as text. Numbers, booleans and strings use their JSON
    /// spelling; lists/objects are returned as compact JSON; an absent key
    /// yields an empty string.
    [[nodiscard]] virtual QString setting(const QString& key) const
    {
        (void)key;
        return {};
    }
    /// Write one setting into the base layer and reload the settings.
    /// `value` is parsed as JSON when it is valid JSON (numbers, booleans,
    /// null, lists, objects), otherwise stored as a string. The keys and
    /// array positions follow settingKeys(). Returns false when the path is
    /// malformed, a container does not exist, or the write fails.
    virtual bool setSetting(const QString& key, const QString& value)
    {
        (void)key;
        (void)value;
        return false;
    }

    // --- dialogs / start page ---------------------------------------------
    /// Show a small informational dialog. The host owns the wording of the
    /// OK button; `title` and `text` are shown verbatim.
    virtual void showMessageDialog(const QString& title, const QString& text)
    {
        (void)title;
        (void)text;
    }
    /// Open (or focus) the start page tab. Returns false when the host has
    /// no start page.
    virtual bool showStartupPage() { return false; }
    [[nodiscard]] virtual bool startupPageVisible() const { return false; }
    /// A line of text shown on the start page above the recent list. An
    /// empty string clears it. The text survives closing and reopening the
    /// page; removePluginUi(pluginName) clears what the plugin set.
    virtual void setStartupMessage(const QString& pluginName,
                                   const QString& text)
    {
        (void)pluginName;
        (void)text;
    }
    /// Add a button to the start page's plugin row. It is applied to the
    /// current page immediately and to every page opened later.
    virtual bool addStartupAction(const QString& pluginName, const QString& id,
                                  const QString& label,
                                  std::function<void()> callback)
    {
        (void)pluginName;
        (void)id;
        (void)label;
        (void)callback;
        return false;
    }

    // --- events ------------------------------------------------------------
    [[nodiscard]] virtual QStringList eventNames() const
    {
        return ideEventNames();
    }
    /// Subscribe `pluginName` to `eventName`. The callback runs on the GUI
    /// thread for every matching IDE event until removePluginEvents() or the
    /// plugin shuts down.
    virtual void addEventListener(const QString& pluginName,
                                  const QString& eventName,
                                  IdeEventCallback callback)
    {
        (void)pluginName;
        (void)eventName;
        (void)callback;
    }
    /// Drop every subscription registered under `pluginName`.
    virtual void removePluginEvents(const QString& pluginName)
    {
        (void)pluginName;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")
