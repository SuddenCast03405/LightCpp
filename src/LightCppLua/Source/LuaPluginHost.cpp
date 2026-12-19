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
// Converts the std::vector<std::string> returned by ide.fs.list into a Lua
// sequence; LuaBridge.h does not pull the container stack in by itself.
#include "LuaBridge/Vector.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginManifest.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonValue>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QTimer>

#include <functional>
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
    bool isModified() const;
    bool save();

    ::LightCpp::Plugin::IdeServices* services;
};

/// `ide.fs.*` — the read/write pair a script needs to keep its own data
/// (settings, cached test cases) next to itself. The host performs the I/O;
/// the sandbox still has no io/os library of its own.
class FsApi {
public:
    FsApi() : services(nullptr) {}
    std::string read(const std::string& path) const;
    bool write(const std::string& path, const std::string& text);
    bool exists(const std::string& path) const;
    std::vector<std::string> list(const std::string& path) const;

    ::LightCpp::Plugin::IdeServices* services;
    /// Whether the script's header declared filesystem.read / .write. The
    /// host mediates every call, so an undeclared script fails instead of
    /// quietly gaining the access the manifest never asked for.
    bool allowRead = false;
    bool allowWrite = false;
};

/// `ide.context.*` — read-only facts about the open workspace. No permission
/// is needed: the values are the same ones the editor already shows.
class ContextApi {
public:
    ContextApi() : services(nullptr) {}
    std::string projectPath() const;

    ::LightCpp::Plugin::IdeServices* services;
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
    UiApi() : services(nullptr), undo(nullptr) {}
    std::string actionText(const std::string& id) const;
    void setActionText(const std::string& id, const std::string& text);
    std::string menuTitle(const std::string& id) const;
    void setMenuTitle(const std::string& id, const std::string& title);

    ::LightCpp::Plugin::IdeServices* services;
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
// Callback plumbing shared by tasks, events and the asynchronous ide.net.* /
// ide.process.* calls. A Lua function handed to the host is kept alive as a
// LUA_REGISTRYINDEX reference; every later invocation runs inside the same
// sandbox budgets as a command callback, so a slow callback cannot hang the
// IDE either.
// ---------------------------------------------------------------------------
/// Keep `function` alive and return its registry reference.
int retainCallback(lua_State* L, const luabridge::LuaRef& function,
                   const char* expected)
{
    if (L == nullptr || !function.isFunction()) {
        luabridge::raise_lua_error(L, "%s", expected);
    }
    function.push();
    return luaL_ref(L, LUA_REGISTRYINDEX);
}

void releaseRef(lua_State* L, int ref)
{
    if (L != nullptr && ref != LUA_NOREF && ref != LUA_REFNIL) {
        luaL_unref(L, LUA_REGISTRYINDEX, ref);
    }
}

/// Convert one host value into the Lua equivalent (table for objects and
/// arrays), so an event payload arrives as a normal Lua table.
void pushJsonValue(lua_State* L, const QJsonValue& value)
{
    switch (value.type()) {
    case QJsonValue::Bool:
        lua_pushboolean(L, value.toBool());
        break;
    case QJsonValue::Double:
        lua_pushnumber(L, value.toDouble());
        break;
    case QJsonValue::String: {
        const QByteArray utf8 = value.toString().toUtf8();
        lua_pushlstring(L, utf8.constData(), static_cast<size_t>(utf8.size()));
        break;
    }
    case QJsonValue::Array: {
        const QJsonArray array = value.toArray();
        lua_createtable(L, static_cast<int>(array.size()), 0);
        for (int i = 0; i < array.size(); ++i) {
            pushJsonValue(L, array.at(i));
            lua_rawseti(L, -2, i + 1);
        }
        break;
    }
    case QJsonValue::Object: {
        const QJsonObject object = value.toObject();
        lua_createtable(L, 0, static_cast<int>(object.size()));
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            const QByteArray key = it.key().toUtf8();
            pushJsonValue(L, it.value());
            lua_setfield(L, -2, key.constData());
        }
        break;
    }
    default:
        lua_pushnil(L);
        break;
    }
}

