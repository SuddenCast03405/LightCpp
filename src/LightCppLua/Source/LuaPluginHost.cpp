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
#include <QList>
#include <QMap>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

#include <memory>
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
class LogApi {
public:
    LogApi() : services(nullptr) {}
    ::LightCpp::Plugin::IdeServices* services;
};

class EditorApi {
public:
    EditorApi() : services(nullptr) {}
    std::string activePath() const;
    std::string text() const;
    void setText(const std::string& value);
    void insert(const std::string& value);
    void gotoLine(int line);

    std::string selection() const;
    int cursorLine() const;
    int cursorColumn() const;
    void setCursor(int line, int column);
    void replaceSelection(const std::string& value);
    int lineCount() const;
    std::string lineText(int line) const;
    bool setLineText(int line, const std::string& value);
    bool openFile(const std::string& path);
    bool save();
    bool close();
    /// Newline-separated, so the value crosses LuaBridge as a plain string.
    std::string openPaths() const;
    int activeTab() const;
    bool setActiveTab(int index);
    void setFont(const std::string& family, int pointSize);
    void setTheme(const QMap<QString, QString>& colors);
    void setSyntaxHighlighting(bool enabled);

    ::LightCpp::Plugin::IdeServices* services;
};

class CommandApi;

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
    QList<Entry> menuTitles;
    QList<Entry> actionTexts;

    void noteMenuTitle(const QString& id, const QString& original)
    {
        menuTitles.append(Entry{id, original});
    }
    void noteActionText(const QString& id, const QString& original)
    {
        actionTexts.append(Entry{id, original});
    }
};

class UiApi {
public:
    UiApi() : services(nullptr), commands(nullptr), undo(nullptr) {}
    std::string actionText(const std::string& id) const;
    void setActionText(const std::string& id, const std::string& text);
    std::string menuTitle(const std::string& id) const;
    void setMenuTitle(const std::string& id, const std::string& title);

    void setWidgetTexts(const QString& pluginName,
                        const QMap<QString, QString>& translations);
    std::string widgetText(const std::string& id) const;
    bool setWidgetText(const std::string& id, const std::string& text);
    bool setActionVisible(const std::string& id, bool visible);
    bool setActionEnabled(const std::string& id, bool enabled);
    bool setActionShortcut(const std::string& id, const std::string& shortcut);
    bool setMenuVisible(const std::string& id, bool visible);
    void showStatusMessage(const std::string& text, int timeoutMs);
    std::string addMenu(const std::string& pluginName,
                        const std::string& parentMenuId,
                        const std::string& title);
    bool addMenuItem(const std::string& pluginName, const std::string& menuId,
                     const std::string& id, const std::string& label,
                     const std::string& shortcut, int callbackRef);
    bool addToolBarAction(const std::string& pluginName, const std::string& id,
                          const std::string& label,
                          const std::string& iconName, int callbackRef);
    std::string addTextPanel(const std::string& pluginName,
                             const std::string& id, const std::string& title,
                             const std::string& text);
    bool setTextPanelText(const std::string& panelId,
                          const std::string& text);
    std::string addOutputChannel(const std::string& pluginName,
                                 const std::string& id,
                                 const std::string& title);
    bool appendOutput(const std::string& channelId, const std::string& text);
    bool showOutputChannel(const std::string& channelId);
    bool addEditorContextAction(const std::string& pluginName,
                                const std::string& id,
                                const std::string& label, int callbackRef);
    void showMessageDialog(const std::string& title,
                           const std::string& text);
    bool showStartupPage();
    bool startupPageVisible() const;
    void setStartupMessage(const std::string& pluginName,
                           const std::string& text);
    bool addStartupAction(const std::string& pluginName,
                          const std::string& id, const std::string& label,
                          int callbackRef);

    ::LightCpp::Plugin::IdeServices* services;
    CommandApi* commands = nullptr;
    /// Where the rewrites are recorded; owned by the plugin's Impl.
    UiTextUndo* undo;
};

