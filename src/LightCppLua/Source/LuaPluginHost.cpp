#include "LightCpp/Lua/LuaPluginHost.hpp"

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

// After the Lua headers: LuaBridge refuses to be included before them.
#if defined(_MSC_VER)
// LuaBridge3 dispatch templates contain branches MSVC proves unreachable
// after instantiation (C4702). Scope the suppression to this dependency.
#pragma warning(push)
#pragma warning(disable : 4702)
#endif
#include "LuaBridge/LuaBridge.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include "LightCpp/Plugin/PluginManager.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QStringList>

#include <memory>
#include <new>
#include <string>
#include <vector>

namespace LightCpp::Lua {

// ---------------------------------------------------------------------------
// IDE-side binding objects. One set per script. They hold no Lua state of
// their own, and the `ide` functions registered with LuaBridge reach them
// through the plugin's Impl (the lambdas capture it), so they must stay put
// for the plugin's lifetime — they live inside LuaPlugin::Impl, which is
// heap-allocated and never moved.
// ---------------------------------------------------------------------------
struct UiTextUndo;

class LogApi {
public:
    LogApi() : services(nullptr) {}
    ::LightCpp::Plugin::IdeServices* services;
};

class EditorApi {
public:
    EditorApi() : services(nullptr), undo(nullptr) {}
    std::string activePath() const;
    std::string text() const;
    void setText(const std::string& value);
    void insert(const std::string& value);
    void gotoLine(int line);
    std::string fontFamily() const;
    double fontSize() const;
    void setFont(const std::string& family, double size);
    std::string background() const;
    std::string foreground() const;
    void setColors(const std::string& background,
                   const std::string& foreground);
    /// The per-editor display switches, by name. Journaled per option so a
    /// disabled plugin hands the editor back the way it found it.
    std::vector<std::string> optionNames() const;
    bool option(const std::string& name) const;
    void setOption(const std::string& name, bool enabled);

    ::LightCpp::Plugin::IdeServices* services;
    /// Where a font change is journaled; owned by the plugin's Impl.
    UiTextUndo* undo;
};

/// The menu / action texts a script rewrote, together with the values they
/// had before the script ran. Hot-unloading a plugin (a language pack is the
/// obvious case) has to put them back: otherwise the IDE keeps half its
/// menus translated until the next start.
///
/// EVERY rewrite is recorded, not just the first per id. Two language packs
/// loaded one after the other both rewrite the same menu; if the second one
/// kept no record, switching it off would leave its text in place instead of
/// falling back to the pack that is still loaded. Restoring in reverse order
/// unwinds a chain of renames back to the original.
struct UiTextUndo {
    struct Entry {
        QString id;
        QString text;
    };
    /// An icon or visibility rewrite. Both unwind through a dedicated
    /// restore call rather than by writing a remembered value back: the
    /// original icon lives in a QIcon the host kept, and visibility has no
    /// getter at all, so "restore" is the only correct operation.
    struct VisualEntry {
        enum class Kind { Icon, Visibility } kind = Kind::Icon;
        QString id;
        /// Only read for Kind::Visibility.
        bool visible = true;
    };
    QList<Entry> menuTitles;
    QList<Entry> actionTexts;
    /// Keybindings and tooltips, journaled the same way as the texts: every
    /// rewrite, so two scripts rebinding one action unwind back through both.
    QList<Entry> actionShortcuts;
    QList<Entry> actionToolTips;
    QList<VisualEntry> visuals;
    /// The full syntax table as it was before this plugin first recoloured
    /// anything. One snapshot, not one per role: the table is restored as a
    /// whole because a plugin that sets six roles and leaves two alone still
    /// changed the theme.
    QHash<QString, QColor> syntaxColorsBefore;
    bool haveSyntaxSnapshot = false;
    /// Same idea for the editor font: family and size, captured once.
    QString fontFamilyBefore;
    double fontSizeBefore = 0.0;
    bool haveFontSnapshot = false;
    /// Editor paper/ink before the first change; invalid = untouched.
    QColor backgroundBefore;
    QColor foregroundBefore;
    bool haveColorSnapshot = false;
    /// Panels the script touched, with the visibility they had before the
    /// first write. Visibility is journaled even when the script *shows* a
    /// panel: "restore" means the state from before the script ran, not
    /// "everything visible". One entry per id — hiding and showing it twice
    /// must not unwind to a state the user never saw.
    struct BoolEntry {
        QString id;
        bool value = false;
    };
    QList<BoolEntry> panelVisibility;
    QSet<QString> panelVisibilitySeen;
    /// One setting this script wrote, with what the layer said before. Only
    /// the first write per key is journaled: a script that sets the same key
    /// twice must unwind to the value from before the script ran, not to its
    /// own first attempt.
    struct SettingEntry {
        QString key;
        /// What the IDE's own layer said before, as compact JSON. Meaningful
        /// only when existedBefore is true.
        QString jsonBefore;
        bool existedBefore = false;
    };
    QList<SettingEntry> settings;
    QSet<QString> settingKeysSeen;

    /// Status-bar rewrites, journaled like every other UI change.
    struct StatusItemEntry {
        QString id;
        QString text;
    };
    QList<StatusItemEntry> statusItemTexts;
    /// Items the script took out of the bar. Idempotent per id: hiding the
    /// same item twice must not journal two restores that fight each other.
    QList<StatusItemEntry> hiddenStatusItems;
    QSet<QString> hiddenStatusItemIds;
    /// Items the script added, by namespaced id — removed on unload.
    QStringList addedStatusItems;
    /// The bar's own visibility before the script first changed it.
    bool statusBarVisibleBefore = true;
    bool haveStatusBarSnapshot = false;
    /// The last transient message the script showed. A message with a timeout
    /// expires on its own and needs no undo; one shown with timeout 0 would
    /// sit there forever, so unloading clears it — but only if it is still the
    /// text this script wrote, because the IDE's own commands share the line.
    QString lastStatusMessage;
    bool haveStatusMessage = false;

    /// Splitter sizes as they were before this script first resized them,
    /// keyed by layout id. One snapshot per splitter: a script that resizes
    /// the same splitter five times still only changed one thing.
    QHash<QString, QList<int>> layoutSizesBefore;
    /// The side panel's tab position before the first change; empty means the
    /// script never touched it.
    QString tabPositionBefore;
    /// Editor display switches as they were before this script first changed
    /// them, keyed by option name. One snapshot per option: flipping the same
    /// switch five times still only changed one thing.
    QHash<QString, bool> editorOptionsBefore;
    /// The menu bar and tool bar orders before this script first changed
    /// them. One snapshot each: reordering the same bar five times still only
    /// changed one thing, and the list is cheap to put back wholesale.
    ///
    /// The menu bar snapshot cannot know about a menu the host creates later
    /// (the Plugins menu appears on the first registered command), so the
    /// restore leaves such a menu wherever it ended up. That is deliberate:
    /// asking the host to restore an order that names a menu it no longer
    /// has would be refused outright, leaving the plugin's order in place.
    QStringList menuBarOrderBefore;
    bool haveMenuBarOrder = false;
    QStringList toolBarOrderBefore;
    bool haveToolBarOrder = false;
    /// Plugins that submitted a dialog text map, in submission order. One
    /// entry per owner — a second submission replaces the first map. The
    /// unload pass withdraws by owner; a dialog that is still open cannot be
    /// affected because it is modal and blocks the unload action.
    QStringList widgetTextOwners;
    /// Output channels this script opened, as "<plugin>.<id>" keys. Closed on
    /// unload: unlike a text rewrite there is nothing to put back, and a
    /// channel left behind would keep a dead plugin in the drop-down.
    QStringList openedOutputChannels;
    /// What a channel contained before this script first wrote to it, keyed
    /// "<plugin>.<id>". A channel is removed on unload, but its content is
    /// still restored first: if the user reopens the channel later (or the
    /// host keeps the widget), it must not contain a dead plugin's lines.
    struct ChannelEntry {
        QString key;
        QString textBefore;
    };
    QList<ChannelEntry> outputSnapshots;
    QSet<QString> outputSnapshotKeys;
    /// The document as it was before the first editor write. Restored only
    /// when the buffer still holds exactly what this script left there:
    /// overwriting an edit the user made in the meantime would be worse than
    /// leaving the plugin's text in place.
    QString editorPathBefore;
    QString editorTextBefore;
    QString editorTextAfter;
    bool haveEditorSnapshot = false;

    void noteSetting(const QString& key, const QString& jsonBefore,
                     bool existedBefore)
    {
        if (settingKeysSeen.contains(key)) {
            return;
        }
        settingKeysSeen.insert(key);
        settings.append(SettingEntry{key, jsonBefore, existedBefore});
    }

    void noteStatusItemText(const QString& id, const QString& original)
    {
        statusItemTexts.append(StatusItemEntry{id, original});
    }
    void noteStatusItemHidden(const QString& id)
    {
        if (hiddenStatusItemIds.contains(id)) {
            return;
        }
        hiddenStatusItemIds.insert(id);
        hiddenStatusItems.append(StatusItemEntry{id, QString()});
    }
    void noteStatusItemAdded(const QString& id)
    {
        addedStatusItems.append(id);
    }

    void noteMenuTitle(const QString& id, const QString& original)
    {
        menuTitles.append(Entry{id, original});
    }
    void noteActionText(const QString& id, const QString& original)
    {
        actionTexts.append(Entry{id, original});
    }
    void noteActionShortcut(const QString& id, const QString& original)
    {
        actionShortcuts.append(Entry{id, original});
    }
    void noteActionToolTip(const QString& id, const QString& original)
    {
        actionToolTips.append(Entry{id, original});
    }
    void noteIcon(const QString& id)
    {
        visuals.append(
            VisualEntry{VisualEntry::Kind::Icon, id, true});
    }
    void noteVisible(const QString& id, bool originalVisible)
    {
        visuals.append(
            VisualEntry{VisualEntry::Kind::Visibility, id, originalVisible});
    }
};

class UiApi {
public:
    UiApi() : services(nullptr), undo(nullptr) {}
    std::string actionText(const std::string& id) const;
    void setActionText(const std::string& id, const std::string& text);
    std::string menuTitle(const std::string& id) const;
    void setMenuTitle(const std::string& id, const std::string& title);

    /// The ids a script can address without hard-coding them. Before this
    /// existed a language pack had to guess object names and silently
    /// mistranslate whatever it guessed wrong; now it can enumerate the
    /// live list and diff against its own table.
    std::vector<std::string> actionIds() const;
    std::vector<std::string> menuIds() const;
    /// Icon and visibility, recorded in the same undo journal as the texts
    /// so a disabled plugin leaves no half-styled UI behind.
    void setActionIcon(const std::string& id, const std::string& iconFile);
    void restoreActionIcon(const std::string& id);
    void setActionVisible(const std::string& id, bool visible);
    bool actionVisible(const std::string& id) const;
    /// Structural additions. Every object is namespaced by the script's stem
    /// and removed by Impl::restoreUiTexts() through removePluginUi().
    std::string addMenu(const std::string& id, const std::string& parentMenuId,
                        const std::string& title);
    std::string addTextPanel(const std::string& id, const std::string& title,
                             const std::string& text);
    bool setTextPanelText(const std::string& panelId,
                          const std::string& text);
    bool addDialogText(const std::string& dialogId, const std::string& text);
    /// Withdraw this plugin's dialog text map now (the same call the unload
    /// path makes).
    void removeWidgetTexts();
    /// Keybinding and tooltip. Journaled in the same undo journal as the
    /// texts, so a disabled plugin hands the keys back.
    std::string actionShortcut(const std::string& id) const;
    void setActionShortcut(const std::string& id, const std::string& sequence);
    std::string actionToolTip(const std::string& id) const;
    void setActionToolTip(const std::string& id, const std::string& text);
    /// The syntax table, and the setter for it. Only the roles the host knows
    /// are offered; a script may pass more and they are ignored.
    QHash<QString, QColor> syntaxColors() const;
    void setSyntaxColors(const QHash<QString, QColor>& colors);
    /// The panel ids, and the show/hide pair. Visibility is journaled like
    /// every other UI rewrite so a disabled plugin reopens what it closed.
    std::vector<std::string> panelIds() const;
    bool panelVisible(const std::string& id) const;
    void setPanelVisible(const std::string& id, bool visible);
    /// The menu bar and tool bar orders. Distinct from menuIds() because
    /// that one also lists nested submenus, which are not on the bar.
    std::vector<std::string> menuBarIds() const;
    void setMenuBarOrder(const std::vector<std::string>& ids);
    std::vector<std::string> toolBarActionIds() const;
    void setToolBarActionOrder(const std::vector<std::string>& ids);
    /// Submit { English text: replacement } for dialogs the host builds
    /// later. Journaled by owner so unload withdraws it.
    bool setWidgetTexts(const QHash<QString, QString>& texts);