/// Call the registry-referenced function with whatever `pushArgs` pushes.
/// Failures are logged, never propagated into the host's connection.
void invokeRef(LuaSandbox* sandbox, int ref,
               const std::function<void(lua_State*)>& pushArgs,
               ::LightCpp::Plugin::IdeServices* services,
               const QString& pluginName)
{
    if (sandbox == nullptr || ref == LUA_NOREF || ref == LUA_REFNIL) {
        return;
    }
    lua_State* L = sandbox->state();
    if (L == nullptr) {
        return;
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
    const int functionIndex = lua_gettop(L);
    int argCount = 0;
    if (pushArgs) {
        pushArgs(L);
        argCount = lua_gettop(L) - functionIndex;
    }
    const ExecutionResult result = sandbox->callFunction(functionIndex, argCount);
    lua_pop(L, 1);  // the pushed function; callFunction consumed its copy
    if (!result.ok && services != nullptr) {
        services->log(
            QStringLiteral("[Lua %1] %2").arg(pluginName, result.error));
    }
}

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
    FsApi fs;
    ContextApi context;
    UiApi ui;
    CommandApi commands;
    SnippetApi snippets;
    /// What the script changed in the IDE's menus — undone on unload.
    UiTextUndo uiUndo;

    // --- 0.5: callbacks the host owns --------------------------------------
    /// False once the plugin starts unloading. Every host-side callback
    /// checks it before touching `services`, `sandbox` or the registry: the
    /// IDE may still hold a QNetworkReply or a finishTask entry after the
    /// script is gone, and those must become no-ops, not dangling calls.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    QHash<int, int> taskCancelRefs;  // task id -> Lua function
    QHash<int, int> eventRefs;       // subscription id -> Lua function
    std::shared_ptr<QSet<int>> asyncRefs = std::make_shared<QSet<int>>();
    QList<int> taskIds;
    /// Host panels this script opened, so unloading closes them instead of
    /// leaving the script's last output on screen for ever.
    QSet<QString> panelIds;

    /// `ide.task.begin(title, callback)` — the status-bar entry with a
    /// progress bar and Cancel button.
    int startTask(const std::string& title, const luabridge::LuaRef& callback)
    {
        if (services == nullptr || !*alive || sandbox == nullptr) {
            return 0;
        }
        int ref = LUA_NOREF;
        if (!callback.isNil()) {
            ref = retainCallback(sandbox->state(), callback,
                                 "ide.task.begin expects (title, function)");
        }
        auto slot = std::make_shared<int>(0);
        const QString caption = QString::fromStdString(title);
        LuaSandbox* sandboxPtr = sandbox.get();
        ::LightCpp::Plugin::IdeServices* servicesPtr = services;
        const QString owner = commands.pluginName;
        auto token = alive;
        const int id = servicesPtr->beginTask(
            owner, caption,
            [token, sandboxPtr, servicesPtr, owner, slot, ref] {
                if (!*token || *slot == 0) {
                    return;
                }
                invokeRef(sandboxPtr, ref, nullptr, servicesPtr, owner);
            });
        *slot = id;
        if (id <= 0) {
            releaseRef(sandboxPtr->state(), ref);
            return 0;
        }
        if (ref != LUA_NOREF) {
            taskCancelRefs.insert(id, ref);
        }
        taskIds.append(id);
        return id;
    }

    void taskProgress(int id, int percent, const std::string& message)
    {
        if (services != nullptr && *alive) {
            services->reportTaskProgress(id, percent,
                                         QString::fromStdString(message));
        }
    }

    void finishTask(int id, bool success, const std::string& message)
    {
        if (!*alive) {
            return;
        }
        if (services != nullptr) {
            services->finishTask(id, success, QString::fromStdString(message));
        }
        if (const int ref = taskCancelRefs.take(id);
            ref != LUA_NOREF && sandbox != nullptr) {
            releaseRef(sandbox->state(), ref);
        }
        taskIds.removeAll(id);
    }

    bool taskCancelled(int id) const
    {
        return *alive && services != nullptr && services->isTaskCancelled(id);
    }

    /// `ide.event.on(name, callback)` -> subscription id.
    int subscribeEvent(const std::string& event,
                       const luabridge::LuaRef& callback)
    {
        if (services == nullptr || !*alive || sandbox == nullptr) {
            return 0;
        }
        const int ref = retainCallback(
            sandbox->state(), callback,
            "ide.event.on expects (eventName, function)");
        LuaSandbox* sandboxPtr = sandbox.get();
        ::LightCpp::Plugin::IdeServices* servicesPtr = services;
        const QString owner = commands.pluginName;
        auto token = alive;
        const int id = servicesPtr->subscribe(
            owner, QString::fromStdString(event),
            [token, sandboxPtr, servicesPtr, owner, ref](
                const QJsonObject& payload) {
                if (!*token) {
                    return;
                }
                invokeRef(
                    sandboxPtr, ref,
                    [&payload](lua_State* L) {
                        pushJsonValue(L, QJsonValue(payload));
                    },
                    servicesPtr, owner);
            });
        if (id <= 0) {
            releaseRef(sandboxPtr->state(), ref);
            return 0;
        }
        eventRefs.insert(id, ref);
        return id;
    }

    void unsubscribeEvent(int id)
    {
        if (const int ref = eventRefs.take(id); ref != LUA_NOREF) {
            if (sandbox != nullptr) {
                releaseRef(sandbox->state(), ref);
            }
            if (services != nullptr) {
                services->unsubscribe(id);
            }
        }
    }

    /// Shared tail of ide.net.*: keep the callback, ask the host, and answer
    /// in Lua with (status, body, error).
    void requestAsync(const QString& method, const QString& url,
                      const QByteArray& body,
                      const luabridge::LuaRef& callback)
    {
        if (services == nullptr || !*alive || sandbox == nullptr) {
            return;
        }
        const int ref = retainCallback(
            sandbox->state(), callback,
            "ide.net.request expects (url, function)");
        asyncRefs->insert(ref);
        LuaSandbox* sandboxPtr = sandbox.get();
        ::LightCpp::Plugin::IdeServices* servicesPtr = services;
        const QString owner = commands.pluginName;
        auto token = alive;
        auto pending = asyncRefs;
        ::LightCpp::Plugin::HttpRequest request;
        request.method = method;
        request.url = url;
        request.body = body;
        servicesPtr->httpRequest(
            owner, request,
            [token, sandboxPtr, servicesPtr, owner, ref, pending](
                const ::LightCpp::Plugin::HttpResponse& response) {
                if (!*token) {
                    return;
                }
                pending->remove(ref);
                // Always answer on a fresh event-loop turn: the host reports
                // some failures synchronously (no network permission, a bad
                // URL), and calling back into Lua while the script is still
                // inside ide.net.request would nest sandbox calls and drop
                // the outer call's instruction hook.
                QTimer::singleShot(
                    0,
                    [token, sandboxPtr, servicesPtr, owner, ref, response] {
                        if (!*token) {
                            return;
                        }
                        invokeRef(
                            sandboxPtr, ref,
                            [&response](lua_State* L) {
                                lua_pushinteger(L, response.status);
                                lua_pushlstring(
                                    L, response.body.constData(),
                                    static_cast<size_t>(response.body.size()));
                                const QByteArray error = response.error.toUtf8();
                                lua_pushlstring(L, error.constData(),
                                                static_cast<size_t>(
                                                    error.size()));
                            },
                            servicesPtr, owner);
                        releaseRef(sandboxPtr->state(), ref);
                    });
            });
    }

    /// `ide.process.run(program, args, callback)` — the arguments table must
    /// hold strings; the callback receives (exitCode, stdout, stderr, error).
    void runProcessAsync(const std::string& program,
                         const luabridge::LuaRef& arguments,
                         const luabridge::LuaRef& callback)
    {
        if (services == nullptr || !*alive || sandbox == nullptr) {
            return;
        }
        ::LightCpp::Plugin::ProcessRequest request;
        request.program = QString::fromStdString(program);
        if (arguments.isTable()) {
            const luabridge::LuaRef table = arguments;
            for (int index = 1;; ++index) {
                const luabridge::LuaRef value = table[index];
                if (value.isNil()) {
                    break;
                }
                if (!value.isString()) {
                    if (services != nullptr) {
                        services->log(QStringLiteral(
                            "[Lua %1] ide.process.run: every argument must "
                            "be a string")
                                          .arg(commands.pluginName));
                    }
                    return;
                }
                request.arguments.append(
                    QString::fromStdString(value.unsafe_cast<std::string>()));
            }
        } else if (!arguments.isNil()) {
            services->log(QStringLiteral(
                "[Lua %1] ide.process.run expects (program, argsTable, "
                "function)")
                              .arg(commands.pluginName));
            return;
        }
        const int ref = retainCallback(
            sandbox->state(), callback,
            "ide.process.run expects (program, argsTable, function)");
        asyncRefs->insert(ref);
        LuaSandbox* sandboxPtr = sandbox.get();
        ::LightCpp::Plugin::IdeServices* servicesPtr = services;
        const QString owner = commands.pluginName;
        auto token = alive;
        auto pending = asyncRefs;
        servicesPtr->runProcess(
            owner, request,
            [token, sandboxPtr, servicesPtr, owner, ref, pending](
                const ::LightCpp::Plugin::ProcessResult& result) {
                if (!*token) {
                    return;
                }
                pending->remove(ref);
                QTimer::singleShot(
                    0,
                    [token, sandboxPtr, servicesPtr, owner, ref, result] {
                        if (!*token) {
                            return;
                        }
                        invokeRef(
                            sandboxPtr, ref,
                            [&result](lua_State* L) {
                                lua_pushinteger(L, result.exitCode);
                                lua_pushlstring(
                                    L, result.standardOutput.constData(),
                                    static_cast<size_t>(
                                        result.standardOutput.size()));
                                lua_pushlstring(
                                    L, result.standardError.constData(),
                                    static_cast<size_t>(
                                        result.standardError.size()));
                                const QByteArray error = result.error.toUtf8();
                                lua_pushlstring(L, error.constData(),
                                                static_cast<size_t>(
                                                    error.size()));
                            },
                            servicesPtr, owner);
                        releaseRef(sandboxPtr->state(), ref);
                    });
            });
    }

    void showPanel(const std::string& id, const std::string& title,
                   const std::string& html)
    {
        if (services != nullptr && *alive) {
            panelIds.insert(QString::fromStdString(id));
            services->showPluginPanel(commands.pluginName,
                                      QString::fromStdString(id),
                                      QString::fromStdString(title),
                                      QString::fromStdString(html));
        }
    }

    void closePanel(const std::string& id)
    {
        if (services != nullptr && *alive) {
            panelIds.remove(QString::fromStdString(id));
            services->closePluginPanel(commands.pluginName,
                                       QString::fromStdString(id));
        }
    }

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
        if (!*alive) {
            return;  // shutdown() then the destructor both land here
        }
        *alive = false;
        // Tell the host that whatever it still shows belongs to a plugin that
        // is going away: tasks lose their status-bar entry, event
        // subscriptions stop firing. The host drops the callbacks it holds,
        // so none of them can reach the state we are about to close.
        if (services != nullptr) {
            for (int id : taskIds) {
                services->finishTask(id, false,
                                     QStringLiteral("plugin unloaded"));
            }
            for (auto it = eventRefs.constBegin(); it != eventRefs.constEnd();
                 ++it) {
                services->unsubscribe(it.key());
            }
            for (const QString& panel : panelIds) {
                services->closePluginPanel(commands.pluginName, panel);
            }
        }
        taskIds.clear();
        panelIds.clear();
        commands.active = false;
        snippets.resetActive();
        // Unregister every callback while the state still lives.
        if (sandbox != nullptr) {
            if (lua_State* L = sandbox->state()) {
                for (int ref : commands.callbacks) {
                    luaL_unref(L, LUA_REGISTRYINDEX, ref);
                }
                for (int ref : taskCancelRefs) {
                    luaL_unref(L, LUA_REGISTRYINDEX, ref);
                }
                for (int ref : eventRefs) {
                    luaL_unref(L, LUA_REGISTRYINDEX, ref);
                }
                for (int ref : *asyncRefs) {
                    luaL_unref(L, LUA_REGISTRYINDEX, ref);
                }
            }
        }
        commands.callbacks.clear();
        taskCancelRefs.clear();
        eventRefs.clear();
        asyncRefs->clear();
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
                .addFunction("isModified", [impl] {
                    return impl->editor.isModified();
                })
                .addFunction("save", [impl] { return impl->editor.save(); })
            .endNamespace()
            .beginNamespace("fs")
                .addFunction("read", [impl](const std::string& path) {
                    return impl->fs.read(path);
                })
                .addFunction("write",
                             [impl](const std::string& path,
                                    const std::string& text) {
                                 return impl->fs.write(path, text);
                             })
                .addFunction("exists", [impl](const std::string& path) {
                    return impl->fs.exists(path);
                })
                .addFunction("list", [impl](const std::string& path) {
                    return impl->fs.list(path);
                })
            .endNamespace()
            .beginNamespace("context")
                .addFunction("projectPath", [impl] {
                    return impl->context.projectPath();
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
                .addFunction("notify",
                             [impl](const std::string& title,
                                    const std::string& message) {
                                 if (impl->services == nullptr) {
                                     return;
                                 }
                                 ::LightCpp::Plugin::Notification notification;
                                 notification.id = QStringLiteral("lua-notify-")
                                     + impl->commands.pluginName;
                                 notification.title =
                                     QString::fromStdString(title);
                                 notification.message =
                                     QString::fromStdString(message);
                                 impl->services->showNotification(
                                     impl->commands.pluginName, notification);
                             })
                .addFunction("showPanel",
                             [impl](const std::string& id,
                                    const std::string& title,
                                    const std::string& html) {
                                 impl->showPanel(id, title, html);
                             })
                .addFunction("closePanel", [impl](const std::string& id) {
                    impl->closePanel(id);
                })
            .endNamespace()
            .beginNamespace("output")
                .addFunction("append",
                             [impl](const std::string& channel,
                                    const std::string& text) {
                                 if (impl->services == nullptr) {
                                     return;
                                 }
                                 impl->services->appendOutput(
                                     QString::fromStdString(channel),
                                     QString::fromStdString(text));
                             })
                .addFunction("clear", [impl](const std::string& channel) {
                    if (impl->services != nullptr) {
                        impl->services->clearOutput(
                            QString::fromStdString(channel));
                    }
                })
            .endNamespace()
            .beginNamespace("task")
                .addFunction("begin",
                             [impl](const std::string& title,
                                    const luabridge::LuaRef& callback) {
                                 return impl->startTask(title, callback);
                             })
                .addFunction("progress",
                             [impl](int id, int percent,
                                    const std::string& message) {
                                 impl->taskProgress(id, percent, message);
                             })
                .addFunction("finish",
                             [impl](int id, bool success,
                                    const std::string& message) {
                                 impl->finishTask(id, success, message);
                             })
                .addFunction("isCancelled", [impl](int id) {
                    return impl->taskCancelled(id);
                })
            .endNamespace()
            .beginNamespace("event")
                .addFunction("on",
                             [impl](const std::string& name,
                                    const luabridge::LuaRef& callback) {
                                 return impl->subscribeEvent(name, callback);
                             })
                .addFunction("off", [impl](int id) {
                    impl->unsubscribeEvent(id);
                })
            .endNamespace()
            .beginNamespace("net")
                .addFunction("request",
                             [impl](const std::string& url,
                                    const luabridge::LuaRef& callback) {
                                 impl->requestAsync(QStringLiteral("GET"),
                                                    QString::fromStdString(url),
                                                    {}, callback);
                             })
                .addFunction("post",
                             [impl](const std::string& url,
                                    const std::string& body,
                                    const luabridge::LuaRef& callback) {
                                 impl->requestAsync(
                                     QStringLiteral("POST"),
                                     QString::fromStdString(url),
                                     QByteArray::fromStdString(body), callback);
                             })
            .endNamespace()
            .beginNamespace("process")
                .addFunction("run",
                             [impl](const std::string& program,
                                    const luabridge::LuaRef& arguments,
                                    const luabridge::LuaRef& callback) {
                                 impl->runProcessAsync(program, arguments,
                                                       callback);
                             })
            .endNamespace()
            .beginNamespace("tools")
                .addFunction("directory", [impl] {
                    const QString dir = impl->services != nullptr
                        ? impl->services->toolsDirectory()
                        : QString();
                    return dir.toStdString();
                })
                .addFunction("download",
                             [impl](const std::string& url,
                                    const std::string& fileName) {
                                 if (impl->services == nullptr) {
                                     return;
                                 }
                                 impl->services->downloadTool(
                                     QString::fromStdString(url),
                                     QString::fromStdString(fileName), nullptr);
                             })
                .addFunction("openExternal",
                             [impl](const std::string& url) {
                                 if (impl->services == nullptr) {
                                     return;
                                 }
                                 impl->services->openExternalUrl(
                                     QString::fromStdString(url));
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

/// The plugin-local `require`: a module inside the plugin's own directory,
/// addressed relative to it. Dots are Lua's path separator, so
/// require("config.util") loads <plugin dir>/config/util.lua. Absolute paths,
/// drive letters and ".." never resolve, and canonicalFilePath() also rejects
/// a symlink that points outside the directory. `package` stays closed: this
/// is the only module loader a script has.
int luaRequire(lua_State* L)
{
    size_t nameLength = 0;
    const char* rawName = luaL_checklstring(L, 1, &nameLength);
    size_t dirLength = 0;
    const char* rawDir = lua_tolstring(L, lua_upvalueindex(1), &dirLength);
    const QString dir = QString::fromUtf8(rawDir, qsizetype(dirLength));

    QString relative =
        QString::fromUtf8(rawName, qsizetype(nameLength)).trimmed();
    relative.replace(QLatin1Char('.'), QLatin1Char('/'));
    if (relative.isEmpty() || QDir::isAbsolutePath(relative)
        || relative.contains(QLatin1String(".."))
        || relative.contains(QLatin1Char('\\'))
        || relative.contains(QLatin1Char(':'))) {
        return luaL_error(L, "require: '%s' is outside the plugin directory",
                          rawName);
    }
    if (!relative.endsWith(QLatin1String(".lua"))) {
        relative += QLatin1String(".lua");
    }
    const QFileInfo directoryInfo(dir);
    const QString canonicalDir = directoryInfo.canonicalFilePath();
    const QString path =
        QFileInfo(QDir(dir).filePath(relative)).canonicalFilePath();
    if (canonicalDir.isEmpty() || path.isEmpty()
        || !path.startsWith(canonicalDir + QLatin1Char('/'))) {
        return luaL_error(L,
                          "require: cannot find '%s' in the plugin directory",
                          rawName);
    }
    const QByteArray key = path.toUtf8();

    // package.loaded equivalent: a module runs once.
    lua_getfield(L, LUA_REGISTRYINDEX, "lightcpp.require.modules");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, key.constData());
        if (!lua_isnil(L, -1)) {
            lua_remove(L, -2);  // the cache table
            return 1;
        }
        lua_pop(L, 1);  // the nil result
    }
    lua_pop(L, 1);  // the cache table (or the non-table value)

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return luaL_error(L, "require: cannot read '%s'", rawName);
    }
    const QByteArray code = file.readAll();
    const QByteArray chunkName = "@" + path.toUtf8();
    if (luaL_loadbuffer(L, code.constData(), static_cast<size_t>(code.size()),
                        chunkName.constData())
        != LUA_OK) {
        return lua_error(L);  // the compiler's message is on the stack
    }
    lua_call(L, 0, 1);  // errors longjmp to the sandbox's protected call
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }

    lua_getfield(L, LUA_REGISTRYINDEX, "lightcpp.require.modules");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, "lightcpp.require.modules");
    }
    lua_pushvalue(L, -2);  // the module value
    lua_setfield(L, -2, key.constData());
    lua_pop(L, 1);  // the cache table
    return 1;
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