class CommandApi {
public:
    CommandApi() : services(nullptr), sandbox(nullptr), active(true) {}
    /// Register one callback — a LUA_REGISTRYINDEX reference to a Lua
    /// function — as a command. Failures are logged when triggered.
    /// The strings arrive as UTF-8 from Lua and turn into QString here, the
    /// same boundary the editor and ui objects convert at.
    void registerInternal(const std::string& shortcut, const std::string& id,
                          const std::string& label, int callbackRef);
    /// Validate and keep a Lua callback, returning its index in callbacks[].
    /// Used by the structural UI and event APIs, which only need the index.
    int addCallback(const char* expected,
                    const luabridge::LuaRef& callback);
    /// Run callback `index` inside the sandbox budgets; failures are logged.
    void trigger(size_t index);

    ::LightCpp::Plugin::IdeServices* services;
    LuaSandbox* sandbox;
    /// The script file stem — the owner name for command ids until (and
    /// even after) plugin.name is known.
    QString pluginName;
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
    /// What the script changed in the IDE's menus — undone on unload.
    UiTextUndo uiUndo;

    /// Event subscriptions made through ide.events.on(). The callback refs
    /// live in commands.callbacks, so releaseState() unrefs them already.
    struct EventHandler {
        QString event;
        int callbackRef = -1;
    };
    QList<EventHandler> eventHandlers;
    /// Call one event handler with an event table.
    void dispatchEventTo(int callbackRef, const ::LightCpp::Plugin::IdeEvent& event);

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
        // Reverse order: the rewrites chain, so unwinding them from the last
        // one back lands on the original value.
        for (auto it = uiUndo.menuTitles.crbegin();
             it != uiUndo.menuTitles.crend(); ++it) {
            services->setMenuTitle(it->id, it->text);
        }
        for (auto it = uiUndo.actionTexts.crbegin();
             it != uiUndo.actionTexts.crend(); ++it) {
            services->setActionText(it->id, it->text);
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
    if (L == nullptr) {
        return;
    }
    if (!callback.isFunction()) {
        luabridge::raise_lua_error(L, "%s", expected);
    }
    callback.push();
    api.registerInternal(shortcut, id, label, luaL_ref(L, LUA_REGISTRYINDEX));
}

/// Read a Lua string->string table into a QMap. Non-string keys/values are
/// skipped rather than failing the whole call: the language-pack contract is
/// "translate what you can".
void readStringMap(lua_State* L, int index, QMap<QString, QString>& out)
{
    index = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING && lua_type(L, -1) == LUA_TSTRING) {
            size_t keyLength = 0;
            size_t valueLength = 0;
            const char* key = lua_tolstring(L, -2, &keyLength);
            const char* value = lua_tolstring(L, -1, &valueLength);
            out.insert(QString::fromUtf8(key, static_cast<qsizetype>(keyLength)),
                       QString::fromUtf8(value,
                                         static_cast<qsizetype>(valueLength)));
        }
        lua_pop(L, 1);
    }
}

/// Push a QStringList as a plain Lua array (1-based).
void pushStringList(lua_State* L, const QStringList& values)
{
    lua_createtable(L, static_cast<int>(values.size()), 0);
    int index = 1;
    for (const QString& value : values) {
        const QByteArray utf8 = value.toUtf8();
        lua_pushlstring(L, utf8.constData(), static_cast<size_t>(utf8.size()));
        lua_rawseti(L, -2, index++);
    }
}

/// Newline-joined QStringList for APIs that return a plain std::string. The
/// Lua side splits with `:gmatch("[^\n]+")` when it really needs the list;
/// most scripts only want one value at a time.
std::string joined(const QStringList& values)
{
    return values.join(QLatin1Char('\n')).toStdString();
}

/// Push one QVariant as a Lua value. Event payloads are flat string maps, so
/// this covers strings/booleans/numbers and falls back to their text form.
void pushVariant(lua_State* L, const QVariant& value)
{
    switch (value.typeId()) {
    case QMetaType::Bool:
        lua_pushboolean(L, value.toBool() ? 1 : 0);
        return;
    case QMetaType::Int:
    case QMetaType::LongLong:
        lua_pushinteger(L, value.toLongLong());
        return;
    case QMetaType::Double:
    case QMetaType::Float:
        lua_pushnumber(L, value.toDouble());
        return;
    case QMetaType::QStringList: {
        pushStringList(L, value.toStringList());
        return;
    }
    case QMetaType::QVariantMap: {
        const QVariantMap map = value.toMap();
        lua_createtable(L, 0, static_cast<int>(map.size()));
        for (auto it = map.cbegin(); it != map.cend(); ++it) {
            const QByteArray key = it.key().toUtf8();
            lua_pushlstring(L, key.constData(), static_cast<size_t>(key.size()));
            pushVariant(L, it.value());
            lua_settable(L, -3);
        }
        return;
    }
    default:
        break;
    }
    const QString text = value.toString();
    const QByteArray utf8 = text.toUtf8();
    lua_pushlstring(L, utf8.constData(), static_cast<size_t>(utf8.size()));
}