    ::LightCpp::Plugin::IdeServices* services;
    /// Where the rewrites are recorded; owned by the plugin's Impl.
    UiTextUndo* undo;
    /// The script's file stem — the owner name for submitted dialog texts.
    QString pluginName;
    /// Directory the script was loaded from — relative icon paths resolve
    /// against it, so a plugin ships `icons/new.svg` next to `main.lua`.
    QString scriptDir;
};

/// `ide.settings` — the preferences document by dot path.
///
/// The values cross the services boundary as JSON text; this object is where
/// they turn into what a script expects. `get` hands back a Lua value
/// (string / number / boolean / nil / array table / map table), `set` takes
/// one, so a script never has to know that JSON exists.
class SettingsApi {
public:
    SettingsApi() : services(nullptr), undo(nullptr) {}
    std::vector<std::string> keys() const;
    bool isSet(const std::string& key) const;
    /// The raw JSON text the host holds, or an empty string for an unknown
    /// key. Used by the C functions, which decode it themselves.
    std::string json(const std::string& key) const;
    bool setJson(const std::string& key, const std::string& json);
    bool clear(const std::string& key);

    ::LightCpp::Plugin::IdeServices* services;
    /// Where the writes are journaled; owned by the plugin's Impl.
    UiTextUndo* undo;
};

/// Strips the plugin's own "<plugin>." prefix when a script passes back the
/// namespaced id it was handed.
///
/// `status.addItem` returns "<plugin>.<id>" and `status.itemIds` /
/// `output.channelIds` list the same form, and every accessor in those two
/// namespaces addresses an item by it — but the mutators below build the key
/// themselves from a bare id. Without this, the most natural round-trip,
/// `removeItem(addItem("build", "idle"))`, would ask the host to remove
/// "<plugin>.<plugin>.<id>" and silently do nothing. A bare id is unchanged,
/// so scripts written against the old contract keep working.
QString bareId(const QString& pluginName, const QString& id)
{
    const QString prefix = pluginName + QLatin1Char('.');
    return id.startsWith(prefix) ? id.mid(prefix.size()) : id;
}

/// `ide.status` — the status bar: its transient message, its addressable
/// items, and the bar itself.
class StatusApi {
public:
    StatusApi() : services(nullptr), undo(nullptr) {}
    std::vector<std::string> itemIds() const;
    std::string itemText(const std::string& id) const;
    void setItemText(const std::string& id, const std::string& text);
    bool itemVisible(const std::string& id) const;
    void setItemVisible(const std::string& id, bool visible);
    bool barVisible() const;
    void setBarVisible(bool visible);
    std::string message() const;
    void show(const std::string& text, int timeoutMs);
    void clear();
    bool addItem(const std::string& id, const std::string& text,
                 bool permanent);
    void removeItem(const std::string& id);

    ::LightCpp::Plugin::IdeServices* services;
    /// Where the rewrites are journaled; owned by the plugin's Impl.
    UiTextUndo* undo;
    /// The script's own name, prefixed onto every item id it adds so two
    /// plugins cannot fight over one slot.
    QString pluginName;
};

/// `ide.layout` — the two nested splitters the shell is built from, plus the
/// side panel's tab position.
class LayoutApi {
public:
    LayoutApi() : services(nullptr), undo(nullptr) {}
    std::vector<std::string> ids() const;
    /// The pane sizes as plain numbers, or an empty vector for an unknown id.
    std::vector<int> sizes(const std::string& id) const;
    void setSizes(const std::string& id, const std::vector<int>& sizes);
    std::string tabPosition() const;
    void setTabPosition(const std::string& position);

    ::LightCpp::Plugin::IdeServices* services;
    /// Where the rewrites are journaled; owned by the plugin's Impl.
    UiTextUndo* undo;
};

/// `ide.output` — log channels of the plugin's own, alongside the shared
/// Plugins channel that ide.log() writes to.
class OutputApi {
public:
    OutputApi() : services(nullptr), undo(nullptr) {}
    std::vector<std::string> channelIds() const;
    bool openChannel(const std::string& id, const std::string& title);
    void append(const std::string& id, const std::string& text);
    void clearChannel(const std::string& id);
    void showChannel(const std::string& id);
    void closeChannel(const std::string& id);

    ::LightCpp::Plugin::IdeServices* services;
    /// Where the opened channels are journaled; owned by the plugin's Impl.
    UiTextUndo* undo;
    /// The script's own name — the namespace every channel id lives in.
    QString pluginName;
};

class CommandApi {
public:    CommandApi() : services(nullptr), sandbox(nullptr), active(true) {}
    /// Register one callback — a LUA_REGISTRYINDEX reference to a Lua
    /// function — as a command. Failures are logged when triggered.
    /// The strings arrive as UTF-8 from Lua and turn into QString here, the
    /// same boundary the editor and ui objects convert at.
    void registerInternal(const std::string& shortcut, const std::string& id,
                          const std::string& label, int callbackRef);
    /// Same, but into a specific menu. An unknown menu falls back to the
    /// Plugins menu (the IdeServices contract).
    void registerInInternal(const std::string& menuId,
                            const std::string& shortcut,
                            const std::string& id, const std::string& label,
                            int callbackRef);
    /// Add a toolbar button (a command action of this plugin).
    void addToolBarInternal(const std::string& id, const std::string& label,
                            const std::string& iconFile, int callbackRef);
    /// Add a command entry to one of this plugin's own menus.
    void addMenuItemInternal(const std::string& menuId, const std::string& id,
                             const std::string& label,
                             const std::string& shortcut, int callbackRef);
    /// Run callback `index` inside the sandbox budgets; failures are logged.
    void trigger(size_t index);

    ::LightCpp::Plugin::IdeServices* services;
    LuaSandbox* sandbox;
    /// The script file stem — the owner name for command ids until (and
    /// even after) plugin.name is known.
    QString pluginName;
    /// Directory the script was loaded from; toolbar icon paths resolve
    /// against it.
    QString scriptDir;
    /// The registered callbacks, as LUA_REGISTRYINDEX references that keep
    /// the Lua functions alive. Only touched from the GUI thread;
    /// registration happens inside a sandboxed script call.
    std::vector<int> callbacks;
    /// False after shutdown — script callbacks stop firing.
    bool active;
};

class SnippetApi {
public:
    SnippetApi() : services(nullptr) {}
    void registerSnippet(const std::string& id, const std::string& body);

    ::LightCpp::Plugin::IdeServices* services;
    QString pluginName;
    /// False after shutdown. A snippet callback does not need the Lua state,
    /// so unlike a command it would keep working after the script is gone —
    /// writing through IDE services that are on their way out with the
    /// plugin. The callbacks share this flag (rather than a pointer back
    /// into the plugin) so they can tell that on their own: a raw `this` or
    /// a raw services pointer would both dangle, in opposite directions.
    std::shared_ptr<bool> active = std::make_shared<bool>(true);
    /// Switch the snippet callbacks off (they share the flag).
    void resetActive() { *active = false; }
};

// ---------------------------------------------------------------------------
// LuaPlugin::Impl — the script's state plus its binding objects. Defined
// first so the registration helpers below can use a complete type.
// ---------------------------------------------------------------------------
class LuaPlugin::Impl {
public:
    ::LightCpp::Plugin::IdeServices* services = nullptr;
    std::unique_ptr<LuaSandbox> sandbox;

    // Stable addresses: the `ide` instances point at these members.
    LogApi log;
    EditorApi editor;
    UiApi ui;
    CommandApi commands;
    SnippetApi snippets;
    SettingsApi settings;
    StatusApi status;
    LayoutApi layout;
    OutputApi output;
    /// What the script changed in the IDE's menus — undone on unload.
    UiTextUndo uiUndo;

    ExecutionResult callLifecycle(const char* functionName)
    {
        lua_State* L = sandbox != nullptr ? sandbox->state() : nullptr;
        if (L == nullptr) {
            return {true, {}, false, false};
        }
        lua_getglobal(L, "plugin");
        if (!lua_istable(L, -1)) {
            lua_pop(L, 1);
            return {true, {}, false, false};
        }
        lua_getfield(L, -1, functionName);
        if (!lua_isfunction(L, -1)) {
            lua_pop(L, 2);
            return {true, {}, false, false};
        }
        const int functionIndex = lua_gettop(L);
        const ExecutionResult result =
            sandbox->callFunction(functionIndex, 0);
        lua_pop(L, 2);  // the function reference and the plugin table
        return result;
    }