bool EditorApi::isModified() const
{
    return services != nullptr && services->isActiveEditorModified();
}

bool EditorApi::save()
{
    if (services == nullptr) {
        return false;
    }
    QString error;
    const bool ok = services->saveActiveEditor(&error);
    if (!ok && !error.isEmpty()) {
        services->log(QStringLiteral("[Lua] save failed: %1").arg(error));
    }
    return ok;
}

std::string FsApi::read(const std::string& path) const
{
    if (services == nullptr) {
        return {};
    }
    if (!allowRead) {
        services->log(QStringLiteral(
            "[Lua] read refused: the plugin did not declare "
            "filesystem.read"));
        return {};
    }
    QByteArray data;
    QString error;
    if (!services->readFile(QString::fromStdString(path), &data, &error)) {
        services->log(QStringLiteral("[Lua] read failed: %1").arg(error));
        return {};
    }
    return QString::fromUtf8(data).toStdString();
}

bool FsApi::write(const std::string& path, const std::string& text)
{
    if (services == nullptr) {
        return false;
    }
    if (!allowWrite) {
        services->log(QStringLiteral(
            "[Lua] write refused: the plugin did not declare "
            "filesystem.write"));
        return false;
    }
    QString error;
    const QString target = QString::fromStdString(path);
    if (!services->writeFile(target, QByteArray::fromStdString(text), &error)) {
        services->log(QStringLiteral("[Lua] write failed: %1").arg(error));
        return false;
    }
    return true;
}