/// Builds the whitelisted `ide` table for one state. The lambdas capture the
/// plugin's Impl: it is heap-allocated and outlives the Lua state (the state
/// is closed in releaseState(), before Impl itself goes away), so the pointer
/// stays valid for as long as any closure can be called.
void registerIdeApi(lua_State* L, LuaPlugin::Impl* impl)
{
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
                .addFunction("selection", [impl] {
                    return impl->editor.selection();
                })
                .addFunction("cursorLine", [impl] {
                    return impl->editor.cursorLine();
                })
                .addFunction("cursorColumn", [impl] {
                    return impl->editor.cursorColumn();
                })
                .addFunction("setCursor", [impl](int line, int column) {
                    impl->editor.setCursor(line, column);
                })
                .addFunction("replaceSelection",
                             [impl](const std::string& value) {
                                 impl->editor.replaceSelection(value);
                             })
                .addFunction("lineCount", [impl] {
                    return impl->editor.lineCount();
                })
                .addFunction("lineText", [impl](int line) {
                    return impl->editor.lineText(line);
                })
                .addFunction("setLineText",
                             [impl](int line, const std::string& value) {
                                 return impl->editor.setLineText(line, value);
                             })
                .addFunction("openFile", [impl](const std::string& path) {
                    return impl->editor.openFile(path);
                })
                .addFunction("save", [impl] { return impl->editor.save(); })
                .addFunction("close", [impl] { return impl->editor.close(); })
                .addFunction("openPaths", [impl] {
                    return impl->editor.openPaths();
                })
                .addFunction("activeTab", [impl] {
                    return impl->editor.activeTab();
                })
                .addFunction("setActiveTab", [impl](int index) {
                    return impl->editor.setActiveTab(index);
                })
                .addFunction("setFont",
                             [impl](const std::string& family, int pointSize) {
                                 impl->editor.setFont(family, pointSize);
                             })
                .addFunction("setTheme", [impl](lua_State* state) {
                    if (impl->services == nullptr) {
                        return;
                    }
                    if (lua_gettop(state) < 1 || !lua_istable(state, 1)) {
                        luabridge::raise_lua_error(
                            state, "ide.editor.setTheme expects a table");
                    }
                    QMap<QString, QString> colors;
                    readStringMap(state, 1, colors);
                    impl->editor.setTheme(colors);
                })
                .addFunction("setSyntaxHighlighting", [impl](bool enabled) {
                    impl->editor.setSyntaxHighlighting(enabled);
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
                .addFunction("widgetIds", [impl] {
                    return impl->services != nullptr
                               ? joined(impl->services->widgetIds())
                               : std::string();
                })
                .addFunction("widgetText", [impl](const std::string& id) {
                    return impl->ui.widgetText(id);
                })
                .addFunction("setWidgetText",
                             [impl](const std::string& id,
                                    const std::string& text) {
                                 return impl->ui.setWidgetText(id, text);
                             })
                .addFunction("setWidgetTexts", [impl](lua_State* state) {
                    if (impl->services == nullptr) {
                        return;
                    }
                    if (lua_gettop(state) < 1 || !lua_istable(state, 1)) {
                        luabridge::raise_lua_error(
                            state,
                            "ide.ui.setWidgetTexts expects a table");
                    }
                    QMap<QString, QString> translations;
                    readStringMap(state, 1, translations);
                    impl->ui.setWidgetTexts(impl->commands.pluginName,
                                            translations);
                })
                .addFunction("setActionVisible",
                             [impl](const std::string& id, bool visible) {
                                 return impl->ui.setActionVisible(id, visible);
                             })
                .addFunction("setActionEnabled",
                             [impl](const std::string& id, bool enabled) {
                                 return impl->ui.setActionEnabled(id, enabled);
                             })
                .addFunction("setActionShortcut",
                             [impl](const std::string& id,
                                    const std::string& shortcut) {
                                 return impl->ui.setActionShortcut(id,
                                                                    shortcut);
                             })
                .addFunction("setMenuVisible",
                             [impl](const std::string& id, bool visible) {
                                 return impl->ui.setMenuVisible(id, visible);
                             })
                .addFunction("showStatusMessage",
                             [impl](const std::string& text, int timeoutMs) {
                                 impl->ui.showStatusMessage(text, timeoutMs);
                             })
                .addFunction("addMenu",
                             [impl](const std::string& parentMenuId,
                                    const std::string& title) {
                                 return impl->ui.addMenu(
                                     impl->commands.pluginName.toStdString(),
                                     parentMenuId, title);
                             })
                .addFunction("addMenuItem",
                             [impl](const std::string& menuId,
                                    const std::string& id,
                                    const std::string& label,
                                    const std::string& shortcut,
                                    const luabridge::LuaRef& callback) {
                                 const int ref = impl->commands.addCallback(
                                     "ide.ui.addMenuItem expects "
                                     "(menuId, id, label, shortcut, function)",
                                     callback);
                                 return impl->ui.addMenuItem(
                                     impl->commands.pluginName.toStdString(),
                                     menuId, id, label, shortcut, ref);
                             })
                .addFunction("addToolBarAction",
                             [impl](const std::string& id,
                                    const std::string& label,
                                    const std::string& iconName,
                                    const luabridge::LuaRef& callback) {
                                 const int ref = impl->commands.addCallback(
                                     "ide.ui.addToolBarAction expects "
                                     "(id, label, icon, function)",
                                     callback);
                                 return impl->ui.addToolBarAction(
                                     impl->commands.pluginName.toStdString(),
                                     id, label, iconName, ref);
                             })
                .addFunction("addTextPanel",
                             [impl](const std::string& id,
                                    const std::string& title,
                                    const std::string& text) {
                                 return impl->ui.addTextPanel(
                                     impl->commands.pluginName.toStdString(),
                                     id, title, text);
                             })
                .addFunction("setTextPanelText",
                             [impl](const std::string& panelId,
                                    const std::string& text) {
                                 return impl->ui.setTextPanelText(panelId, text);
                             })
                .addFunction("addEditorContextAction",
                             [impl](const std::string& id,
                                    const std::string& label,
                                    const luabridge::LuaRef& callback) {
                                 const int ref = impl->commands.addCallback(
                                     "ide.ui.addEditorContextAction expects "
                                     "(id, label, function)",
                                     callback);
                                 return impl->ui.addEditorContextAction(
                                     impl->commands.pluginName.toStdString(),
                                     id, label, ref);
                             })
                .addFunction("showMessageDialog",
                             [impl](const std::string& title,
                                    const std::string& text) {
                                 impl->ui.showMessageDialog(title, text);
                             })
                .addFunction("showStartupPage", [impl] {
                    return impl->ui.showStartupPage();
                })
                .addFunction("startupPageVisible", [impl] {
                    return impl->ui.startupPageVisible();
                })
                .addFunction("setStartupMessage",
                             [impl](const std::string& text) {
                                 impl->ui.setStartupMessage(
                                     impl->commands.pluginName.toStdString(),
                                     text);
                             })
                .addFunction("addStartupAction",
                             [impl](const std::string& id,
                                    const std::string& label,
                                    const luabridge::LuaRef& callback) {
                                 const int ref = impl->commands.addCallback(
                                     "ide.ui.addStartupAction expects "
                                     "(id, label, function)",
                                     callback);
                                 return impl->ui.addStartupAction(
                                     impl->commands.pluginName.toStdString(),
                                     id, label, ref);
                             })
            .endNamespace()
            .beginNamespace("output")
                .addFunction("addChannel",
                             [impl](const std::string& id,
                                    const std::string& title) {
                                 return impl->ui.addOutputChannel(
                                     impl->commands.pluginName.toStdString(),
                                     id, title);
                             })
                .addFunction("append",
                             [impl](const std::string& channelId,
                                    const std::string& text) {
                                 return impl->ui.appendOutput(channelId, text);
                             })
                .addFunction("show", [impl](const std::string& channelId) {
                    return impl->ui.showOutputChannel(channelId);
                })
            .endNamespace()
            .beginNamespace("panels")
                .addFunction("ids", [impl] {
                    return impl->services != nullptr
                               ? joined(impl->services->panelIds())
                               : std::string();
                })
                .addFunction("visible", [impl](const std::string& id) {
                    return impl->services != nullptr
                           && impl->services->panelVisible(
                                  QString::fromStdString(id));
                })
                .addFunction("setVisible",
                             [impl](const std::string& id, bool visible) {
                                 return impl->services != nullptr
                                     && impl->services->setPanelVisible(
                                            QString::fromStdString(id),
                                            visible);
                             })
                .addFunction("show", [impl](const std::string& id) {
                    return impl->services != nullptr
                        && impl->services->showPanel(
                               QString::fromStdString(id));
                })
                .addFunction("size", [impl](const std::string& id) {
                    return impl->services != nullptr
                               ? impl->services->panelSize(
                                     QString::fromStdString(id))
                               : 0;
                })
                .addFunction("setSize",
                             [impl](const std::string& id, int size) {
                                 return impl->services != nullptr
                                     && impl->services->setPanelSize(
                                            QString::fromStdString(id), size);
                             })
            .endNamespace()
            .beginNamespace("project")
                .addFunction("path", [impl] {
                    return impl->services != nullptr
                               ? impl->services->projectPath().toStdString()
                               : std::string();
                })
                .addFunction("root", [impl] {
                    return impl->services != nullptr
                               ? impl->services->projectRoot().toStdString()
                               : std::string();
                })
                .addFunction("name", [impl] {
                    return impl->services != nullptr
                               ? impl->services->projectName().toStdString()
                               : std::string();
                })
                .addFunction("open", [impl](const std::string& path) {
                    return impl->services != nullptr
                        && impl->services->openProject(
                               QString::fromStdString(path));
                })
                .addFunction("close", [impl] {
                    if (impl->services != nullptr) {
                        impl->services->closeProject();
                    }
                })
                .addFunction("build", [impl] {
                    return impl->services != nullptr
                        && impl->services->buildProject();
                })
                .addFunction("run", [impl] {
                    return impl->services != nullptr
                        && impl->services->runProject();
                })
                .addFunction("buildActiveFile", [impl] {
                    return impl->services != nullptr
                        && impl->services->buildActiveFile();
                })
                .addFunction("runActiveFile", [impl] {
                    return impl->services != nullptr
                        && impl->services->runActiveFile();
                })
                .addFunction("stop", [impl] {
                    return impl->services != nullptr
                        && impl->services->stopProgram();
                })
                .addFunction("debugStart", [impl] {
                    return impl->services != nullptr
                        && impl->services->startDebugging();
                })
                .addFunction("debugStop", [impl] {
                    return impl->services != nullptr
                        && impl->services->stopDebugging();
                })
                .addFunction("toggleBreakpoint", [impl] {
                    return impl->services != nullptr
                        && impl->services->toggleBreakpoint();
                })
                .addFunction("configuration", [impl] {
                    return impl->services != nullptr
                               ? impl->services->currentBuildConfiguration()
                                     .toStdString()
                               : std::string();
                })
                .addFunction("configurations", [impl] {
                    return impl->services != nullptr
                               ? joined(impl->services->buildConfigurations())
                               : std::string();
                })
                .addFunction("setConfiguration",
                             [impl](const std::string& name) {
                                 return impl->services != nullptr
                                     && impl->services->setBuildConfiguration(
                                            QString::fromStdString(name));
                             })
            .endNamespace()
            .beginNamespace("settings")
                .addFunction("keys", [impl] {
                    return impl->services != nullptr
                               ? joined(impl->services->settingKeys())
                               : std::string();
                })
                .addFunction("get", [impl](const std::string& key) {
                    return impl->services != nullptr
                               ? impl->services->setting(
                                     QString::fromStdString(key))
                                     .toStdString()
                               : std::string();
                })
                .addFunction("set",
                             [impl](const std::string& key,
                                    const std::string& value) {
                                 return impl->services != nullptr
                                     && impl->services->setSetting(
                                            QString::fromStdString(key),
                                            QString::fromStdString(value));
                             })
            .endNamespace()
            .beginNamespace("events")
                .addFunction("names", [impl] {
                    return impl->services != nullptr
                               ? joined(impl->services->eventNames())
                               : std::string();
                })
                .addFunction("on",
                             [impl](const std::string& name,
                                    const luabridge::LuaRef& callback) {
                                 if (impl->services == nullptr
                                     || !impl->commands.active) {
                                     return;
                                 }
                                 const QString eventName =
                                     QString::fromStdString(name);
                                 if (!impl->services->eventNames().contains(
                                         eventName)) {
                                     impl->services->log(
                                         QStringLiteral(
                                             "[Lua %1] unknown event %2")
                                             .arg(impl->commands.pluginName,
                                                  eventName));
                                     return;
                                 }
                                 const int ref = impl->commands.addCallback(
                                     "ide.events.on expects "
                                     "(name, function)",
                                     callback);
                                 if (ref < 0) {
                                     return;
                                 }
                                 impl->eventHandlers.append(
                                     LuaPlugin::Impl::EventHandler{
                                         eventName, ref});
                                 impl->services->addEventListener(
                                     impl->commands.pluginName, eventName,
                                     [impl, ref](
                                         const ::LightCpp::Plugin::IdeEvent&
                                             event) {
                                         impl->dispatchEventTo(ref, event);
                                     });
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
    if (services != nullptr) {
        services->setEditorText(QString::fromStdString(value));
    }
}

void EditorApi::insert(const std::string& value)
{
    if (services != nullptr) {
        services->insertAtCursor(QString::fromStdString(value));
    }
}

void EditorApi::gotoLine(int line)
{
    if (services != nullptr) {
        services->gotoLine(line);
    }
}

std::string EditorApi::selection() const
{
    return services != nullptr ? services->editorSelection().toStdString()
                               : std::string();
}

int EditorApi::cursorLine() const
{
    return services != nullptr ? services->cursorLine() : -1;
}

int EditorApi::cursorColumn() const
{
    return services != nullptr ? services->cursorColumn() : -1;
}

void EditorApi::setCursor(int line, int column)
{
    if (services != nullptr) {
        services->setCursorPosition(line, column);
    }
}

void EditorApi::replaceSelection(const std::string& value)
{
    if (services != nullptr) {
        services->replaceSelection(QString::fromStdString(value));
    }
}

int EditorApi::lineCount() const
{
    return services != nullptr ? services->editorLineCount() : 0;
}

std::string EditorApi::lineText(int line) const
{
    return services != nullptr ? services->editorLineText(line).toStdString()
                               : std::string();
}

bool EditorApi::setLineText(int line, const std::string& value)
{
    return services != nullptr
        && services->setEditorLineText(line, QString::fromStdString(value));
}

bool EditorApi::openFile(const std::string& path)
{
    return services != nullptr
        && services->openFile(QString::fromStdString(path));
}

bool EditorApi::save()
{
    return services != nullptr && services->saveActiveEditor();
}

bool EditorApi::close()
{
    return services != nullptr && services->closeActiveEditor();
}

std::string EditorApi::openPaths() const
{
    return services != nullptr ? joined(services->openEditorPaths())
                               : std::string();
}

int EditorApi::activeTab() const
{
    return services != nullptr ? services->activeTabIndex() : -1;
}

bool EditorApi::setActiveTab(int index)
{
    return services != nullptr && services->setActiveTabIndex(index);
}

void EditorApi::setFont(const std::string& family, int pointSize)
{
    if (services != nullptr) {
        services->setEditorFont(QString::fromStdString(family), pointSize);
    }
}

void EditorApi::setTheme(const QMap<QString, QString>& colors)
{
    if (services != nullptr) {
        services->setEditorTheme(colors);
    }
}

void EditorApi::setSyntaxHighlighting(bool enabled)
{
    if (services != nullptr) {
        services->setSyntaxHighlightingEnabled(enabled);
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

void UiApi::setWidgetTexts(const QString& pluginName,
                           const QMap<QString, QString>& translations)
{
    if (services != nullptr) {
        services->setWidgetTexts(pluginName, translations);
    }
}

std::string UiApi::widgetText(const std::string& id) const
{
    return services != nullptr
               ? services->widgetText(QString::fromStdString(id)).toStdString()
               : std::string();
}

bool UiApi::setWidgetText(const std::string& id, const std::string& text)
{
    return services != nullptr
        && services->setWidgetText(QString::fromStdString(id),
                                   QString::fromStdString(text));
}

bool UiApi::setActionVisible(const std::string& id, bool visible)
{
    return services != nullptr
        && services->setActionVisible(QString::fromStdString(id), visible);
}

bool UiApi::setActionEnabled(const std::string& id, bool enabled)
{
    return services != nullptr
        && services->setActionEnabled(QString::fromStdString(id), enabled);
}

bool UiApi::setActionShortcut(const std::string& id,
                              const std::string& shortcut)
{
    return services != nullptr
        && services->setActionShortcut(QString::fromStdString(id),
                                       QString::fromStdString(shortcut));
}

bool UiApi::setMenuVisible(const std::string& id, bool visible)
{
    return services != nullptr
        && services->setMenuVisible(QString::fromStdString(id), visible);
}

void UiApi::showStatusMessage(const std::string& text, int timeoutMs)
{
    if (services != nullptr) {
        services->showStatusMessage(QString::fromStdString(text), timeoutMs);
    }
}

std::string UiApi::addMenu(const std::string& pluginName,
                           const std::string& parentMenuId,
                           const std::string& title)
{
    return services != nullptr
               ? services->addMenu(QString::fromStdString(pluginName),
                                   QString::fromStdString(parentMenuId),
                                   QString::fromStdString(title))
                     .toStdString()
               : std::string();
}

bool UiApi::addMenuItem(const std::string& pluginName,
                        const std::string& menuId, const std::string& id,
                        const std::string& label, const std::string& shortcut,
                        int callbackRef)
{
    if (services == nullptr || commands == nullptr || callbackRef < 0) {
        return false;
    }
    return services->addMenuItem(
        QString::fromStdString(pluginName), QString::fromStdString(menuId),
        QString::fromStdString(id), QString::fromStdString(label),
        QString::fromStdString(shortcut),
        [api = commands, callbackRef] {
            api->trigger(static_cast<size_t>(callbackRef));
        });
}

bool UiApi::addToolBarAction(const std::string& pluginName,
                             const std::string& id, const std::string& label,
                             const std::string& iconName, int callbackRef)
{
    if (services == nullptr || commands == nullptr || callbackRef < 0) {
        return false;
    }
    return services->addToolBarAction(
        QString::fromStdString(pluginName), QString::fromStdString(id),
        QString::fromStdString(label), QString::fromStdString(iconName),
        [api = commands, callbackRef] {
            api->trigger(static_cast<size_t>(callbackRef));
        });
}

std::string UiApi::addTextPanel(const std::string& pluginName,
                                const std::string& id,
                                const std::string& title,
                                const std::string& text)
{
    return services != nullptr
               ? services->addTextPanel(QString::fromStdString(pluginName),
                                        QString::fromStdString(id),
                                        QString::fromStdString(title),
                                        QString::fromStdString(text))
                     .toStdString()
               : std::string();
}

bool UiApi::setTextPanelText(const std::string& panelId,
                             const std::string& text)
{
    return services != nullptr
        && services->setTextPanelText(QString::fromStdString(panelId),
                                      QString::fromStdString(text));
}

std::string UiApi::addOutputChannel(const std::string& pluginName,
                                    const std::string& id,
                                    const std::string& title)
{
    return services != nullptr
               ? services->addOutputChannel(QString::fromStdString(pluginName),
                                            QString::fromStdString(id),
                                            QString::fromStdString(title))
                     .toStdString()
               : std::string();
}

bool UiApi::appendOutput(const std::string& channelId,
                         const std::string& text)
{
    return services != nullptr
        && services->appendOutput(QString::fromStdString(channelId),
                                  QString::fromStdString(text));
}

bool UiApi::showOutputChannel(const std::string& channelId)
{
    return services != nullptr
        && services->showOutputChannel(QString::fromStdString(channelId));
}

bool UiApi::addEditorContextAction(const std::string& pluginName,
                                   const std::string& id,
                                   const std::string& label, int callbackRef)
{
    if (services == nullptr || commands == nullptr || callbackRef < 0) {
        return false;
    }
    return services->addEditorContextAction(
        QString::fromStdString(pluginName), QString::fromStdString(id),
        QString::fromStdString(label), [api = commands, callbackRef] {
            api->trigger(static_cast<size_t>(callbackRef));
        });
}

void UiApi::showMessageDialog(const std::string& title,
                              const std::string& text)
{
    if (services != nullptr) {
        services->showMessageDialog(QString::fromStdString(title),
                                    QString::fromStdString(text));
    }
}

bool UiApi::showStartupPage()
{
    return services != nullptr && services->showStartupPage();
}

bool UiApi::startupPageVisible() const
{
    return services != nullptr && services->startupPageVisible();
}

void UiApi::setStartupMessage(const std::string& pluginName,
                              const std::string& text)
{
    if (services != nullptr) {
        services->setStartupMessage(QString::fromStdString(pluginName),
                                    QString::fromStdString(text));
    }
}

bool UiApi::addStartupAction(const std::string& pluginName,
                             const std::string& id, const std::string& label,
                             int callbackRef)
{
    if (services == nullptr || commands == nullptr || callbackRef < 0) {
        return false;
    }
    return services->addStartupAction(
        QString::fromStdString(pluginName), QString::fromStdString(id),
        QString::fromStdString(label), [api = commands, callbackRef] {
            api->trigger(static_cast<size_t>(callbackRef));
        });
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

int CommandApi::addCallback(const char* expected,
                            const luabridge::LuaRef& callback)
{
    if (!active || services == nullptr) {
        return -1;
    }
    lua_State* L = callback.state();
    if (L == nullptr) {
        return -1;
    }
    if (!callback.isFunction()) {
        luabridge::raise_lua_error(L, "%s", expected);
    }
    callback.push();
    callbacks.push_back(luaL_ref(L, LUA_REGISTRYINDEX));
    return static_cast<int>(callbacks.size() - 1);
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

void LuaPlugin::Impl::dispatchEventTo(
    int callbackRef, const ::LightCpp::Plugin::IdeEvent& event)
{
    if (!commands.active || sandbox == nullptr || callbackRef < 0
        || static_cast<size_t>(callbackRef) >= commands.callbacks.size()) {
        return;
    }
    lua_State* L = sandbox->state();
    if (L == nullptr) {
        return;
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, commands.callbacks[callbackRef]);
    const int functionIndex = lua_gettop(L);
    lua_createtable(L, 0, static_cast<int>(event.data.size()) + 1);
    const QByteArray name = event.name.toUtf8();
    lua_pushlstring(L, "name", 4);
    lua_pushlstring(L, name.constData(), static_cast<size_t>(name.size()));
    lua_settable(L, -3);
    for (auto it = event.data.cbegin(); it != event.data.cend(); ++it) {
        const QByteArray key = it.key().toUtf8();
        lua_pushlstring(L, key.constData(), static_cast<size_t>(key.size()));
        pushVariant(L, it.value());
        lua_settable(L, -3);
    }
    const ExecutionResult result = sandbox->callFunction(functionIndex, 1);
    lua_pop(L, 1);  // the pushed function reference
    if (!result.ok && services != nullptr) {
        services->log(QStringLiteral("[Lua %1] event %2 failed: %3")
                          .arg(commands.pluginName, event.name, result.error));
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
        // shutdown() already detached the UI and event subscriptions; doing
        // it here as well would touch services that may already be gone.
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
            impl_->services->removePluginEvents(impl_->commands.pluginName);
            impl_->services->removePluginUi(impl_->commands.pluginName);
            impl_->services->removePluginCommands(impl_->commands.pluginName);
        }
        return false;
    }
    return true;
}

void LuaPlugin::shutdown()
{
    impl_->callLifecycle("onShutdown");
    // The script is about to disappear: give the IDE its texts, event
    // subscriptions and structural UI back before the state (and the Impl
    // the callbacks capture) goes away.
    impl_->restoreUiTexts();
    if (impl_->services != nullptr) {
        impl_->services->removePluginEvents(impl_->commands.pluginName);
        impl_->services->removePluginUi(impl_->commands.pluginName);
    }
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
    impl->ui.services = services;
    impl->ui.undo = &impl->uiUndo;
    impl->ui.commands = &impl->commands;
    impl->commands.services = services;
    impl->commands.sandbox = impl->sandbox.get();
    // Commands registered at load time carry the file name as their owner —
    // plugin.name is only known after the script has run.
    impl->commands.pluginName = stem;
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
            services->removePluginEvents(stem);
            services->removePluginUi(stem);
            services->removePluginCommands(stem);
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