    /// Put back the menu / action texts the script rewrote. Called on unload
    /// — before the state goes away, so a disabled language pack stops
    /// translating the IDE immediately instead of at the next start.
    void restoreUiTexts()
    {
        if (services == nullptr) {
            return;
        }
        // Channels the script opened go first: a channel left behind would
        // keep a plugin the user just switched off in the drop-down, and
        // there is nothing to "restore" for one — it did not exist before.
        // Content is restored before the close, so a channel the user reopens
        // does not still hold a dead plugin's lines.
        for (auto it = uiUndo.outputSnapshots.crbegin();
             it != uiUndo.outputSnapshots.crend(); ++it) {
            const int dot = it->key.indexOf(QLatin1Char('.'));
            if (dot > 0) {
                services->setOutputChannelContent(
                    it->key.left(dot), it->key.mid(dot + 1), it->textBefore);
            }
        }
        for (const QString& key : uiUndo.openedOutputChannels) {
            const int dot = key.indexOf(QLatin1Char('.'));
            if (dot > 0) {
                services->closeOutputChannel(key.left(dot), key.mid(dot + 1));
            }
        }
        // Reverse order: the rewrites chain, so unwinding them from the last
        // one back lands on the original value.
        for (auto it = uiUndo.menuTitles.crbegin();
             it != uiUndo.menuTitles.crend(); ++it) {
            services->setMenuTitle(it->id, it->text);
        }
        // Action texts, icons and visibility unwind in one pass, last
        // rewrite first — a script that hid a button and renamed it must
        // come back to the original on both counts.
        for (auto it = uiUndo.visuals.crbegin(); it != uiUndo.visuals.crend();
             ++it) {
            if (it->kind == UiTextUndo::VisualEntry::Kind::Visibility) {
                services->setActionVisible(it->id, it->visible);
            } else {
                services->restoreActionIcon(it->id);
            }
        }
        for (auto it = uiUndo.actionTexts.crbegin();
             it != uiUndo.actionTexts.crend(); ++it) {
            services->setActionText(it->id, it->text);
        }
        for (auto it = uiUndo.actionShortcuts.crbegin();
             it != uiUndo.actionShortcuts.crend(); ++it) {
            services->setActionShortcut(it->id, it->text);
        }
        for (auto it = uiUndo.actionToolTips.crbegin();
             it != uiUndo.actionToolTips.crend(); ++it) {
            services->setActionToolTip(it->id, it->text);
        }
        // Theme and font last: they are the whole-document rewrites, and the
        // per-id ones above are cheap to redo if this ever needed replaying.
        if (uiUndo.haveSyntaxSnapshot) {
            services->setSyntaxColors(uiUndo.syntaxColorsBefore);
        }
        if (uiUndo.haveFontSnapshot) {
            services->setEditorFont(uiUndo.fontFamilyBefore,
                                    uiUndo.fontSizeBefore);
        }
        if (uiUndo.haveColorSnapshot) {
            services->setEditorColors(uiUndo.backgroundBefore,
                                      uiUndo.foregroundBefore);
        }
        // Panels go back to the state they had before the script touched
        // them — not unconditionally visible. A panel the user had already
        // closed stays closed, and one the script opened is closed again.
        for (auto it = uiUndo.panelVisibility.crbegin();
             it != uiUndo.panelVisibility.crend(); ++it) {
            services->setPanelVisible(it->id, it->value);
        }
        // Settings last, and in reverse order: a script that wrote the same
        // key twice unwinds to the value from before the script ran. A key
        // the layer did not state before is cleared rather than written, so
        // the layer underneath keeps winning instead of being pinned to a
        // value the user never chose.
        for (auto it = uiUndo.settings.crbegin();
             it != uiUndo.settings.crend(); ++it) {
            if (it->existedBefore) {
                services->setSettingValue(it->key, it->jsonBefore);
            } else {
                services->clearSettingValue(it->key);
            }
        }
        // The status bar unwinds in the opposite order to the way it was
        // built: what the script added goes first, so an item it both added
        // and restyled cannot be styled after it is gone.
        for (const QString& id : uiUndo.addedStatusItems) {
            const int dot = id.indexOf(QLatin1Char('.'));
            if (dot > 0) {
                services->removeStatusItem(id.left(dot), id.mid(dot + 1));
            }
        }
        for (auto it = uiUndo.statusItemTexts.crbegin();
             it != uiUndo.statusItemTexts.crend(); ++it) {
            services->setStatusItemText(it->id, it->text);
        }
        for (const UiTextUndo::StatusItemEntry& item :
             uiUndo.hiddenStatusItems) {
            services->setStatusItemVisible(item.id, true);
        }
        if (uiUndo.haveStatusBarSnapshot) {
            services->setStatusBarVisible(uiUndo.statusBarVisibleBefore);
        }
        // Sizes and tab position, back to what the window looked like before
        // the script ran.
        for (auto it = uiUndo.layoutSizesBefore.constBegin();
             it != uiUndo.layoutSizesBefore.constEnd(); ++it) {
            services->setLayoutSizes(it.key(), it.value());
        }
        if (!uiUndo.tabPositionBefore.isEmpty()) {
            services->setSidePanelTabPosition(uiUndo.tabPositionBefore);
        }
        for (auto it = uiUndo.editorOptionsBefore.constBegin();
             it != uiUndo.editorOptionsBefore.constEnd(); ++it) {
            services->setEditorOption(it.key(), it.value());
        }
        if (uiUndo.haveMenuBarOrder) {
            services->setMenuBarOrder(uiUndo.menuBarOrderBefore);
        }
        if (uiUndo.haveToolBarOrder) {
            services->setToolBarActionOrder(uiUndo.toolBarOrderBefore);
        }
        for (const QString& owner : uiUndo.widgetTextOwners) {
            services->removeWidgetTexts(owner);
        }
        // Only when the line still says what this script wrote: the IDE's own
        // commands share it, and clearing a message a user action just set
        // would be worse than leaving a stale one.
        if (uiUndo.haveStatusMessage
            && services->statusMessage() == uiUndo.lastStatusMessage) {
            services->clearStatusMessage();
        }
        // Editor content: put the document back only when it still holds
        // exactly what this script left there. If the user (or another
        // plugin) edited it in the meantime, clobbering that edit would be a
        // worse outcome than leaving the script's text in place.
        if (uiUndo.haveEditorSnapshot
            && services->activeEditorPath() == uiUndo.editorPathBefore
            && services->editorText() == uiUndo.editorTextAfter) {
            services->setEditorText(uiUndo.editorTextBefore);
        }
        // Everything the script created structurally (menus, toolbar buttons,
        // side pages, dialog labels) goes last, after the setters that may
        // still want to address it.
        if (services != nullptr && !commands.pluginName.isEmpty()) {
            services->removePluginUi(commands.pluginName);
        }
        uiUndo = UiTextUndo();
    }

    void releaseState()
    {
        commands.active = false;
        snippets.resetActive();
        // Unregister the callbacks while the state still lives.
        if (sandbox != nullptr) {
            if (lua_State* L = sandbox->state()) {
                for (int ref : commands.callbacks) {
                    luaL_unref(L, LUA_REGISTRYINDEX, ref);
                }
            }
        }
        commands.callbacks.clear();
        sandbox.reset();  // then close the state
    }
};

// ---------------------------------------------------------------------------
// The `ide` surface
//
// Registered with LuaBridge 3. Every member is a free function on a LuaBridge
// namespace, which is what makes the documented dot invocation work
// (`ide.ui.setMenuTitle(...)`). A LuaBridge *class* member would only be
// reachable through an instance userdata's __index, i.e. as colon invocation
// (`ide.ui:setMenuTitle(...)`); the old closures took both forms, and the
// colon form went with them — the contract never promised it.
//
// Argument conversion is LuaBridge's: strings and numbers arrive as
// std::string (LUABRIDGE_STRICT_STACK_CONVERSIONS is left at upstream's 0),
// while a table or nil where an id belongs is a Lua error. Reading a member
// that is not there still yields nil — the language pack probes features with
// `type(ui.setWidgetTexts) ~= "function"` — and writing one raises a
// catchable error instead of silently growing a field.
//
// Nothing here may throw a C++ exception: upstream's default configuration
// (LUABRIDGE_SAFE_LUA_C_EXCEPTION_HANDLING is 0) lets an exception unwind
// straight through a Lua C frame, so a rejected argument goes out through
// raise_lua_error, which is the same longjmp path as the luaL_error it
// replaced.
// ---------------------------------------------------------------------------
namespace {

/// `ide.log(...)` — variadic, and it stringifies whatever it is handed
/// (numbers, booleans, nil, even tables). That is the one member a typed
/// signature cannot describe, so it reads the stack itself; LuaBridge still
/// owns how the function is reached and how a failure is raised.
void logArguments(::LightCpp::Plugin::IdeServices* services, lua_State* L)
{
    if (services == nullptr) {
        return;
    }
    const int count = lua_gettop(L);  // before the loop: luaL_tolstring pushes
    QString line;
    for (int i = 1; i <= count; ++i) {
        size_t length = 0;
        const char* text = luaL_tolstring(L, i, &length);
        if (i > 1) {
            line += QLatin1Char('\t');
        }
        line += QString::fromUtf8(text, static_cast<qsizetype>(length));
        lua_pop(L, 1);  // the string luaL_tolstring pushed
    }
    services->log(line);
}

/// Keeps the callback alive as a LUA_REGISTRYINDEX reference and hands that
/// reference to the command registry. A non-function argument is a script
/// bug, so it is reported against the calling line rather than leaving the
/// plugin with a command that can never fire.
void registerCommandCallback(CommandApi& api, const char* expected,
                             const std::string& shortcut, const std::string& id,
                             const std::string& label,
                             const luabridge::LuaRef& callback)
{
    if (!api.active || api.services == nullptr) {
        // Unloading: no registry left to own the function, and nothing that
        // could still be triggered.
        return;
    }
    lua_State* L = callback.state();
    if (L == nullptr || !callback.isFunction()) {
        luabridge::raise_lua_error(L, "%s", expected);
    }
    callback.push();
    api.registerInternal(shortcut, id, label, luaL_ref(L, LUA_REGISTRYINDEX));
}

/// The same argument check for the menu/toolbar additions. They live on
/// CommandApi because that is what owns the callback references.
int callbackReference(const char* expected,
                      const luabridge::LuaRef& callback)
{
    lua_State* L = callback.state();
    if (L == nullptr || !callback.isFunction()) {
        luabridge::raise_lua_error(L, "%s", expected);
    }
    callback.push();
    return luaL_ref(L, LUA_REGISTRYINDEX);
}

void registerMenuItemCallback(CommandApi& api, const char* expected,
                              const std::string& menuId,
                              const std::string& id,
                              const std::string& label,
                              const std::string& shortcut,
                              const luabridge::LuaRef& callback)
{
    if (!api.active || api.services == nullptr) {
        return;
    }
    api.addMenuItemInternal(menuId, id, label, shortcut,
                            callbackReference(expected, callback));
}

void registerToolBarCallback(CommandApi& api, const char* expected,
                             const std::string& id, const std::string& label,
                             const std::string& iconFile,
                             const luabridge::LuaRef& callback)
{
    if (!api.active || api.services == nullptr) {
        return;
    }
    api.addToolBarInternal(id, label, iconFile,
                           callbackReference(expected, callback));
}

/// `ide.ui.<name>()` returning a 1-based array of strings. Registered as a
/// Lua C closure with the plugin's Impl as upvalue 1: that is one line of
/// stack plumbing instead of teaching LuaBridge a container type it does
/// not have.
namespace {

/// Registry key under which registerIdeApi() files the plugin's Impl, so the
/// ide.ui enumeration functions (plain lua_CFunctions) can reach it.
constexpr char kImplRegistryKey[] = "lightcpp.lua.impl";

/// Reads the Impl a C-function `ide` member belongs to. registerIdeApi()
/// stashes it in the state's registry under a fixed pointer key, so a plain
/// lua_CFunction (no upvalues, which addCFunction cannot carry) can find the
/// right services object for this script.
LuaPlugin::Impl* implOf(lua_State* L)
{
    lua_pushlightuserdata(L, const_cast<char*>(kImplRegistryKey));
    lua_rawget(L, LUA_REGISTRYINDEX);
    auto* impl = static_cast<LuaPlugin::Impl*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return impl;
}

}  // namespace

/// Pushes `ids` as a 1-based Lua array and returns 1.
int pushIdArray(lua_State* L, const std::vector<std::string>& ids)
{
    lua_createtable(L, static_cast<int>(ids.size()), 0);
    int index = 1;
    for (const std::string& id : ids) {
        lua_pushlstring(L, id.data(), id.size());
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

int luaActionIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->ui.actionIds());
    }
    return pushIdArray(L, empty);
}

int luaSyntaxColors(lua_State* L)
{
    lua_newtable(L);
    if (LuaPlugin::Impl* impl = implOf(L)) {
        const QHash<QString, QColor> colors = impl->ui.syntaxColors();
        for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
            const QByteArray key = it.key().toUtf8();
            const QByteArray value =
                it.value().name(QColor::HexRgb).toLatin1();
            lua_pushlstring(L, value.constData(),
                            static_cast<size_t>(value.size()));
            lua_setfield(L, -2, key.constData());
        }
    }
    return 1;
}

int luaSetSyntaxColors(lua_State* L)
{
    if (!lua_istable(L, 1)) {
        return luaL_error(L, "ide.ui.setSyntaxColors expects a table");
    }
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr) {
        return 0;
    }
    QHash<QString, QColor> colors;
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        // key at -2, value at -1
        if (lua_type(L, -2) == LUA_TSTRING && lua_type(L, -1) == LUA_TSTRING) {
            const QString role =
                QString::fromUtf8(lua_tostring(L, -2));
            const QString text = QString::fromUtf8(lua_tostring(L, -1));
            const QColor color(text);
            if (color.isValid()) {
                colors.insert(role, color);
            }
            // An unparsable colour is skipped, not fatal: one bad entry in a
            // theme must not throw away the other seven.
        }
        lua_pop(L, 1);  // the value; the key stays for lua_next
    }
    impl->ui.setSyntaxColors(colors);
    return 0;
}

int luaPanelIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->ui.panelIds());
    }
    return pushIdArray(L, empty);
}

int luaMenuIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->ui.menuIds());
    }
    return pushIdArray(L, empty);
}

int luaMenuBarIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->ui.menuBarIds());
    }
    return pushIdArray(L, empty);
}

int luaToolBarActionIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->ui.toolBarActionIds());
    }
    return pushIdArray(L, empty);
}

std::vector<std::string> toStdStrings(const QStringList& values)
{
    std::vector<std::string> result;
    result.reserve(static_cast<size_t>(values.size()));
    for (const QString& value : values) {
        result.push_back(value.toStdString());
    }
    return result;
}

int luaViewTabTitles(lua_State* L)
{
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, toStdStrings(impl->services->tabTitles()));
    }
    return pushIdArray(L, {});
}

int luaViewBreadcrumbs(lua_State* L)
{
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, toStdStrings(impl->services->breadcrumbs()));
    }
    return pushIdArray(L, {});
}

/// Reads argument 1 as an array of strings. LuaBridge has no std::vector
/// converter, so the two order setters come through here instead.
std::vector<std::string> idListArgument(lua_State* L, const char* what)
{
    std::vector<std::string> ids;
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua_Integer count = luaL_len(L, 1);
    for (lua_Integer i = 1; i <= count; ++i) {
        lua_geti(L, 1, i);
        if (!lua_isstring(L, -1)) {
            lua_pop(L, 1);
            luaL_error(L, "%s expects an array of strings", what);
            return ids;  // unreachable: luaL_error long-jumps
        }
        ids.emplace_back(lua_tostring(L, -1));
        lua_pop(L, 1);
    }
    return ids;
}