bool FsApi::exists(const std::string& path) const
{
    // Existence is file metadata: it belongs to the same grant as reading.
    return allowRead && QFileInfo::exists(QString::fromStdString(path));
}

std::vector<std::string> FsApi::list(const std::string& path) const
{
    std::vector<std::string> names;
    if (services == nullptr || !allowRead) {
        if (services != nullptr) {
            services->log(QStringLiteral(
                "[Lua] list refused: the plugin did not declare "
                "filesystem.read"));
        }
        return names;
    }
    const QStringList entries =
        services->listDirectory(QString::fromStdString(path));
    names.reserve(static_cast<size_t>(entries.size()));
    for (const QString& entry : entries) {
        names.push_back(entry.toStdString());
    }
    return names;
}

std::string ContextApi::projectPath() const
{
    return services != nullptr
               ? services->activeProjectPath().toStdString()
               : std::string();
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
    // The script's header is its permission declaration. ide.fs.* checks
    // these flags per call; an undeclared script gets an explicit refusal in
    // the plugin log rather than silent access.
    const ::LightCpp::Plugin::PluginManifest manifest =
        ::LightCpp::Plugin::readPluginManifest(info.absoluteFilePath());

    auto impl = std::make_unique<LuaPlugin::Impl>();
    impl->services = services;
    impl->sandbox = std::make_unique<LuaSandbox>(limits);
    if (!impl->sandbox->valid()) {
        result.error = QStringLiteral("out of memory creating the Lua state");
        return result;
    }
    impl->log.services = services;
    impl->editor.services = services;
    impl->fs.services = services;
    impl->fs.allowRead = ::LightCpp::Plugin::manifestHasPermission(
        manifest, QStringLiteral("filesystem.read"));
    impl->fs.allowWrite = ::LightCpp::Plugin::manifestHasPermission(
        manifest, QStringLiteral("filesystem.write"));
    impl->context.services = services;
    impl->ui.services = services;
    impl->ui.undo = &impl->uiUndo;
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

    // The sandbox removed the standard `require`; this one is scoped to the
    // script's own directory, so a plugin can split itself into modules
    // without gaining any way to load code from elsewhere.
    {
        lua_State* L = impl->sandbox->state();
        const QByteArray pluginDir = info.absolutePath().toUtf8();
        lua_pushlstring(L, pluginDir.constData(),
                        static_cast<size_t>(pluginDir.size()));
        lua_pushcclosure(L, luaRequire, 1);
        lua_setglobal(L, "require");
    }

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
