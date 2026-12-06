// Plugin — the base interface every LightC++ plugin implements, and the
// IdeServices the IDE hands back to it at initialize time.
//
// C++ plugins are loaded once at start-up with QPluginLoader and stay loaded
// until the IDE exits — there is deliberately no hot reload. A plugin's
// initialize() receives the services object; everything it can do to the IDE
// goes through it, so the surface a plugin can touch is exactly what
// IdeServices declares.

#pragma once

#include <QColor>
#include <QHash>
#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>
#include <functional>
#include <utility>

class QAction;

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
    /// Set an action's icon from a path relative to the plugin's own
    /// directory (`iconFile` may also be absolute). An empty or unreadable
    /// file clears the icon.
    virtual void setActionIcon(const QString& id, const QString& iconFile)    {
        (void)id;
        (void)iconFile;
    }
    /// Put back the icon the action had before the first plugin replaced it.
    /// The host keeps that snapshot because a QIcon cannot be turned back
    /// into a path: without this, disabling a plugin would strip the theme
    /// icon off every action it had touched, permanently.
    virtual void restoreActionIcon(const QString& id) { (void)id; }
    /// Show or hide an action (and therefore its menu entry / toolbar
    /// button), or a whole menu when `id` names one — a menu's objectName
    /// lives on the QMenu, not on the action that owns it, so both are
    /// resolved here. Hiding is not removing: the id stays addressable, so a
    /// later setActionVisible(id, true) brings the same entry back.
    virtual void setActionVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
    }
    /// Whether an action (or a menu, when `id` names one) is currently
    /// visible. Visibility has no QAction getter that distinguishes "hidden"
    /// from "its window is not shown yet", so the host answers the question
    /// the setters actually need: *is it hidden?*.
    [[nodiscard]] virtual bool actionVisible(const QString& id) const
    {
        (void)id;
        return true;
    }
    /// An action's keybinding in QKeySequence's portable text form
    /// ("Ctrl+S", "F5", "Ctrl+Shift+P"), or empty when it has none.
    [[nodiscard]] virtual QString actionShortcut(const QString& id) const
    {
        (void)id;
        return {};
    }
    /// Rebind an action. An empty `sequence` removes the binding; an
    /// unparsable one is refused and reported, because Qt would otherwise
    /// accept it and silently bind nothing.
    ///
    /// A sequence another action already uses is *not* refused — Qt resolves
    /// an ambiguous shortcut by which widget has focus, and the IDE has no
    /// better answer to give than that. A plugin that wants to be sure it
    /// did not steal a binding should check actionIds() and their shortcuts.
    virtual void setActionShortcut(const QString& id, const QString& sequence)
    {
        (void)id;
        (void)sequence;
    }
    /// An action's tooltip, and the setter for it.
    ///
    /// An empty string does not blank the tooltip: Qt treats an empty one as
    /// "not set" and regenerates it from the action's text and shortcut, so
    /// a plugin that clears a tooltip gets the IDE's own generated tip back
    /// rather than none at all. Read it back to see what the user will see.
    [[nodiscard]] virtual QString actionToolTip(const QString& id) const
    {
        (void)id;
        return {};
    }
    virtual void setActionToolTip(const QString& id, const QString& text)
    {
        (void)id;
        (void)text;
    }

    // --- appearance ---------------------------------------------------------
    /// The syntax colour roles and their current values ("keyword" ->
    /// #cf6a6a). This is the table a theme edits; the roles are the ones
    /// CppSyntaxHighlighter::colorRoles() lists. Empty when the host has no
    /// editor open — callers must treat that as "unknown", not "no colours".
    [[nodiscard]] virtual QHash<QString, QColor> syntaxColors() const
    {
        return {};
    }
    /// Recolour syntax roles in every open editor. Unknown role names are
    /// ignored, so a plugin written for a newer build still loads.
    virtual void setSyntaxColors(const QHash<QString, QColor>& colors)
    {
        (void)colors;
    }
    /// The editor font as currently applied, and the setter for it. An empty
    /// family means the built-in default; a point size of 0 means the same.
    [[nodiscard]] virtual QString editorFontFamily() const { return {}; }
    [[nodiscard]] virtual double editorFontPointSize() const { return 0.0; }
    virtual void setEditorFont(const QString& family, double pointSize)
    {
        (void)family;
        (void)pointSize;
    }
    /// The editor's paper and ink, and the setter for them. An invalid colour
    /// means "leave that half as it is"; both invalid means nothing happens,
    /// which is also how a plugin undoes a setting it made.
    [[nodiscard]] virtual QColor editorBackground() const { return {}; }
    [[nodiscard]] virtual QColor editorForeground() const { return {}; }
    virtual void setEditorColors(const QColor& background,
                                 const QColor& foreground)
    {
        (void)background;
        (void)foreground;
    }

    // --- panels -------------------------------------------------------------
    /// The panel ids a plugin may address. Survivable across versions: an id
    /// added later simply shows up in this list, and one a plugin does not
    /// recognise is ignored by the setters rather than fatal.
    [[nodiscard]] virtual QStringList panelIds() const { return {}; }
    /// Current visibility, and the setter for it. A hidden panel keeps its
    /// widget and its state — this is show/hide, not "remove".
    [[nodiscard]] virtual bool panelVisible(const QString& id) const
    {
        (void)id;
        return false;
    }
    virtual void setPanelVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
    }

    // --- output channels ----------------------------------------------------
    //
    // log() writes to the shared Plugins channel. A plugin with something to
    // say at length — a build it drove, a test run — wants a channel of its
    // own instead of interleaving with everyone else's lines, so it can open
    // one and address it by id.
    //
    // Channels are namespaced by plugin name, exactly like the status-bar
    // items, and a plugin can only touch its own: the IDE's ten fixed
    // channels are not writable this way, so a plugin cannot forge build
    // output or diagnostics.

    /// The ids of the channels this plugin currently has open.
    [[nodiscard]] virtual QStringList outputChannelIds() const { return {}; }
    /// Open a channel titled `title`. Returns false when the id is empty or
    /// already taken — a second open must not shadow the first.
    virtual bool openOutputChannel(const QString& pluginName, const QString& id,
                                   const QString& title)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        return false;
    }
    /// Append a line to one of this plugin's channels. An unknown id is
    /// ignored rather than an error: a script that logs after its channel was
    /// closed should not take the IDE down.
    virtual void appendOutput(const QString& pluginName, const QString& id,
                              const QString& text)
    {
        (void)pluginName;
        (void)id;
        (void)text;
    }
    /// Empty a channel, keeping it open.
    virtual void clearOutputChannel(const QString& pluginName,
                                    const QString& id)
    {
        (void)pluginName;
        (void)id;
    }
    /// Bring a channel to the front of the output panel.
    virtual void showOutputChannel(const QString& pluginName, const QString& id)
    {
        (void)pluginName;
        (void)id;
    }
    /// Close a channel and remove its drop-down entry.
    virtual void closeOutputChannel(const QString& pluginName,
                                    const QString& id)
    {
        (void)pluginName;
        (void)id;
    }
    /// The text a channel currently holds. Empty for an unknown channel.
    [[nodiscard]] virtual QString outputChannelContent(const QString& pluginName,
                                                       const QString& id) const
    {
        (void)pluginName;
        (void)id;
        return {};
    }
    /// Replace a channel's text. Used by the Lua host to put back what was
    /// there before a script first wrote to it.
    virtual void setOutputChannelContent(const QString& pluginName,
                                         const QString& id,
                                         const QString& text)
    {
        (void)pluginName;
        (void)id;
        (void)text;
    }

    // --- editor options -----------------------------------------------------
    //
    // The per-editor display switches, applied to every open buffer and to
    // every tab opened later — the same reach the preferences have, so a
    // plugin's choice does not silently apply only to "the editors that
    // happened to be open".
    //
    // The names are the ones editorOptionNames() lists:
    //   "syntaxHighlighting"   the C++ highlighter
    //   "semanticHighlighting" the language server's token colours
    //   "longLinesWrap"        break long lines at the editor edge
    //   "showWhitespaces"      draw spaces and tabs as visible glyphs
    //   "showIndentGuides"     vertical lines at the indent stops
    //
    // A name this build does not know is ignored by the setter and reads as
    // false, so a plugin written for a newer IDE still loads. Two caveats
    // worth knowing: a file large enough to trip the performance limits turns
    // syntax highlighting off for itself regardless of this switch, and
    // applyPreferences() overwrites every one of these whenever the user
    // saves the settings dialog.
    [[nodiscard]] virtual QStringList editorOptionNames() const { return {}; }
    [[nodiscard]] virtual bool editorOption(const QString& name) const
    {
        (void)name;
        return false;
    }
    virtual void setEditorOption(const QString& name, bool enabled)
    {
        (void)name;
        (void)enabled;
    }

    // --- layout -------------------------------------------------------------
    //
    // The shell is two nested splitters, so "rearrange the workspace" is a
    // matter of setting their sizes rather than moving widgets around.

    /// The splitters a plugin may address: "main" (side panel | editor) and
    /// "outer" (main | output panel). Unknown ids are ignored by the setters.
    [[nodiscard]] virtual QStringList layoutIds() const { return {}; }
    /// The splitter's pane sizes in pixels, in widget order — the same list
    /// QSplitter reports. Empty for an unknown id.
    [[nodiscard]] virtual QList<int> layoutSizes(const QString& id) const
    {
        (void)id;
        return {};
    }
    /// Set the pane sizes. Refused unless the list has exactly one entry per
    /// pane and none is negative: a short list would be silently rescaled by
    /// Qt into something the plugin did not ask for.
    ///
    /// The request is a *ratio*, not a pixel count. QSplitter rescales the
    /// list to the splitter's real width, so {400, 880} on a 1258-pixel-wide
    /// splitter comes back as roughly {392, 862} — read layoutSizes() if the
    /// exact result matters. The user dragging a handle afterwards overrides
    /// it, so a plugin that wants a durable layout should keep the sizes in
    /// its own settings and re-apply them.
    virtual void setLayoutSizes(const QString& id, const QList<int>& sizes)
    {
        (void)id;
        (void)sizes;
    }
    /// Where the side panel's tabs sit: "west" (the default, VSCode style),
    /// "north", "south" or "east".
    [[nodiscard]] virtual QString sidePanelTabPosition() const { return {}; }
    virtual void setSidePanelTabPosition(const QString& position)
    {
        (void)position;
    }

    // --- menu bar / tool bar order -----------------------------------------
    //
    // Ordering is separate from menuIds() on purpose: menuIds() walks every
    // QMenu in the window and therefore also lists nested submenus
    // ("menuFolding", "menuExternalTools"), which are not on the bar and
    // cannot be reordered. These four speak only of what is actually in the
    // bar, in the order it is in.

    /// The top-level menus on the menu bar, in bar order, by object name.
    /// A menu the host creates lazily (the Plugins menu appears the first
    /// time a plugin registers a command) is absent until it exists.
    [[nodiscard]] virtual QStringList menuBarIds() const { return {}; }
    /// Reorder the menu bar. The ids named come first, in the order given;
    /// every menu not named keeps its relative order after them. Refused
    /// outright — nothing is moved — if an id is unknown or repeated, because
    /// a partial reorder would leave the bar in a state neither side asked
    /// for. Ids of nested submenus are unknown here.
    virtual void setMenuBarOrder(const QStringList& ids)
    {
        (void)ids;
    }
    /// The named actions on the main tool bar, in bar order. Separators and
    /// the widgets the host adds (the expanding spacer, the kit and build
    /// configuration combos) are not listed: they have no id and are not
    /// reorderable.
    [[nodiscard]] virtual QStringList toolBarActionIds() const { return {}; }
    /// Reorder the tool bar's actions. Same contract as setMenuBarOrder: the
    /// named ids come first in the order given, the rest keep their relative
    /// order, and an unknown or repeated id refuses the whole call.
    ///
    /// Separators and host widgets do not move — the named actions are
    /// refilled into the slots they already occupied. That keeps the spacer
    /// that pins the kit combo to the right where it is, which a free
    /// reordering of every entry would break.
    virtual void setToolBarActionOrder(const QStringList& ids)
    {
        (void)ids;
    }

    // --- structural UI -------------------------------------------------------
    //
    // A plugin can not only rename what the IDE built; it can add its own
    // entries. Everything created here is namespaced by plugin name and is
    // removed by removePluginUi(), so a hot-unloaded script leaves nothing
    // behind. The add* methods return the id the caller must pass back to the
    // matching setter (empty means "not created").
    //
    // Menus and actions are ordinary QMenu / QAction objects with objectName
    // set, so they show up in menuIds() / actionIds() and the existing text,
    // icon, visibility and shortcut setters work on them too.

    /// Create a menu. An empty `parentMenuId` makes it a top-level menu
    /// (inserted before Help); otherwise it becomes a submenu of that menu.
    /// Returns the new menu's objectName, or empty on failure.
    virtual QString addMenu(const QString& pluginName, const QString& id,
                            const QString& parentMenuId, const QString& title)
    {
        (void)pluginName;
        (void)id;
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
    /// Add a button to the main tool bar. `iconFile` is a path relative to
    /// the plugin's own directory (absolute paths work too); empty means a
    /// text-only button.
    virtual bool addToolBarAction(const QString& pluginName, const QString& id,
                                  const QString& label, const QString& iconFile,
                                  std::function<void()> callback)
    {
        (void)pluginName;
        (void)id;
        (void)label;
        (void)iconFile;
        (void)callback;
        return false;
    }
    /// Add a read-only text page to the left activity bar. Returns the page
    /// id to pass to setTextPanelText(), or empty on failure.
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
    /// Add a label to a dialog the IDE opens later. Dialogs are stack-local,
    /// so this is a registration, not an immediate change: `dialogId` is the
    /// dialog's objectName ("settingsDialog" for the settings dialog), and
    /// the label is appended when that dialog is next constructed.
    virtual bool addDialogText(const QString& pluginName, const QString& dialogId,
                               const QString& text)
    {
        (void)pluginName;
        (void)dialogId;
        (void)text;
        return false;
    }
    /// Remove every menu, menu entry, tool-bar button, side page and dialog
    /// text this plugin created. A plugin that can unload at run time (Lua)
    /// calls this on the way out; idempotent.
    virtual void removePluginUi(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- data views ----------------------------------------------------------
    //
    // The views below are read-only snapshots, as compact JSON text (the same
    // representation the settings surface uses). They are deliberately not
    // direct model pointers: a plugin gets a stable value, and a view that is
    // empty or not built yet answers `{}` / `[]` instead of crashing.

    /// The project explorer tree: `{"root": path, "name": name}`; `{}` when
    /// no folder is open.
    [[nodiscard]] virtual QString projectTreeJson() const { return {}; }
    /// The active file's outline: an array of `{name, detail, kind, line,
    /// endLine, depth}` objects; `[]` when there is no outline answer yet.
    [[nodiscard]] virtual QString outlineJson() const { return {}; }
    /// The class browser: an array of `{name, detail, kind, line, members:
    /// [{name, detail, kind, line, column}]}` objects.
    [[nodiscard]] virtual QString classBrowserJson() const { return {}; }
    /// Every open tab's title, in tab order.
    [[nodiscard]] virtual QStringList tabTitles() const { return {}; }
    /// Rename one tab's title (the buffer's path is not changed). Refused for
    /// an out-of-range index.
    virtual bool setTabTitle(int index, const QString& title)
    {
        (void)index;
        (void)title;
        return false;
    }
    /// Move a tab from one position to another. Refused for an invalid index.
    virtual bool moveTab(int from, int to)
    {
        (void)from;
        (void)to;
        return false;
    }
    /// The completion popup state: `{"visible": bool, "items": [{label,
    /// detail, insertText}]}`; `{"visible": false, "items": []}` when closed.
    [[nodiscard]] virtual QString completionStateJson() const { return {}; }
    /// The debugger state: `{"running": bool, "paused": bool, "backend":
    /// name, "target": path}`.
    [[nodiscard]] virtual QString debuggerStateJson() const { return {}; }
    /// Whether the find bar is currently open.
    [[nodiscard]] virtual bool findBarVisible() const { return false; }
    /// The find field's current text; empty when the bar is closed.
    [[nodiscard]] virtual QString findQuery() const { return {}; }
    /// Put `query` in the find field and open the bar (without running a
    /// search). Refused when no editor is active.
    virtual bool setFindQuery(const QString& query)
    {
        (void)query;
        return false;
    }
    /// The caret's enclosing-symbol chain, outermost first. Empty when the
    /// bar is hidden or the language server has not answered yet.
    [[nodiscard]] virtual QStringList breadcrumbs() const { return {}; }
    /// The active editor's encoding name (e.g. "UTF-8").
    [[nodiscard]] virtual QString activeEncoding() const { return {}; }
    /// Re-decode the active buffer with `encoding`. Refused for an unknown
    /// name or when no editor is active.
    virtual bool setActiveEncoding(const QString& encoding)
    {
        (void)encoding;
        return false;
    }
    /// The active editor's line-ending name ("LF" / "CRLF").
    [[nodiscard]] virtual QString activeLineEnding() const { return {}; }
    /// Pick the active buffer's line ending. Refused for an unknown name.
    virtual bool setActiveLineEnding(const QString& lineEnding)
    {
        (void)lineEnding;
        return false;
    }

    // --- dialog text -------------------------------------------------------
    //
    // Dialogs are stack-local in the slot that opens them: a plugin cannot
    // reach one at load time because it does not exist yet. So a plugin
    // submits a map here and the host applies it when it next constructs a
    // dialog. The map is keyed by the English tr() source text, which is a
    // stable address independent of which widgets a dialog happens to build.

    /// Register `pluginName`'s { English text: replacement } map. A second
    /// submission from the same plugin replaces its first. Refused — nothing
    /// registered — when the map is empty or contains a protected key:
    /// "(built-in default)" is compared as a value by fontSpecOf(), so
    /// translating it would write a fake font name into the config.
    virtual bool setWidgetTexts(const QString& pluginName,
                                const QHash<QString, QString>& texts)
    {
        (void)pluginName;
        (void)texts;
        return false;
    }
    /// Withdraw a plugin's map. Called on unload, and idempotent so a plugin
    /// that never submitted one is harmless. Texts already shown in a dialog
    /// that is still open are not put back — the dialog is modal, so no
    /// unload can happen while it is up.
    virtual void removeWidgetTexts(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- status bar ---------------------------------------------------------
    //
    // Three parts a plugin may touch: the transient message on the left, the
    // addressable items, and the bar itself.
    //
    // The built-in items are "file", "language", "cursor", "git" (the four
    // labels) and "eol" / "encoding" (the two drop-downs). A plugin may add
    // its own with addStatusItem(); those ids are namespaced by plugin name
    // so two plugins cannot fight over one slot.

    /// Whether the status bar itself is showing. Hiding it reclaims the row
    /// for the editor; nothing is lost, the items keep their state.
    [[nodiscard]] virtual bool statusBarVisible() const { return false; }
    virtual void setStatusBarVisible(bool visible) { (void)visible; }
    /// The transient message currently shown, or empty. This is the text
    /// showStatusMessage() set — a message with a timeout clears itself, so
    /// an empty result usually means "expired", not "never set".
    [[nodiscard]] virtual QString statusMessage() const { return {}; }
    /// Show `text` for `timeoutMs` milliseconds; 0 keeps it until
    /// clearStatusMessage() or the next message. This is the same channel the
    /// IDE's own commands use, so a plugin's message and the IDE's share one
    /// line — the newer one wins, and neither queues.
    virtual void showStatusMessage(const QString& text, int timeoutMs)
    {
        (void)text;
        (void)timeoutMs;
    }
    virtual void clearStatusMessage() {}
    /// Every addressable item id, built-in and plugin-added.
    [[nodiscard]] virtual QStringList statusItemIds() const { return {}; }
    /// An item's text. The drop-downs ("eol", "encoding") report their
    /// current choice here; they are not writable, because that value is the
    /// user's to pick — setStatusItemText() refuses them rather than fighting
    /// the selection the user just made.
    [[nodiscard]] virtual QString statusItemText(const QString& id) const
    {
        (void)id;
        return {};
    }
    virtual void setStatusItemText(const QString& id, const QString& text)
    {
        (void)id;
        (void)text;
    }
    [[nodiscard]] virtual bool statusItemVisible(const QString& id) const
    {
        (void)id;
        return false;
    }
    /// Show or hide one item. The item is removed from the bar rather than
    /// merely hidden: a hidden permanent widget still leaves its separator
    /// behind, which is why the IDE itself inserts and removes the git slot
    /// instead of hiding it. Returns to the same slot on the way back.
    virtual void setStatusItemVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
    }
    /// Add a label of this plugin's own to the status bar. `permanent` puts
    /// it on the right with the other indicators; otherwise it joins the
    /// stretchable left side. Returns false when the id is already taken or
    /// the arguments are empty.
    virtual bool addStatusItem(const QString& pluginName, const QString& id,
                               const QString& text, bool permanent)
    {
        (void)pluginName;
        (void)id;
        (void)text;
        (void)permanent;
        return false;
    }
    /// Remove an item addStatusItem() added. Items a plugin did not add are
    /// left alone — this cannot be used to take the IDE's own slots out.
    virtual void removeStatusItem(const QString& pluginName, const QString& id)
    {
        (void)pluginName;
        (void)id;
    }

    // --- settings -----------------------------------------------------------
    //
    // The IDE's preferences document, addressed by dot path: the JSON key
    // "files.longLineMode", "languageService.clangd.completion",
    // "performance.largeFile.indexDisabledAboveMB". The paths are the ones
    // the config files on disk already use, so what a plugin reads here is
    // what a user would hand-edit.
    //
    // Values cross this boundary as **compact JSON text**, not as typed
    // variants: one mechanism covers strings, numbers, booleans, null,
    // arrays and objects, and a host that grows a new preference does not
    // need a new virtual. `"scroll"`, `30`, `true`, `null`, `[]` and
    // `{"id":"sh"}` are all valid; anything that is not parseable as a
    // single JSON value is refused.

    /// Every leaf key of the preferences document as a dot path. Arrays and
    /// objects are leaves, not containers: a plugin that wants to change
    /// `run.terminals` replaces the whole list, which is also how the
    /// document merge treats arrays. The document header keys ("type",
    /// "id") are not listed — they identify the document and are not
    /// settings.
    [[nodiscard]] virtual QStringList settingKeys() const { return {}; }
    /// The effective value at `key` — the merged result of every config
    /// layer — as compact JSON text, or an empty string when `key` names
    /// nothing. An empty string is unambiguous here: a JSON string value
    /// comes back quoted (`""`), so nothing else produces zero characters.
    [[nodiscard]] virtual QString settingValue(const QString& key) const
    {
        (void)key;
        return {};
    }
    /// Whether the IDE's own layer states `key` explicitly, as opposed to
    /// the value merely coming from a lower layer or a struct default. This
    /// is what "unset" means, and it is what clearSettingValue() undoes.
    [[nodiscard]] virtual bool settingIsSet(const QString& key) const
    {
        (void)key;
        return false;
    }
    /// Write `jsonValue` to `key` in the IDE's own preferences layer, then
    /// re-read the config and re-apply it, so the change is visible
    /// immediately rather than at the next start.
    ///
    /// Returns false, changing nothing, when the path is malformed, the
    /// value is not valid JSON, or the key is one plugins may not write.
    /// The plugin-management block (`plugins.disabled`,
    /// `plugins.pendingDeletes`) is refused: which plugins run is the
    /// user's decision, not something a plugin gets to decide about itself
    /// or its neighbours.
    virtual bool setSettingValue(const QString& key, const QString& jsonValue)
    {
        (void)key;
        (void)jsonValue;
        return false;
    }
    /// Remove `key` from the IDE's own layer, so a lower layer or the
    /// built-in default takes over again. Same refusal rules as the setter.
    virtual bool clearSettingValue(const QString& key)
    {
        (void)key;
        return false;
    }

    // --- commands ------------------------------------------------------------
    /// Register a command: an entry under the Plugins menu that calls
    /// `callback` when triggered. An empty `shortcut` registers it without a
    /// keybinding. The id must be unique per plugin.
    virtual void registerCommand(const QString& pluginName, const QString& id,
                                 const QString& label, const QString& shortcut,
                                 std::function<void()> callback) = 0;
    /// Register a command in a specific menu instead of the Plugins menu.
    /// An empty or unknown `menuId` falls back to registerCommand(), so a
    /// plugin written against an older host still loads.
    virtual void registerCommandIn(const QString& pluginName,
                                   const QString& menuId, const QString& id,
                                   const QString& label,
                                   const QString& shortcut,
                                   std::function<void()> callback)
    {
        (void)menuId;
        registerCommand(pluginName, id, label, shortcut,
                        std::move(callback));
    }
    /// Remove every command previously registered under `pluginName`.
    /// A plugin that fails to load or to initialize must call this: its
    /// callbacks point into memory that is about to be freed, and a menu
    /// entry that survives would crash the IDE when clicked. The default
    /// does nothing, so simple hosts and test stubs stay unaffected.
    virtual void removePluginCommands(const QString& pluginName)
    {
        (void)pluginName;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")