int luaSetMenuBarOrder(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const std::vector<std::string> ids =
        idListArgument(L, "ide.ui.setMenuBarOrder");
    if (impl != nullptr) {
        impl->ui.setMenuBarOrder(ids);
    }
    return 0;
}

int luaSetToolBarActionOrder(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const std::vector<std::string> ids =
        idListArgument(L, "ide.ui.setToolBarActionOrder");
    if (impl != nullptr) {
        impl->ui.setToolBarActionOrder(ids);
    }
    return 0;
}

/// Reads argument 1 as { English text = replacement }. Keys must be strings
/// and values strings — a number would be a tr() source text that can never
/// match, so refusing it here is friendlier than a dialog that stays English.
int luaSetWidgetTexts(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    luaL_checktype(L, 1, LUA_TTABLE);
    QHash<QString, QString> texts;
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        if (!lua_isstring(L, -2) || !lua_isstring(L, -1)) {
            lua_pop(L, 2);
            return luaL_error(L, "ide.ui.setWidgetTexts expects string keys "
                                 "and string values");
        }
        texts.insert(QString::fromUtf8(lua_tostring(L, -2)),
                     QString::fromUtf8(lua_tostring(L, -1)));
        lua_pop(L, 1);  // pop the value, leave the key for lua_next
    }
    lua_pushboolean(L, impl != nullptr && impl->ui.setWidgetTexts(texts) ? 1 : 0);
    return 1;
}

// --- ide.settings: JSON <-> Lua ------------------------------------------
//
// The services boundary speaks JSON text (see IdeServices' settings block).
// A script must not have to: `ide.settings.get("files.longLineMode")` returns
// the Lua string "scroll", not the five characters `"scroll"`.

/// Deepest nesting a converted value may have. A settings document is three
/// levels deep at most; the limit exists so a script that builds a self-
/// referential table cannot make the converter recurse forever.
constexpr int kMaxSettingDepth = 32;

/// The single JSON value `text` spells. QJsonDocument only parses objects and
/// arrays at the top level, so a bare scalar is wrapped in an array and
/// unwrapped again; a text that is not exactly one value yields undefined,
/// which every caller here treats as "nothing to convert".
QJsonValue parseJsonValue(const QString& text)
{
    if (text.isEmpty()) {
        return QJsonValue(QJsonValue::Undefined);
    }
    const QByteArray wrapped = QByteArray("[") + text.toUtf8() + "]";
    const QJsonDocument document = QJsonDocument::fromJson(wrapped);
    if (!document.isArray() || document.array().size() != 1) {
        return QJsonValue(QJsonValue::Undefined);
    }
    return document.array().at(0);
}

/// One JSON value as compact JSON text, or an empty string for undefined.
QString compactJson(const QJsonValue& value)
{
    if (value.isUndefined()) {
        return {};
    }
    const QByteArray text =
        QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(text.mid(1, text.size() - 2));
}

/// Whether a table is a Lua array: its keys are exactly 1..n. An empty table
/// counts as one (an empty list), because there is nothing in it to say
/// otherwise — that is the one ambiguity JSON has, and "[]" is the reading
/// that round-trips.
bool isLuaArray(lua_State* L, int index)
{
    const lua_Unsigned length = lua_rawlen(L, index);
    lua_pushnil(L);
    int count = 0;
    while (lua_next(L, index) != 0) {
        lua_pop(L, 1);  // the value; the key stays for lua_next
        ++count;
    }
    if (count == 0) {
        return true;
    }
    // A table with named keys on top of a sequence is a map: JSON cannot hold
    // both, and dropping either half would silently lose data.
    return static_cast<lua_Unsigned>(count) == length;
}

/// Convert the Lua value at `index` into a JSON value. Returns false, leaving
/// the stack as it found it, when the value is something JSON cannot hold (a
/// function, a userdata, a table with non-string keys) or nests too deep.
bool luaValueToJson(lua_State* L, int index, int depth, QJsonValue& out)
{
    if (depth > kMaxSettingDepth) {
        return false;
    }
    switch (lua_type(L, index)) {
    case LUA_TNIL:
        out = QJsonValue::Null;
        return true;
    case LUA_TBOOLEAN:
        out = QJsonValue(lua_toboolean(L, index) != 0);
        return true;
    case LUA_TNUMBER:
        // Qt writes a whole double without a decimal point, so 30 stays 30.
        out = QJsonValue(lua_tonumber(L, index));
        return true;
    case LUA_TSTRING: {
        size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        out = QJsonValue(
            QString::fromUtf8(text, static_cast<qsizetype>(length)));
        return true;
    }
    case LUA_TTABLE: {
        const int absolute = lua_absindex(L, index);
        if (isLuaArray(L, absolute)) {
            const lua_Unsigned length = lua_rawlen(L, absolute);
            QJsonArray result;
            for (lua_Unsigned i = 1; i <= length; ++i) {
                lua_rawgeti(L, absolute, static_cast<lua_Integer>(i));
                QJsonValue item;
                const bool ok = luaValueToJson(L, -1, depth + 1, item);
                lua_pop(L, 1);
                if (!ok) {
                    return false;
                }
                result.append(item);
            }
            out = result;
            return true;
        }
        QJsonObject result;
        lua_pushnil(L);
        while (lua_next(L, absolute) != 0) {
            // A non-string key has no JSON spelling; refusing beats inventing
            // one, and the caller sees a Lua error rather than a half-written
            // setting.
            if (lua_type(L, -2) != LUA_TSTRING) {
                lua_pop(L, 2);  // key and value
                return false;
            }
            size_t keyLength = 0;
            const char* key = lua_tolstring(L, -2, &keyLength);
            const QString name =
                QString::fromUtf8(key, static_cast<qsizetype>(keyLength));
            QJsonValue item;
            const bool ok = luaValueToJson(L, -1, depth + 1, item);
            lua_pop(L, 1);  // the value; the key stays for lua_next
            if (!ok) {
                lua_pop(L, 1);  // the key, so lua_next never sees it again
                return false;
            }
            result.insert(name, item);
        }
        out = result;
        return true;
    }
    default:
        return false;
    }
}

/// Push one JSON value as the Lua value a script expects. Numbers that are
/// whole come back as Lua integers, so `autoSaveSeconds` is usable in
/// arithmetic without a silent float round-trip.
void pushJsonValueAsLua(lua_State* L, const QJsonValue& value, int depth)
{
    if (depth > kMaxSettingDepth) {
        lua_pushnil(L);
        return;
    }
    switch (value.type()) {
    case QJsonValue::Null:
    case QJsonValue::Undefined:
        lua_pushnil(L);
        return;
    case QJsonValue::Bool:
        lua_pushboolean(L, value.toBool() ? 1 : 0);
        return;
    case QJsonValue::Double: {
        const double number = value.toDouble();
        if (number == static_cast<double>(static_cast<qint64>(number))
            && qAbs(number) < 9.0e15) {
            lua_pushinteger(L, static_cast<lua_Integer>(number));
        } else {
            lua_pushnumber(L, number);
        }
        return;
    }
    case QJsonValue::String: {
        const QByteArray utf8 = value.toString().toUtf8();
        lua_pushlstring(L, utf8.constData(),
                        static_cast<size_t>(utf8.size()));
        return;
    }
    case QJsonValue::Array: {
        const QJsonArray array = value.toArray();
        lua_createtable(L, static_cast<int>(array.size()), 0);
        int position = 1;
        for (const QJsonValue& item : array) {
            pushJsonValueAsLua(L, item, depth + 1);
            lua_rawseti(L, -2, position++);
        }
        return;
    }
    case QJsonValue::Object: {
        const QJsonObject object = value.toObject();
        lua_createtable(L, 0, static_cast<int>(object.size()));
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            const QByteArray key = it.key().toUtf8();
            lua_pushlstring(L, key.constData(),
                            static_cast<size_t>(key.size()));
            pushJsonValueAsLua(L, it.value(), depth + 1);
            lua_rawset(L, -3);
        }
        return;
    }
    }
    lua_pushnil(L);
}

/// Push the JSON value `text` spells onto the Lua stack. An empty string
/// (the host's "no such key") pushes nil, which is what a script reading a
/// missing setting expects.
void pushJsonAsLua(lua_State* L, const QString& text, int depth)
{
    if (text.isEmpty()) {
        lua_pushnil(L);
        return;
    }
    pushJsonValueAsLua(L, parseJsonValue(text), depth);
}

int luaSettingKeys(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->settings.keys());
    }
    return pushIdArray(L, empty);
}

int luaSettingGet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* key = luaL_checkstring(L, 1);
    if (impl == nullptr) {
        lua_pushnil(L);
        return 1;
    }
    pushJsonAsLua(L, QString::fromUtf8(impl->settings.json(key)), 0);
    return 1;
}

int luaSettingSet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* key = luaL_checkstring(L, 1);
    if (impl == nullptr) {
        lua_pushboolean(L, 0);
        return 1;
    }
    QJsonValue value;
    if (!luaValueToJson(L, 2, 0, value)) {
        return luaL_error(L,
                          "ide.settings.set: the value for %s is not "
                          "something JSON can hold (use nil, a boolean, a "
                          "number, a string, or a table of those)",
                          key);
    }
    const QByteArray json = compactJson(value).toUtf8();
    lua_pushboolean(L, impl->settings.setJson(key, json.constData()) ? 1 : 0);
    return 1;
}

int luaSettingClear(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* key = luaL_checkstring(L, 1);
    lua_pushboolean(L, impl != nullptr && impl->settings.clear(key) ? 1 : 0);
    return 1;
}

int luaSettingIsSet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* key = luaL_checkstring(L, 1);
    lua_pushboolean(L, impl != nullptr && impl->settings.isSet(key) ? 1 : 0);
    return 1;
}

int luaOutputChannelIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->output.channelIds());
    }
    return pushIdArray(L, empty);
}

int luaEditorOptionNames(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->editor.optionNames());
    }
    return pushIdArray(L, empty);
}

int luaLayoutIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->layout.ids());
    }
    return pushIdArray(L, empty);
}

int luaLayoutSizes(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* id = luaL_checkstring(L, 1);
    const std::vector<int> sizes =
        impl != nullptr ? impl->layout.sizes(id) : std::vector<int>();
    lua_createtable(L, static_cast<int>(sizes.size()), 0);
    int index = 1;
    for (const int size : sizes) {
        lua_pushinteger(L, size);
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

int luaLayoutSetSizes(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* id = luaL_checkstring(L, 1);
    if (!lua_istable(L, 2)) {
        return luaL_error(L, "ide.layout.setSizes expects a table of numbers");
    }
    if (impl == nullptr) {
        return 0;
    }
    std::vector<int> sizes;
    const lua_Unsigned length = lua_rawlen(L, 2);
    for (lua_Unsigned i = 1; i <= length; ++i) {
        lua_rawgeti(L, 2, static_cast<lua_Integer>(i));
        if (!lua_isnumber(L, -1)) {
            lua_pop(L, 1);
            return luaL_error(L,
                              "ide.layout.setSizes: entry %d of %s is not a "
                              "number",
                              static_cast<int>(i), id);
        }
        sizes.push_back(static_cast<int>(lua_tointeger(L, -1)));
        lua_pop(L, 1);
    }
    impl->layout.setSizes(id, sizes);
    return 0;
}

int luaStatusItemIds(lua_State* L)
{
    const std::vector<std::string> empty;
    if (LuaPlugin::Impl* impl = implOf(L)) {
        return pushIdArray(L, impl->status.itemIds());
    }
    return pushIdArray(L, empty);
}

/// `ide.status.addItem(id, text [, permanent])` -> the item's full id, or nil.
///
/// The host namespaces the id with the plugin's name so two scripts cannot
/// fight over one slot, which means the id a script passes in is not the id
/// it has to address afterwards. Handing the real one back is the only way a
/// script can restyle or remove its own item later without guessing at its
/// own file name. `permanent` defaults to true — the right-hand indicator
/// side is where a plugin's status usually belongs.
int luaStatusAddItem(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* id = luaL_checkstring(L, 1);
    const char* text = luaL_optstring(L, 2, "");
    const bool permanent =
        lua_isnoneornil(L, 3) ? true : (lua_toboolean(L, 3) != 0);
    if (impl == nullptr) {
        lua_pushnil(L);
        return 1;
    }
    const std::string full =
        impl->status.addItem(id, text, permanent)
            ? impl->status.pluginName.toStdString() + "." + id
            : std::string();
    if (full.empty()) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushlstring(L, full.data(), full.size());
    return 1;
}

/// Builds the whitelisted `ide` table for one state. The lambdas capture the
/// plugin's Impl: it is heap-allocated and outlives the Lua state (the state
/// is closed in releaseState(), before Impl itself goes away), so the pointer
/// stays valid for as long as any closure can be called.
void registerIdeApi(lua_State* L, LuaPlugin::Impl* impl)
{
    // The enumeration functions below are plain C functions, so they look
    // their Impl up in the registry instead of capturing it. Clear it again
    // on teardown with the rest of the state.
    lua_pushlightuserdata(L, const_cast<char*>(kImplRegistryKey));
    lua_pushlightuserdata(L, impl);
    lua_rawset(L, LUA_REGISTRYINDEX);

    luabridge::getGlobalNamespace(L)
        .beginNamespace("ide")
            .addFunction("log", [impl](lua_State* state) {
                logArguments(impl->log.services, state);
            })
            .beginNamespace("editor")
                .addFunction("activePath", [impl] {
                    return impl->editor.activePath();
                })
                .addFunction("text", [impl] { return impl->editor.text(); })
                .addFunction("setText", [impl](const std::string& value) {
                    impl->editor.setText(value);
                })
                .addFunction("insert", [impl](const std::string& value) {
                    impl->editor.insert(value);
                })
                .addFunction("gotoLine", [impl](int line) {
                    impl->editor.gotoLine(line);
                })
                .addFunction("fontFamily", [impl] {
                    return impl->editor.fontFamily();
                })
                .addFunction("fontSize", [impl] {
                    return impl->editor.fontSize();
                })
                .addFunction("setFont",
                             [impl](const std::string& family, double size) {
                                 impl->editor.setFont(family, size);
                             })
                .addFunction("background", [impl] {
                    return impl->editor.background();
                })
                .addFunction("foreground", [impl] {
                    return impl->editor.foreground();
                })
                .addFunction("setColors",
                             [impl](const std::string& background,
                                    const std::string& foreground) {
                                 impl->editor.setColors(background, foreground);
                             })
                .addFunction("optionNames",
                             static_cast<lua_CFunction>(&luaEditorOptionNames))
                .addFunction("option",
                             [impl](const std::string& name) {
                                 return impl->editor.option(name);
                             })
                .addFunction("setOption",
                             [impl](const std::string& name, bool enabled) {
                                 impl->editor.setOption(name, enabled);
                             })
            .endNamespace()
            .beginNamespace("ui")
                .addFunction("actionText", [impl](const std::string& id) {
                    return impl->ui.actionText(id);
                })
                .addFunction("setActionText",
                             [impl](const std::string& id,
                                    const std::string& text) {
                                 impl->ui.setActionText(id, text);
                             })
                .addFunction("menuTitle", [impl](const std::string& id) {
                    return impl->ui.menuTitle(id);
                })
                .addFunction("setMenuTitle",
                             [impl](const std::string& id,
                                    const std::string& title) {
                                 impl->ui.setMenuTitle(id, title);
                             })
                .addFunction("setActionIcon",
                             [impl](const std::string& id,
                                    const std::string& iconFile) {
                                 impl->ui.setActionIcon(id, iconFile);
                             })
                .addFunction("restoreActionIcon",
                             [impl](const std::string& id) {
                                 impl->ui.restoreActionIcon(id);
                             })
                .addFunction("setActionVisible",
                             [impl](const std::string& id, bool visible) {
                                 impl->ui.setActionVisible(id, visible);
                             })
                .addFunction("actionVisible",
                             [impl](const std::string& id) {
                                 return impl->ui.actionVisible(id);
                             })
                // Structural additions. A script passes an id it can use
                // later with the setters above; the host prefixes it with
                // the plugin name so two plugins cannot collide.
                .addFunction("addMenu",
                             [impl](const std::string& id,
                                    const std::string& parentMenuId,
                                    const std::string& title) {
                                 return impl->ui.addMenu(id, parentMenuId,
                                                         title);
                             })
                .addFunction("addMenuItem",
                             [impl](const std::string& menuId,
                                    const std::string& id,
                                    const std::string& label,
                                    const std::string& shortcut,
                                    const luabridge::LuaRef& callback) {
                                 registerMenuItemCallback(
                                     impl->commands,
                                     "ide.ui.addMenuItem expects (menuId, id, "
                                     "label, shortcut, function)",
                                     menuId, id, label, shortcut, callback);
                             })
                .addFunction("addToolBarAction",
                             [impl](const std::string& id,
                                    const std::string& label,
                                    const std::string& iconFile,
                                    const luabridge::LuaRef& callback) {
                                 registerToolBarCallback(
                                     impl->commands,
                                     "ide.ui.addToolBarAction expects (id, "
                                     "label, iconFile, function)",
                                     id, label, iconFile, callback);
                             })
                .addFunction("addTextPanel",
                             [impl](const std::string& id,
                                    const std::string& title,
                                    const std::string& text) {
                                 return impl->ui.addTextPanel(id, title, text);
                             })
                .addFunction("setTextPanelText",
                             [impl](const std::string& panelId,
                                    const std::string& text) {
                                 return impl->ui.setTextPanelText(panelId, text);
                             })
                .addFunction("addDialogText",
                             [impl](const std::string& dialogId,
                                    const std::string& text) {
                                 return impl->ui.addDialogText(dialogId, text);
                             })
                .addFunction("removeWidgetTexts",
                             [impl] { impl->ui.removeWidgetTexts(); })
                .addFunction("actionShortcut",
                             [impl](const std::string& id) {
                                 return impl->ui.actionShortcut(id);
                             })
                .addFunction("setActionShortcut",
                             [impl](const std::string& id,
                                    const std::string& sequence) {
                                 impl->ui.setActionShortcut(id, sequence);
                             })
                .addFunction("actionToolTip",
                             [impl](const std::string& id) {
                                 return impl->ui.actionToolTip(id);
                             })
                .addFunction("setActionToolTip",
                             [impl](const std::string& id,
                                    const std::string& text) {
                                 impl->ui.setActionToolTip(id, text);
                             })
                // Enumeration. Registered as a plain Lua C function (not a
                // LuaBridge lambda) because LuaBridge3 has no std::vector
                // converter and a C function may push a table and return its
                // length — exactly the 1-based array `ipairs` needs. Being
                // inside the builder chain is what keeps the member writable:
                // once the chain closes, LuaBridge seals the namespace.
                .addFunction("actionIds", static_cast<lua_CFunction>(&luaActionIds))
                .addFunction("syntaxColors",
                             static_cast<lua_CFunction>(&luaSyntaxColors))
                .addFunction("setSyntaxColors",
                             static_cast<lua_CFunction>(&luaSetSyntaxColors))
                .addFunction("menuIds", static_cast<lua_CFunction>(&luaMenuIds))
                .addFunction("panelIds", static_cast<lua_CFunction>(&luaPanelIds))
                .addFunction("panelVisible",
                             [impl](const std::string& id) {
                                 return impl->ui.panelVisible(id);
                             })
                .addFunction("setPanelVisible",
                             [impl](const std::string& id, bool visible) {
                                 impl->ui.setPanelVisible(id, visible);
                             })
                .addFunction("menuBarIds",
                             static_cast<lua_CFunction>(&luaMenuBarIds))
                .addFunction("setMenuBarOrder",
                             static_cast<lua_CFunction>(&luaSetMenuBarOrder))
                .addFunction("toolBarActionIds",
                             static_cast<lua_CFunction>(&luaToolBarActionIds))
                .addFunction("setToolBarActionOrder",
                             static_cast<lua_CFunction>(&luaSetToolBarActionOrder))
                .addFunction("setWidgetTexts",
                             static_cast<lua_CFunction>(&luaSetWidgetTexts))
            .endNamespace()
            .beginNamespace("output")
                .addFunction("channelIds",
                             static_cast<lua_CFunction>(&luaOutputChannelIds))
                .addFunction("openChannel",
                             [impl](const std::string& id,
                                    const std::string& title) {
                                 return impl->output.openChannel(id, title);
                             })
                .addFunction("append",
                             [impl](const std::string& id,
                                    const std::string& text) {
                                 impl->output.append(id, text);
                             })
                .addFunction("clearChannel",
                             [impl](const std::string& id) {
                                 impl->output.clearChannel(id);
                             })
                .addFunction("showChannel",
                             [impl](const std::string& id) {
                                 impl->output.showChannel(id);
                             })
                .addFunction("closeChannel",
                             [impl](const std::string& id) {
                                 impl->output.closeChannel(id);
                             })
            .endNamespace()
            .beginNamespace("settings")
                // Registered as plain Lua C functions: the values they move
                // are JSON text on the host side and native Lua values on
                // the script side, and neither has a LuaBridge converter.
                .addFunction("keys", static_cast<lua_CFunction>(&luaSettingKeys))
                .addFunction("get", static_cast<lua_CFunction>(&luaSettingGet))
                .addFunction("set", static_cast<lua_CFunction>(&luaSettingSet))
                .addFunction("clear", static_cast<lua_CFunction>(&luaSettingClear))
                .addFunction("isSet", static_cast<lua_CFunction>(&luaSettingIsSet))
            .endNamespace()
            .beginNamespace("layout")
                .addFunction("ids", static_cast<lua_CFunction>(&luaLayoutIds))
                .addFunction("sizes",
                             static_cast<lua_CFunction>(&luaLayoutSizes))
                .addFunction("setSizes",
                             static_cast<lua_CFunction>(&luaLayoutSetSizes))
                .addFunction("tabPosition",
                             [impl] { return impl->layout.tabPosition(); })
                .addFunction("setTabPosition",
                             [impl](const std::string& position) {
                                 impl->layout.setTabPosition(position);
                             })
            .endNamespace()
            .beginNamespace("view")
                // Read-only snapshots of the views a plugin previously had no
                // way to see. JSON text, like settings: no model pointer
                // crosses the Lua boundary.
                .addFunction("projectTree", [impl] {
                    return impl->services->projectTreeJson().toStdString();
                })
                .addFunction("outline", [impl] {
                    return impl->services->outlineJson().toStdString();
                })
                .addFunction("classBrowser", [impl] {
                    return impl->services->classBrowserJson().toStdString();
                })
                .addFunction("tabTitles",
                             static_cast<lua_CFunction>(&luaViewTabTitles))
                .addFunction("setTabTitle",
                             [impl](int index, const std::string& title) {
                                 return impl->services->setTabTitle(
                                     index, QString::fromStdString(title));
                             })
                .addFunction("moveTab", [impl](int from, int to) {
                    return impl->services->moveTab(from, to);
                })
                .addFunction("completion", [impl] {
                    return impl->services->completionStateJson().toStdString();
                })
                .addFunction("debugger", [impl] {
                    return impl->services->debuggerStateJson().toStdString();
                })
                .addFunction("findBarVisible", [impl] {
                    return impl->services->findBarVisible();
                })
                .addFunction("findQuery", [impl] {
                    return impl->services->findQuery().toStdString();
                })
                .addFunction("setFindQuery",
                             [impl](const std::string& query) {
                                 return impl->services->setFindQuery(
                                     QString::fromStdString(query));
                             })
                .addFunction("breadcrumbs",
                             static_cast<lua_CFunction>(&luaViewBreadcrumbs))
                .addFunction("encoding", [impl] {
                    return impl->services->activeEncoding().toStdString();
                })
                .addFunction("setEncoding",
                             [impl](const std::string& encoding) {
                                 return impl->services->setActiveEncoding(
                                     QString::fromStdString(encoding));
                             })
                .addFunction("lineEnding", [impl] {
                    return impl->services->activeLineEnding().toStdString();
                })
                .addFunction("setLineEnding",
                             [impl](const std::string& lineEnding) {
                                 return impl->services->setActiveLineEnding(
                                     QString::fromStdString(lineEnding));
                             })
            .endNamespace()
            .beginNamespace("status")
                .addFunction("itemIds",
                             static_cast<lua_CFunction>(&luaStatusItemIds))
                .addFunction("itemText",
                             [impl](const std::string& id) {
                                 return impl->status.itemText(id);
                             })
                .addFunction("setItemText",
                             [impl](const std::string& id,
                                    const std::string& text) {
                                 impl->status.setItemText(id, text);
                             })
                .addFunction("itemVisible",
                             [impl](const std::string& id) {
                                 return impl->status.itemVisible(id);
                             })
                .addFunction("setItemVisible",
                             [impl](const std::string& id, bool visible) {
                                 impl->status.setItemVisible(id, visible);
                             })
                .addFunction("barVisible",
                             [impl] { return impl->status.barVisible(); })
                .addFunction("setBarVisible",
                             [impl](bool visible) {
                                 impl->status.setBarVisible(visible);
                             })
                .addFunction("message",
                             [impl] { return impl->status.message(); })
                .addFunction("show",
                             [impl](const std::string& text, int timeoutMs) {
                                 impl->status.show(text, timeoutMs);
                             })
                .addFunction("clear", [impl] { impl->status.clear(); })
                .addFunction("addItem",
                             static_cast<lua_CFunction>(&luaStatusAddItem))
                .addFunction("removeItem",
                             [impl](const std::string& id) {
                                 impl->status.removeItem(id);
                             })
            .endNamespace()
            .beginNamespace("commands")
                .addFunction("register",
                             [impl](const std::string& id,
                                    const std::string& label,
                                    const luabridge::LuaRef& callback) {
                                 registerCommandCallback(
                                     impl->commands,
                                     "ide.commands.register expects "
                                     "(id, label, function)",
                                     std::string(), id, label, callback);
                             })
                .addFunction("registerShortcut",
                             [impl](const std::string& shortcut,
                                    const std::string& id,
                                    const std::string& label,
                                    const luabridge::LuaRef& callback) {
                                 registerCommandCallback(
                                     impl->commands,
                                     "ide.commands.registerShortcut expects "
                                     "(shortcut, id, label, function)",
                                     shortcut, id, label, callback);
                             })
                .addFunction("registerIn",
                             [impl](const std::string& menuId,
                                    const std::string& id,
                                    const std::string& label,
                                    const std::string& shortcut,
                                    const luabridge::LuaRef& callback) {
                                 if (!impl->commands.active
                                     || impl->commands.services == nullptr) {
                                     return;
                                 }
                                 impl->commands.registerInInternal(
                                     menuId, shortcut, id, label,
                                     callbackReference(
                                         "ide.commands.registerIn expects "
                                         "(menuId, id, label, shortcut, "
                                         "function)",
                                         callback));
                             })
            .endNamespace()
            .beginNamespace("snippets")
                .addFunction("register",
                             [impl](const std::string& id,
                                    const std::string& body) {
                                 impl->snippets.registerSnippet(id, body);
                             })
            .endNamespace()
        .endNamespace();
}

/// Reads plugin.<field> from the executed script, with a fallback.
QString metaString(lua_State* L, const char* field, const QString& fallback)
{
    lua_getglobal(L, "plugin");
    QString value = fallback;
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, field);
        if (const char* text = lua_tostring(L, -1)) {
            value = QString::fromUtf8(text);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return value;
}

}  // namespace

// ---------------------------------------------------------------------------
// Binding object implementations
// ---------------------------------------------------------------------------
std::string EditorApi::fontFamily() const
{
    return services != nullptr ? services->editorFontFamily().toStdString()
                               : std::string();
}

double EditorApi::fontSize() const
{
    return services != nullptr ? services->editorFontPointSize() : 0.0;
}

std::string EditorApi::background() const
{
    return services != nullptr
               ? services->editorBackground().name(QColor::HexRgb).toStdString()
               : std::string();
}

std::string EditorApi::foreground() const
{
    return services != nullptr
               ? services->editorForeground().name(QColor::HexRgb).toStdString()
               : std::string();
}

void EditorApi::setColors(const std::string& background,
                          const std::string& foreground)
{
    if (services == nullptr) {
        return;
    }
    const QColor bg(QString::fromStdString(background));
    const QColor fg(QString::fromStdString(foreground));
    if (!bg.isValid() && !fg.isValid()) {
        return;
    }
    if (undo != nullptr && !undo->haveColorSnapshot) {
        undo->backgroundBefore = services->editorBackground();
        undo->foregroundBefore = services->editorForeground();
        undo->haveColorSnapshot = true;
    }
    services->setEditorColors(bg, fg);
}

std::vector<std::string> EditorApi::optionNames() const
{
    std::vector<std::string> result;
    if (services == nullptr) {
        return result;
    }
    const QStringList names = services->editorOptionNames();
    result.reserve(static_cast<size_t>(names.size()));
    for (const QString& name : names) {
        result.push_back(name.toStdString());
    }
    return result;
}

bool EditorApi::option(const std::string& name) const
{
    return services != nullptr
           && services->editorOption(QString::fromStdString(name));
}

void EditorApi::setOption(const std::string& name, bool enabled)
{
    if (services == nullptr) {
        return;
    }
    const QString optionName = QString::fromStdString(name);
    if (undo != nullptr && !undo->editorOptionsBefore.contains(optionName)) {
        undo->editorOptionsBefore.insert(optionName,
                                         services->editorOption(optionName));
    }
    services->setEditorOption(optionName, enabled);
}

void EditorApi::setFont(const std::string& family, double size)
{
    if (services == nullptr) {
        return;
    }
    if (undo != nullptr && !undo->haveFontSnapshot) {
        undo->fontFamilyBefore = services->editorFontFamily();
        undo->fontSizeBefore = services->editorFontPointSize();
        undo->haveFontSnapshot = true;
    }
    services->setEditorFont(QString::fromStdString(family), size);
}

std::string EditorApi::activePath() const
{
    return services != nullptr ? services->activeEditorPath().toStdString()
                               : std::string();
}

std::string EditorApi::text() const
{
    return services != nullptr ? services->editorText().toStdString()
                               : std::string();
}

void EditorApi::setText(const std::string& value)
{
    if (services == nullptr) {
        return;
    }
    if (undo != nullptr && !undo->haveEditorSnapshot) {
        // Snapshot once, before the first write. Restoring is conditional on
        // the buffer still holding what this script left, so a user edit made
        // afterwards is never overwritten.
        undo->editorPathBefore = services->activeEditorPath();
        undo->editorTextBefore = services->editorText();
        undo->haveEditorSnapshot = true;
    }
    services->setEditorText(QString::fromStdString(value));
    if (undo != nullptr && undo->haveEditorSnapshot) {
        undo->editorTextAfter = services->editorText();
    }
}

void EditorApi::insert(const std::string& value)
{
    if (services == nullptr) {
        return;
    }
    if (undo != nullptr && !undo->haveEditorSnapshot) {
        undo->editorPathBefore = services->activeEditorPath();
        undo->editorTextBefore = services->editorText();
        undo->haveEditorSnapshot = true;
    }
    services->insertAtCursor(QString::fromStdString(value));
    if (undo != nullptr && undo->haveEditorSnapshot) {
        undo->editorTextAfter = services->editorText();
    }
}

void EditorApi::gotoLine(int line)
{
    if (services != nullptr) {
        services->gotoLine(line);
    }
}

std::string UiApi::actionText(const std::string& id) const
{
    return services != nullptr
               ? services->actionText(QString::fromStdString(id)).toStdString()
               : std::string();
}

void UiApi::setActionText(const std::string& id, const std::string& text)
{
    if (services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    if (undo != nullptr) {
        undo->noteActionText(key, services->actionText(key));
    }
    services->setActionText(key, QString::fromStdString(text));
}

std::string UiApi::menuTitle(const std::string& id) const
{
    return services != nullptr
               ? services->menuTitle(QString::fromStdString(id)).toStdString()
               : std::string();
}

void UiApi::setMenuTitle(const std::string& id, const std::string& title)
{
    if (services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    if (undo != nullptr) {
        undo->noteMenuTitle(key, services->menuTitle(key));
    }
    services->setMenuTitle(key, QString::fromStdString(title));
}

std::vector<std::string> UiApi::actionIds() const
{
    std::vector<std::string> ids;
    if (services == nullptr) {
        return ids;
    }
    const QStringList list = services->actionIds();
    ids.reserve(static_cast<size_t>(list.size()));
    for (const QString& id : list) {
        ids.push_back(id.toStdString());
    }
    return ids;
}

std::vector<std::string> UiApi::menuIds() const
{
    std::vector<std::string> ids;
    if (services == nullptr) {
        return ids;
    }
    const QStringList list = services->menuIds();
    ids.reserve(static_cast<size_t>(list.size()));
    for (const QString& id : list) {
        ids.push_back(id.toStdString());
    }
    return ids;
}

void UiApi::setActionIcon(const std::string& id, const std::string& iconFile)
{
    if (services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    QString file = QString::fromStdString(iconFile);
    // Relative paths are the norm (a plugin ships its own icons); resolve
    // them against the script's directory so the host does not depend on
    // the process working directory.
    if (!file.isEmpty() && QFileInfo(file).isRelative() && !scriptDir.isEmpty()) {
        file = QDir(scriptDir).filePath(file);
    }
    if (undo != nullptr) {
        // Note "an icon was set", not the old value: the host holds the
        // original QIcon, and undoing means asking it to put that back.
        undo->noteIcon(key);
    }
    services->setActionIcon(key, file);
}

void UiApi::restoreActionIcon(const std::string& id)
{
    if (services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    services->restoreActionIcon(key);
}

bool UiApi::actionVisible(const std::string& id) const
{
    return services != nullptr
           && services->actionVisible(QString::fromStdString(id));
}

std::string UiApi::addMenu(const std::string& id,
                           const std::string& parentMenuId,
                           const std::string& title)
{
    if (services == nullptr) {
        return {};
    }
    return services
        ->addMenu(pluginName, QString::fromStdString(id),
                  QString::fromStdString(parentMenuId),
                  QString::fromStdString(title))
        .toStdString();
}

std::string UiApi::addTextPanel(const std::string& id,
                                const std::string& title,
                                const std::string& text)
{
    if (services == nullptr) {
        return {};
    }
    return services
        ->addTextPanel(pluginName, QString::fromStdString(id),
                       QString::fromStdString(title),
                       QString::fromStdString(text))
        .toStdString();
}

bool UiApi::setTextPanelText(const std::string& panelId,
                             const std::string& text)
{
    return services != nullptr
           && services->setTextPanelText(QString::fromStdString(panelId),
                                         QString::fromStdString(text));
}

bool UiApi::addDialogText(const std::string& dialogId,
                          const std::string& text)
{
    return services != nullptr
           && services->addDialogText(pluginName,
                                      QString::fromStdString(dialogId),
                                      QString::fromStdString(text));
}

void UiApi::removeWidgetTexts()
{
    if (services != nullptr) {
        services->removeWidgetTexts(pluginName);
    }
    // The script withdrew the map itself; do not schedule a second withdrawal
    // at unload.
    if (undo != nullptr) {
        undo->widgetTextOwners.removeAll(pluginName);
    }
}

QHash<QString, QColor> UiApi::syntaxColors() const
{
    return services != nullptr ? services->syntaxColors()
                               : QHash<QString, QColor>();
}

void UiApi::setSyntaxColors(const QHash<QString, QColor>& colors)
{
    if (services == nullptr || colors.isEmpty()) {
        return;
    }
    if (undo != nullptr && !undo->haveSyntaxSnapshot) {
        // Snapshot before the first change: the restore has to put back the
        // table as a whole, since a theme is a set of colours, not one value.
        undo->syntaxColorsBefore = services->syntaxColors();
        undo->haveSyntaxSnapshot = true;
    }
    services->setSyntaxColors(colors);
}

std::vector<std::string> UiApi::panelIds() const
{
    std::vector<std::string> ids;
    if (services == nullptr) {
        return ids;
    }
    const QStringList list = services->panelIds();
    ids.reserve(static_cast<size_t>(list.size()));
    for (const QString& id : list) {
        ids.push_back(id.toStdString());
    }
    return ids;
}

bool UiApi::panelVisible(const std::string& id) const
{
    return services != nullptr
               ? services->panelVisible(QString::fromStdString(id))
               : false;
}

void UiApi::setPanelVisible(const std::string& id, bool visible)
{
    if (services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    if (undo != nullptr && !undo->panelVisibilitySeen.contains(key)) {
        undo->panelVisibilitySeen.insert(key);
        undo->panelVisibility.append(
            UiTextUndo::BoolEntry{key, services->panelVisible(key)});
    }
    services->setPanelVisible(key, visible);
}

std::vector<std::string> UiApi::menuBarIds() const
{
    std::vector<std::string> ids;
    if (services == nullptr) {
        return ids;
    }
    const QStringList list = services->menuBarIds();
    ids.reserve(static_cast<size_t>(list.size()));
    for (const QString& id : list) {
        ids.push_back(id.toStdString());
    }
    return ids;
}

void UiApi::setMenuBarOrder(const std::vector<std::string>& ids)
{
    if (services == nullptr) {
        return;
    }
    QStringList order;
    order.reserve(static_cast<int>(ids.size()));
    for (const std::string& id : ids) {
        order.append(QString::fromStdString(id));
    }
    if (order.isEmpty()) {
        return;
    }
    // Snapshot before the first change, whole: the restore puts the bar back
    // in one call, and a plugin that reorders it twice changed one thing.
    if (undo != nullptr && !undo->haveMenuBarOrder) {
        undo->menuBarOrderBefore = services->menuBarIds();
        undo->haveMenuBarOrder = true;
    }
    services->setMenuBarOrder(order);
}

std::vector<std::string> UiApi::toolBarActionIds() const
{
    std::vector<std::string> ids;
    if (services == nullptr) {
        return ids;
    }
    const QStringList list = services->toolBarActionIds();
    ids.reserve(static_cast<size_t>(list.size()));
    for (const QString& id : list) {
        ids.push_back(id.toStdString());
    }
    return ids;
}

void UiApi::setToolBarActionOrder(const std::vector<std::string>& ids)
{
    if (services == nullptr) {
        return;
    }
    QStringList order;
    order.reserve(static_cast<int>(ids.size()));
    for (const std::string& id : ids) {
        order.append(QString::fromStdString(id));
    }
    if (order.isEmpty()) {
        return;
    }
    if (undo != nullptr && !undo->haveToolBarOrder) {
        undo->toolBarOrderBefore = services->toolBarActionIds();
        undo->haveToolBarOrder = true;
    }
    services->setToolBarActionOrder(order);
}

bool UiApi::setWidgetTexts(const QHash<QString, QString>& texts)
{
    if (services == nullptr || pluginName.isEmpty() || texts.isEmpty()) {
        return false;
    }
    if (!services->setWidgetTexts(pluginName, texts)) {
        return false;
    }
    if (undo != nullptr && !undo->widgetTextOwners.contains(pluginName)) {
        undo->widgetTextOwners.append(pluginName);
    }
    return true;
}

std::string UiApi::actionShortcut(const std::string& id) const
{
    return services != nullptr
               ? services->actionShortcut(QString::fromStdString(id))
                     .toStdString()
               : std::string();
}

void UiApi::setActionShortcut(const std::string& id,
                              const std::string& sequence)
{
    if (services == nullptr) {
        return;
    }
    const QString actionId = QString::fromStdString(id);
    if (undo != nullptr) {
        // Journaled before the write, and every time: a chain of rebinds has
        // to unwind back through all of them.
        undo->noteActionShortcut(actionId, services->actionShortcut(actionId));
    }
    services->setActionShortcut(actionId, QString::fromStdString(sequence));
}

std::string UiApi::actionToolTip(const std::string& id) const
{
    return services != nullptr
               ? services->actionToolTip(QString::fromStdString(id))
                     .toStdString()
               : std::string();
}

void UiApi::setActionToolTip(const std::string& id, const std::string& text)
{
    if (services == nullptr) {
        return;
    }
    const QString actionId = QString::fromStdString(id);
    if (undo != nullptr) {
        undo->noteActionToolTip(actionId, services->actionToolTip(actionId));
    }
    services->setActionToolTip(actionId, QString::fromStdString(text));
}

void UiApi::setActionVisible(const std::string& id, bool visible)
{
    if (services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    // Ask before writing: visibility has a getter now, so the journal holds
    // the real prior state rather than assuming "visible". A script that
    // shows a hidden action is undone by hiding it again.
    if (undo != nullptr) {
        undo->noteVisible(key, services->actionVisible(key));
    }
    services->setActionVisible(key, visible);
}

std::vector<std::string> SettingsApi::keys() const
{
    std::vector<std::string> result;
    if (services == nullptr) {
        return result;
    }
    const QStringList keys = services->settingKeys();
    result.reserve(static_cast<size_t>(keys.size()));
    for (const QString& key : keys) {
        result.push_back(key.toStdString());
    }
    return result;
}

bool SettingsApi::isSet(const std::string& key) const
{
    return services != nullptr
           && services->settingIsSet(QString::fromStdString(key));
}

std::string SettingsApi::json(const std::string& key) const
{
    if (services == nullptr) {
        return {};
    }
    return services->settingValue(QString::fromStdString(key)).toStdString();
}

bool SettingsApi::setJson(const std::string& key, const std::string& json)
{
    if (services == nullptr) {
        return false;
    }
    const QString settingKey = QString::fromStdString(key);
    // Journal before writing, and only the first write per key: the unwind
    // has to reach the state from before the script ran, not the script's own
    // earlier attempt. "Was it set?" and "what did it say?" are both asked
    // now, because after the write the answer to the first is always yes.
    if (undo != nullptr) {
        undo->noteSetting(settingKey, services->settingValue(settingKey),
                          services->settingIsSet(settingKey));
    }
    return services->setSettingValue(settingKey, QString::fromStdString(json));
}

bool SettingsApi::clear(const std::string& key)
{
    if (services == nullptr) {
        return false;
    }
    const QString settingKey = QString::fromStdString(key);
    if (undo != nullptr) {
        undo->noteSetting(settingKey, services->settingValue(settingKey),
                          services->settingIsSet(settingKey));
    }
    return services->clearSettingValue(settingKey);
}

// --- ide.layout -------------------------------------------------------------

std::vector<std::string> LayoutApi::ids() const
{
    std::vector<std::string> result;
    if (services == nullptr) {
        return result;
    }
    const QStringList ids = services->layoutIds();
    result.reserve(static_cast<size_t>(ids.size()));
    for (const QString& id : ids) {
        result.push_back(id.toStdString());
    }
    return result;
}

std::vector<int> LayoutApi::sizes(const std::string& id) const
{
    std::vector<int> result;
    if (services == nullptr) {
        return result;
    }
    const QList<int> sizes = services->layoutSizes(QString::fromStdString(id));
    result.reserve(static_cast<size_t>(sizes.size()));
    for (const int size : sizes) {
        result.push_back(size);
    }
    return result;
}

void LayoutApi::setSizes(const std::string& id, const std::vector<int>& sizes)
{
    if (services == nullptr) {
        return;
    }
    const QString layoutId = QString::fromStdString(id);
    if (undo != nullptr && !undo->layoutSizesBefore.contains(layoutId)) {
        undo->layoutSizesBefore.insert(layoutId,
                                       services->layoutSizes(layoutId));
    }
    QList<int> list;
    list.reserve(static_cast<qsizetype>(sizes.size()));
    for (const int size : sizes) {
        list.append(size);
    }
    services->setLayoutSizes(layoutId, list);
}

std::string LayoutApi::tabPosition() const
{
    return services != nullptr ? services->sidePanelTabPosition().toStdString()
                               : std::string();
}

void LayoutApi::setTabPosition(const std::string& position)
{
    if (services == nullptr) {
        return;
    }
    if (undo != nullptr && undo->tabPositionBefore.isEmpty()) {
        undo->tabPositionBefore = services->sidePanelTabPosition();
    }
    services->setSidePanelTabPosition(QString::fromStdString(position));
}

// --- ide.output -------------------------------------------------------------

std::vector<std::string> OutputApi::channelIds() const
{
    std::vector<std::string> result;
    if (services == nullptr) {
        return result;
    }
    const QStringList ids = services->outputChannelIds();
    result.reserve(static_cast<size_t>(ids.size()));
    for (const QString& id : ids) {
        result.push_back(id.toStdString());
    }
    return result;
}

bool OutputApi::openChannel(const std::string& id, const std::string& title)
{
    if (services == nullptr) {
        return false;
    }
    const QString channelId = bareId(pluginName, QString::fromStdString(id));
    if (!services->openOutputChannel(pluginName, channelId,
                                     QString::fromStdString(title))) {
        return false;
    }
    if (undo != nullptr) {
        undo->openedOutputChannels.append(pluginName + QLatin1Char('.')
                                          + channelId);
    }
    return true;
}

void OutputApi::append(const std::string& id, const std::string& text)
{
    if (services == nullptr) {
        return;
    }
    const QString channelId = bareId(pluginName, QString::fromStdString(id));
    if (undo != nullptr) {
        const QString key = pluginName + QLatin1Char('.') + channelId;
        if (!undo->outputSnapshotKeys.contains(key)) {
            undo->outputSnapshotKeys.insert(key);
            undo->outputSnapshots.append(
                UiTextUndo::ChannelEntry{
                    key,
                    services->outputChannelContent(pluginName, channelId)});
        }
    }
    services->appendOutput(pluginName, channelId,
                           QString::fromStdString(text));
}

void OutputApi::clearChannel(const std::string& id)
{
    if (services == nullptr) {
        return;
    }
    const QString channelId = bareId(pluginName, QString::fromStdString(id));
    if (undo != nullptr) {
        const QString key = pluginName + QLatin1Char('.') + channelId;
        if (!undo->outputSnapshotKeys.contains(key)) {
            undo->outputSnapshotKeys.insert(key);
            undo->outputSnapshots.append(
                UiTextUndo::ChannelEntry{
                    key,
                    services->outputChannelContent(pluginName, channelId)});
        }
    }
    services->clearOutputChannel(pluginName, channelId);
}

void OutputApi::showChannel(const std::string& id)
{
    if (services == nullptr) {
        return;
    }
    services->showOutputChannel(pluginName,
                                bareId(pluginName,
                                       QString::fromStdString(id)));
}

void OutputApi::closeChannel(const std::string& id)
{
    if (services == nullptr) {
        return;
    }
    const QString channelId = bareId(pluginName, QString::fromStdString(id));
    const QString key = pluginName + QLatin1Char('.') + channelId;
    // Closing a channel the script opened means there is nothing left to
    // unwind; the unload pass must not try to close it a second time.
    if (undo != nullptr) {
        undo->openedOutputChannels.removeAll(key);
    }
    services->closeOutputChannel(pluginName, channelId);
}

// --- ide.status -------------------------------------------------------------

std::vector<std::string> StatusApi::itemIds() const
{
    std::vector<std::string> result;
    if (services == nullptr) {
        return result;
    }
    const QStringList ids = services->statusItemIds();
    result.reserve(static_cast<size_t>(ids.size()));
    for (const QString& id : ids) {
        result.push_back(id.toStdString());
    }
    return result;
}

std::string StatusApi::itemText(const std::string& id) const
{
    return services != nullptr
               ? services->statusItemText(QString::fromStdString(id))
                     .toStdString()
               : std::string();
}

void StatusApi::setItemText(const std::string& id, const std::string& text)
{
    if (services == nullptr) {
        return;
    }
    const QString itemId = QString::fromStdString(id);
    // Journaled before the write, and every time: two scripts restyling the
    // same item must unwind back through both, like the menu titles.
    if (undo != nullptr) {
        undo->noteStatusItemText(itemId, services->statusItemText(itemId));
    }
    services->setStatusItemText(itemId, QString::fromStdString(text));
}

bool StatusApi::itemVisible(const std::string& id) const
{
    return services != nullptr
           && services->statusItemVisible(QString::fromStdString(id));
}

void StatusApi::setItemVisible(const std::string& id, bool visible)
{
    if (services == nullptr) {
        return;
    }
    const QString itemId = QString::fromStdString(id);
    if (undo != nullptr && !visible) {
        // Only hiding is journaled: a plugin that shows something the user
        // had hidden would otherwise have its "restore" re-hide it.
        undo->noteStatusItemHidden(itemId);
    }
    services->setStatusItemVisible(itemId, visible);
}

bool StatusApi::barVisible() const
{
    return services != nullptr && services->statusBarVisible();
}

void StatusApi::setBarVisible(bool visible)
{
    if (services == nullptr) {
        return;
    }
    if (undo != nullptr && !undo->haveStatusBarSnapshot) {
        undo->statusBarVisibleBefore = services->statusBarVisible();
        undo->haveStatusBarSnapshot = true;
    }
    services->setStatusBarVisible(visible);
}

std::string StatusApi::message() const
{
    return services != nullptr ? services->statusMessage().toStdString()
                               : std::string();
}

void StatusApi::show(const std::string& text, int timeoutMs)
{
    if (services == nullptr) {
        return;
    }
    const QString message = QString::fromStdString(text);
    if (undo != nullptr) {
        undo->lastStatusMessage = message;
        undo->haveStatusMessage = true;
    }
    services->showStatusMessage(message, timeoutMs);
}

void StatusApi::clear()
{
    if (services == nullptr) {
        return;
    }
    // A script clearing its own message has nothing left to undo.
    if (undo != nullptr) {
        undo->haveStatusMessage = false;
    }
    services->clearStatusMessage();
}

bool StatusApi::addItem(const std::string& id, const std::string& text,
                        bool permanent)
{
    if (services == nullptr) {
        return false;
    }
    const QString itemId = QString::fromStdString(id);
    if (!services->addStatusItem(pluginName, itemId,
                                 QString::fromStdString(text), permanent)) {
        return false;
    }
    if (undo != nullptr) {
        undo->noteStatusItemAdded(pluginName + QLatin1Char('.') + itemId);
    }
    return true;
}

void StatusApi::removeItem(const std::string& id)
{
    if (services == nullptr) {
        return;
    }
    const QString itemId = bareId(pluginName, QString::fromStdString(id));
    const QString key = pluginName + QLatin1Char('.') + itemId;
    // Removing something the script added means there is nothing to restore;
    // the unload pass must not try to remove it a second time.
    if (undo != nullptr) {
        undo->addedStatusItems.removeAll(key);
    }
    services->removeStatusItem(pluginName, itemId);
}

void CommandApi::registerInternal(const std::string& shortcut,
                                  const std::string& id, const std::string& label,
                                  int callbackRef)
{
    if (!active || services == nullptr) {
        return;
    }
    callbacks.push_back(callbackRef);
    const size_t index = callbacks.size() - 1;
    services->registerCommand(pluginName, QString::fromStdString(id),
                              QString::fromStdString(label),
                              QString::fromStdString(shortcut),
                              [this, index] { trigger(index); });
}

void CommandApi::registerInInternal(const std::string& menuId,
                                    const std::string& shortcut,
                                    const std::string& id,
                                    const std::string& label, int callbackRef)
{
    if (!active || services == nullptr) {
        return;
    }
    callbacks.push_back(callbackRef);
    const size_t index = callbacks.size() - 1;
    services->registerCommandIn(pluginName, QString::fromStdString(menuId),
                                QString::fromStdString(id),
                                QString::fromStdString(label),
                                QString::fromStdString(shortcut),
                                [this, index] { trigger(index); });
}

void CommandApi::addMenuItemInternal(const std::string& menuId,
                                     const std::string& id,
                                     const std::string& label,
                                     const std::string& shortcut,
                                     int callbackRef)
{
    if (!active || services == nullptr) {
        return;
    }
    callbacks.push_back(callbackRef);
    const size_t index = callbacks.size() - 1;
    const bool added = services->addMenuItem(
        pluginName, QString::fromStdString(menuId),
        QString::fromStdString(id), QString::fromStdString(label),
        QString::fromStdString(shortcut), [this, index] { trigger(index); });
    if (!added) {
        callbacks.pop_back();
        if (sandbox != nullptr) {
            if (lua_State* L = sandbox->state()) {
                luaL_unref(L, LUA_REGISTRYINDEX, callbackRef);
            }
        }
    }
}

void CommandApi::addToolBarInternal(const std::string& id,
                                    const std::string& label,
                                    const std::string& iconFile,
                                    int callbackRef)
{
    if (!active || services == nullptr) {
        return;
    }
    callbacks.push_back(callbackRef);
    const size_t index = callbacks.size() - 1;
    QString file = QString::fromStdString(iconFile);
    if (!file.isEmpty() && QFileInfo(file).isRelative()
        && !scriptDir.isEmpty()) {
        file = QDir(scriptDir).filePath(file);
    }
    const bool added = services->addToolBarAction(
        pluginName, QString::fromStdString(id),
        QString::fromStdString(label), file,
        [this, index] { trigger(index); });
    if (!added) {
        callbacks.pop_back();
        if (sandbox != nullptr) {
            if (lua_State* L = sandbox->state()) {
                luaL_unref(L, LUA_REGISTRYINDEX, callbackRef);
            }
        }
    }
}

void CommandApi::trigger(size_t index)
{
    if (!active || services == nullptr || sandbox == nullptr
        || index >= callbacks.size()) {
        return;
    }
    lua_State* L = sandbox->state();
    if (L == nullptr) {
        return;
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, callbacks[index]);
    const int functionIndex = lua_gettop(L);
    const ExecutionResult result = sandbox->callFunction(functionIndex, 0);
    lua_pop(L, 1);  // the pushed reference
    if (!result.ok) {
        services->log(
            QStringLiteral("[Lua %1] %2").arg(pluginName, result.error));
    }
}

void SnippetApi::registerSnippet(const std::string& id, const std::string& body)
{
    if (!*active || services == nullptr) {
        return;
    }
    const QString key = QString::fromStdString(id);
    const QString text = QString::fromStdString(body);
    // The callback holds the lifetime token, not the plugin's storage: the
    // command registry may fire it long after the script was unloaded, and
    // it has to become a no-op rather than write through a dead plugin.
    services->registerCommand(
        pluginName, QStringLiteral("snippet.%1").arg(key), key, QString(),
        [services = this->services, alive = active, text] {
            if (!*alive || services == nullptr) {
                return;  // unloaded: nothing to insert into any more
            }
            services->insertAtCursor(text);
        });
}

// ---------------------------------------------------------------------------
// LuaPlugin
// ---------------------------------------------------------------------------
LuaPlugin::LuaPlugin(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

LuaPlugin::~LuaPlugin()
{
    if (impl_ != nullptr) {
        impl_->releaseState();
    }
}

QString LuaPlugin::name() const
{
    return name_;
}

QString LuaPlugin::version() const
{
    return version_;
}

QString LuaPlugin::publisher() const
{
    return publisher_;
}

bool LuaPlugin::initialize(::LightCpp::Plugin::IdeServices* /*services*/)
{
    // Services were wired at load time: the script needs `ide` as soon as
    // it runs, which is before the manager's initialize round-trip. Here we
    // only run the lifecycle hook.
    const ExecutionResult result = impl_->callLifecycle("onInit");
    if (!result.ok) {
        if (impl_->services != nullptr) {
            impl_->services->log(QStringLiteral("[Lua %1] onInit failed: %2")
                                     .arg(name_, result.error));
            // The script may have rewritten menu/action texts before
            // failing — put them back, or the IDE keeps showing a language
            // pack that is not actually loaded (and cannot be disabled,
            // since it never made it onto the plugin list).
            impl_->restoreUiTexts();
            // initialize() returning false drops this plugin (and its Lua
            // state with it); the commands the script registered capture
            // this Impl, so their menu entries must not outlive it.
            impl_->services->removePluginCommands(impl_->commands.pluginName);
            impl_->services->removeWidgetTexts(impl_->ui.pluginName);
        }
        return false;
    }
    return true;
}

void LuaPlugin::shutdown()
{
    impl_->callLifecycle("onShutdown");
    // The script is about to disappear: give the IDE its texts back.
    impl_->restoreUiTexts();
    impl_->releaseState();
}

// ---------------------------------------------------------------------------
// LuaPluginHost
// ---------------------------------------------------------------------------
LuaPluginHost::LoadResult LuaPluginHost::loadPlugin(
    const QString& filePath, ::LightCpp::Plugin::IdeServices* services,
    const SandboxLimits& limits)
{
    LoadResult result;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("cannot open the script");
        return result;
    }
    const QString code = QString::fromUtf8(file.readAll());
    const QFileInfo info(filePath);
    const QString stem = info.completeBaseName();

    auto impl = std::make_unique<LuaPlugin::Impl>();
    impl->services = services;
    impl->sandbox = std::make_unique<LuaSandbox>(limits);
    if (!impl->sandbox->valid()) {
        result.error = QStringLiteral("out of memory creating the Lua state");
        return result;
    }
    impl->log.services = services;
    impl->editor.services = services;
    impl->editor.undo = &impl->uiUndo;
    impl->ui.services = services;
    impl->ui.undo = &impl->uiUndo;
    impl->ui.pluginName = stem;
    impl->ui.scriptDir = info.absolutePath();
    impl->settings.services = services;
    impl->settings.undo = &impl->uiUndo;
    impl->status.services = services;
    impl->status.undo = &impl->uiUndo;
    impl->status.pluginName = stem;
    impl->layout.services = services;
    impl->layout.undo = &impl->uiUndo;
    impl->output.services = services;
    impl->output.undo = &impl->uiUndo;
    impl->output.pluginName = stem;
    impl->commands.services = services;
    impl->commands.sandbox = impl->sandbox.get();
    // Commands registered at load time carry the file name as their owner —
    // plugin.name is only known after the script has run.
    impl->commands.pluginName = stem;
    impl->commands.scriptDir = info.absolutePath();
    impl->snippets.services = services;
    impl->snippets.pluginName = stem;
    impl->sandbox->setPrintSink([impl = impl.get()](const QString& line) {
        // Loaded scripts run with or without services (a headless load is
        // legal), and every other ide.* entry point checks before it calls:
        // print has to as well, or the first print of such a script is a
        // null dereference.
        if (impl->services == nullptr) {
            return;
        }
        impl->services->log(QStringLiteral("[lua print] %1").arg(line));
    });

    registerIdeApi(impl->sandbox->state(), impl.get());

    // The "@" prefix makes Lua report error locations inside the file.
    const ExecutionResult run = impl->sandbox->runString(
        code, QStringLiteral("@%1").arg(info.absoluteFilePath()));
    if (!run.ok) {
        // The script may have rewritten menu/action texts before the error.
        if (services != nullptr) {
            impl->restoreUiTexts();
            // Commands registered mid-script capture `impl` internals that
            // die with this scope: the menu entries must go now or clicking
            // them would use freed memory.
            services->removePluginCommands(stem);
            services->removeWidgetTexts(stem);
        }
        result.error = QStringLiteral("script failed: %1").arg(run.error);
        return result;
    }

    lua_State* L = impl->sandbox->state();
    const QString name = metaString(L, "name", stem);
    const QString version = metaString(L, "version", QStringLiteral("0.0"));

    auto plugin = std::unique_ptr<LuaPlugin>(new LuaPlugin(std::move(impl)));
    plugin->name_ = name;
    plugin->version_ = version;
    plugin->publisher_ = metaString(L, "publisher", QString());
    result.plugin = std::move(plugin);
    return result;
}

QStringList LuaPluginHost::loadPluginsFromDirectory(
    const QString& directory, ::LightCpp::Plugin::IdeServices* services,
    ::LightCpp::Plugin::PluginManager* manager, const SandboxLimits& limits,
    const QStringList& disabledFileNames)
{
    QStringList errors;
    const QDir pluginDir(directory);
    const QStringList scripts =
        pluginDir.entryList({QStringLiteral("*.lua")}, QDir::Files,
                            QDir::Name | QDir::IgnoreCase);
    for (const QString& file : scripts) {
        // `disabledFileNames` are the bare file names of the disabled
        // scripts (the caller derives them from the plugins-directory-
        // relative disable list).
        if (disabledFileNames.contains(file, Qt::CaseInsensitive)) {
            continue;
        }
        const QString path = pluginDir.filePath(file);
        LoadResult loaded = loadPlugin(path, services, limits);
        if (!loaded.error.isEmpty()) {
            errors.append(QStringLiteral("%1: %2").arg(file, loaded.error));
            continue;
        }
        manager->registerPlugin(std::move(loaded.plugin), services, path);
    }
    return errors;
}

}  // namespace LightCpp::Lua
