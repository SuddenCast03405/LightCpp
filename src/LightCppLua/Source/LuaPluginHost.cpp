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
#include "LightCpp/Plugin/PluginStorage.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QTimer>

#include <algorithm>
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
    /// Binary-safe read: the returned std::string holds the raw file bytes.
    std::string read(const std::string& path) const;
    bool readBytes(const std::string& path, std::string* data,
                   std::string* error) const;
    bool write(const std::string& path, const std::string& text);
    bool writeBytes(const std::string& path, const std::string& data,
                    std::string* error);
    bool exists(const std::string& path) const;
    std::vector<std::string> list(const std::string& path) const;
    /// Last error from any fs call (empty when the last call succeeded).
    [[nodiscard]] std::string lastErrorText() const { return lastError; }

    ::LightCpp::Plugin::IdeServices* services;
    /// Whether the script's header declared filesystem.read / .write. The
    /// host mediates every call, so an undeclared script fails instead of
    /// quietly gaining the access the manifest never asked for.
    bool allowRead = false;
    bool allowWrite = false;
    mutable std::string lastError;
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
    struct SurfaceEntry {
        ::LightCpp::Plugin::SurfaceRole role;
        ::LightCpp::Plugin::SurfaceRoleStyle style;
    };
    QList<Entry> menuTitles;
    QList<Entry> actionTexts;
    bool hasOriginalOpacity = false;
    double originalOpacity = 1.0;
    QList<SurfaceEntry> surfaceStyles;

    void noteMenuTitle(const QString& id, const QString& original)
    {
        menuTitles.append(Entry{id, original});
    }
    void noteActionText(const QString& id, const QString& original)
    {
        actionTexts.append(Entry{id, original});
    }
    void noteWindowOpacity(double original)
    {
        if (!hasOriginalOpacity) {
            hasOriginalOpacity = true;
            originalOpacity = original;
        }
    }
    void noteSurfaceStyle(::LightCpp::Plugin::SurfaceRole role,
                          const ::LightCpp::Plugin::SurfaceRoleStyle& original)
    {
        surfaceStyles.append(SurfaceEntry{role, original});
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

/// Convert a Lua value at `index` to JSON. Functions, userdata and tables
/// with non-string / non-sequence keys without a JSON spelling are refused
/// instead of being silently dropped. `nil` becomes JSON null.
bool luaValueToJson(lua_State* L, int index, QJsonValue& out, int depth = 0)
{
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
    case LUA_TNIL:
        out = QJsonValue(QJsonValue::Null);
        return true;
    case LUA_TBOOLEAN:
        out = QJsonValue(lua_toboolean(L, index) != 0);
        return true;
    case LUA_TNUMBER:
        out = QJsonValue(static_cast<double>(lua_tonumber(L, index)));
        return true;
    case LUA_TSTRING: {
        size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        out = QJsonValue(QString::fromUtf8(text, static_cast<qsizetype>(length)));
        return true;
    }
    case LUA_TTABLE: {
        if (depth >= 32) {
            return false;
        }
        // Decide array vs object first: keys 1..n with no holes is an
        // array; an empty table is an array as well.
        int count = 0;
        lua_Integer maxIndex = 0;
        bool allPositiveIntegers = true;
        lua_pushnil(L);
        while (lua_next(L, index) != 0) {
            if (lua_type(L, -2) == LUA_TNUMBER && lua_isinteger(L, -2)) {
                const lua_Integer key = lua_tointeger(L, -2);
                if (key >= 1) {
                    if (key > maxIndex) {
                        maxIndex = key;
                    }
                } else {
                    allPositiveIntegers = false;
                }
            } else {
                allPositiveIntegers = false;
            }
            ++count;
            lua_pop(L, 1);  // value; key stays for lua_next
        }
        const bool isArray = count == 0
                             || (allPositiveIntegers
                                 && maxIndex == static_cast<lua_Integer>(count));
        if (isArray) {
            QJsonArray array;
            for (lua_Integer i = 1; i <= maxIndex; ++i) {
                lua_rawgeti(L, index, static_cast<lua_Integer>(i));
                QJsonValue value;
                const bool ok = luaValueToJson(L, -1, value, depth + 1);
                lua_pop(L, 1);
                if (!ok) {
                    return false;
                }
                array.append(value);
            }
            out = array;
            return true;
        }
        QJsonObject object;
        lua_pushnil(L);
        while (lua_next(L, index) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING) {
                lua_pop(L, 1);
                return false;
            }
            size_t keyLength = 0;
            const char* keyText = lua_tolstring(L, -2, &keyLength);
            const QString key =
                QString::fromUtf8(keyText, static_cast<qsizetype>(keyLength));
            QJsonValue value;
            const bool ok = luaValueToJson(L, -1, value, depth + 1);
            lua_pop(L, 1);
            if (!ok) {
                return false;
            }
            object.insert(key, value);
        }
        out = object;
        return true;
    }
    default:
        return false;
    }
}

/// Build a widget spec object from a Lua table, tolerating function-valued
/// fields (event handlers) by skipping them rather than rejecting the table.
QJsonObject luaSpecToJson(lua_State* L, int index)
{
    QJsonObject result;
    if (L == nullptr || lua_type(L, index) != LUA_TTABLE) {
        return result;
    }
    index = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING) {
            size_t keyLength = 0;
            const char* keyText = lua_tolstring(L, -2, &keyLength);
            const QString key =
                QString::fromUtf8(keyText, static_cast<qsizetype>(keyLength));
            const int valueType = lua_type(L, -1);
            if (valueType != LUA_TFUNCTION && valueType != LUA_TUSERDATA
                && valueType != LUA_TTHREAD) {
                QJsonValue value;
                if (luaValueToJson(L, -1, value)) {
                    result.insert(key, value);
                }
            }
        }
        lua_pop(L, 1);
    }
    return result;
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
    /// Directory holding this script (for relative resources).
    std::string pluginDir;
    /// Lua registry refs for declarative widget event callbacks, keyed by
    /// "kind/plugin/id" (released on unload or replacement).
    QHash<QString, int> uiCallbackRefs;
    QHash<QString, QString> panelTitles;

    /// <config>/plugins/<sanitized plugin id>, created on demand.
    QString storageDirectory() const
    {
        if (services == nullptr) {
            return {};
        }
        const QString pluginsRoot =
            QDir(services->pluginConfigRoot()).filePath(QStringLiteral("plugins"));
        const ::LightCpp::Plugin::PluginStorage storage(pluginsRoot,
                                                        commands.pluginName);
        QString error;
        if (!storage.ensure(&error)) {
            return {};
        }
        return storage.directory();
    }

    /// Confined path inside storageDirectory(), or empty with error set.
    QString storagePath(const std::string& name, std::string* error) const
    {
        if (services == nullptr) {
            if (error != nullptr) {
                *error = "plugin storage is not available";
            }
            return {};
        }
        const QString pluginsRoot =
            QDir(services->pluginConfigRoot()).filePath(QStringLiteral("plugins"));
        const ::LightCpp::Plugin::PluginStorage storage(pluginsRoot,
                                                        commands.pluginName);
        if (name.empty()) {
            if (error != nullptr) {
                *error = "empty storage file name";
            }
            return {};
        }
        const QString path =
            storage.filePath(QString::fromStdString(name));
        if (path.isEmpty() && error != nullptr) {
            *error = "invalid storage file name: " + name;
        }
        return path;
    }

    /// Keep (or replace) the Lua callback for `key`; returns its registry
    /// ref. A nil/non-function keeps the existing callback when present.
    int setUiCallback(const QString& key, lua_State* L, int index)
    {
        if (L == nullptr) {
            return LUA_NOREF;
        }
        if (index > 0 && !lua_isnoneornil(L, index)) {
            if (!lua_isfunction(L, index)) {
                return LUA_NOREF;
            }
            lua_pushvalue(L, index);
            const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
            if (const int old = uiCallbackRefs.value(key, LUA_NOREF);
                old != LUA_NOREF) {
                releaseRef(L, old);
            }
            uiCallbackRefs.insert(key, ref);
            return ref;
        }
        return uiCallbackRefs.value(key, LUA_NOREF);
    }

    std::function<void(const QString&, const QJsonObject&)>
    uiEventCallback(int ref)
    {
        if (ref == LUA_NOREF || services == nullptr || sandbox == nullptr) {
            return {};
        }
        LuaSandbox* sandboxPtr = sandbox.get();
        ::LightCpp::Plugin::IdeServices* servicesPtr = services;
        const QString owner = commands.pluginName;
        auto token = alive;
        return [token, sandboxPtr, servicesPtr, owner, ref](
                   const QString& action, const QJsonObject& payload) {
            if (!*token) {
                return;
            }
            invokeRef(
                sandboxPtr, ref,
                [action, payload](lua_State* L) {
                    const QByteArray utf8 = action.toUtf8();
                    lua_pushlstring(L, utf8.constData(),
                                    static_cast<size_t>(utf8.size()));
                    pushJsonValue(L, QJsonValue(payload));
                },
                servicesPtr, owner);
        };
    }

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

    /// Shared tail of ide.process.run: run `request` and answer Lua with
    /// (exitCode, stdout, stderr, error[, resultTable]). `ref` is an already
    /// retained LUA_REGISTRYINDEX reference to the callback.
    void runProcessRequest(::LightCpp::Plugin::ProcessRequest request,
                           int ref)
    {
        if (services == nullptr || !*alive || sandbox == nullptr
            || ref == LUA_NOREF) {
            return;
        }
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
                                // Fifth value: full result metadata. Older
                                // scripts ignore extra Lua return values.
                                lua_createtable(L, 0, 6);
                                lua_pushboolean(L, result.started ? 1 : 0);
                                lua_setfield(L, -2, "started");
                                lua_pushboolean(L, result.timedOut ? 1 : 0);
                                lua_setfield(L, -2, "timedOut");
                                lua_pushboolean(L, result.crashed ? 1 : 0);
                                lua_setfield(L, -2, "crashed");
                                lua_pushinteger(L, result.exitCode);
                                lua_setfield(L, -2, "exitCode");
                                lua_pushnumber(
                                    L, static_cast<lua_Number>(result.durationMs));
                                lua_setfield(L, -2, "durationMs");
                                const QByteArray errorText =
                                    result.error.toUtf8();
                                lua_pushlstring(
                                    L, errorText.constData(),
                                    static_cast<size_t>(errorText.size()));
                                lua_setfield(L, -2, "error");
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
            const QString key = QString::fromStdString(id);
            panelIds.insert(key);
            if (!title.empty()) {
                panelTitles.insert(key, QString::fromStdString(title));
            }
            services->showPluginPanel(commands.pluginName, key,
                                      QString::fromStdString(title),
                                      QString::fromStdString(html));
        }
    }

    void closePanel(const std::string& id)
    {
        if (services != nullptr && *alive) {
            const QString key = QString::fromStdString(id);
            panelIds.remove(key);
            panelTitles.remove(key);
            services->closePluginPanel(commands.pluginName, key);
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
        for (auto it = uiUndo.surfaceStyles.crbegin();
             it != uiUndo.surfaceStyles.crend(); ++it) {
            services->setSurfaceStyle(it->role, it->style);
        }
        if (uiUndo.hasOriginalOpacity) {
            services->setWindowOpacity(uiUndo.originalOpacity);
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
            // Remove every declarative UI extension this script registered
            // (panels, sidebar pages, status widgets, menus, settings pages).
            services->removePluginUi(commands.pluginName);
        }
        taskIds.clear();
        panelIds.clear();
        panelTitles.clear();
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
                for (auto it = uiCallbackRefs.constBegin();
                     it != uiCallbackRefs.constEnd(); ++it) {
                    luaL_unref(L, LUA_REGISTRYINDEX, it.value());
                }
            }
        }
        commands.callbacks.clear();
        taskCancelRefs.clear();
        eventRefs.clear();
        asyncRefs->clear();
        uiCallbackRefs.clear();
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

constexpr const char* kImplRegistryKey = "lightcpp.lua.impl";

LuaPlugin::Impl* implOf(lua_State* L)
{
    if (L == nullptr) {
        return nullptr;
    }
    lua_getfield(L, LUA_REGISTRYINDEX, kImplRegistryKey);
    auto* impl = static_cast<LuaPlugin::Impl*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return impl;
}

bool luaBytes(lua_State* L, int index, std::string* out)
{
    if (L == nullptr || out == nullptr || !lua_isstring(L, index)) {
        return false;
    }
    size_t length = 0;
    const char* data = lua_tolstring(L, index, &length);
    out->assign(data, length);
    return true;
}

void pushStringArray(lua_State* L, const QStringList& items)
{
    lua_createtable(L, static_cast<int>(items.size()), 0);
    int index = 1;
    for (const QString& item : items) {
        const QByteArray bytes = item.toUtf8();
        lua_pushlstring(L, bytes.constData(),
                        static_cast<size_t>(bytes.size()));
        lua_rawseti(L, -2, index++);
    }
}

void pushOkError(lua_State* L, bool ok, const std::string& error)
{
    lua_pushboolean(L, ok ? 1 : 0);
    lua_pushlstring(L, error.data(), error.size());
}

bool requireFsPermission(LuaPlugin::Impl* impl, bool write, std::string* error)
{
    if (impl == nullptr || impl->services == nullptr) {
        if (error != nullptr) {
            *error = "filesystem service is not available";
        }
        return false;
    }
    if (write && !impl->fs.allowWrite) {
        if (error != nullptr) {
            *error = "write refused: the plugin did not declare "
                     "filesystem.write";
        }
        return false;
    }
    if (!write && !impl->fs.allowRead) {
        if (error != nullptr) {
            *error = "read refused: the plugin did not declare "
                     "filesystem.read";
        }
        return false;
    }
    return true;
}

bool ensureParentDirectory(const QString& path, QString* error)
{
    const QString parent = QFileInfo(path).absolutePath();
    if (parent.isEmpty() || QDir().mkpath(parent)) {
        return true;
    }
    if (error != nullptr) {
        *error = QStringLiteral("cannot create %1")
                     .arg(QDir::toNativeSeparators(parent));
    }
    return false;
}

int luaFsRead(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string path;
    if (!luaBytes(L, 1, &path) || impl == nullptr) {
        lua_pushlstring(L, "", 0);
        lua_pushliteral(L, "invalid path");
        return 2;
    }
    std::string data;
    std::string error;
    impl->fs.readBytes(path, &data, &error);
    lua_pushlstring(L, data.data(), data.size());
    lua_pushlstring(L, error.data(), error.size());
    return 2;
}

int luaFsWrite(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string path;
    std::string data;
    if (!luaBytes(L, 1, &path) || !luaBytes(L, 2, &data)
        || impl == nullptr) {
        std::string error = "ide.fs.write expects (path, data)";
        pushOkError(L, false, error);
        return 2;
    }
    std::string error;
    const bool ok = impl->fs.writeBytes(path, data, &error);
    pushOkError(L, ok, error);
    return 2;
}

int luaFsLastError(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const std::string text =
        impl != nullptr ? impl->fs.lastErrorText() : std::string();
    lua_pushlstring(L, text.data(), text.size());
    return 1;
}

int luaFsDelete(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string error;
    if (!requireFsPermission(impl, true, &error)) {
        pushOkError(L, false, error);
        return 2;
    }
    std::string rawPath;
    if (!luaBytes(L, 1, &rawPath)) {
        pushOkError(L, false, "ide.fs.delete expects (path)");
        return 2;
    }
    const QString path = QString::fromStdString(rawPath);
    const QFileInfo info(path);
    bool ok = false;
    if (!info.exists()) {
        error = "path does not exist";
    } else if (info.isDir()) {
        ok = QDir(path).removeRecursively();
        if (!ok) {
            error = "cannot remove directory";
        }
    } else {
        ok = QFile::remove(path);
        if (!ok) {
            error = "cannot remove file";
        }
    }
    pushOkError(L, ok, error);
    return 2;
}

int luaFsRename(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string error;
    if (!requireFsPermission(impl, true, &error)) {
        pushOkError(L, false, error);
        return 2;
    }
    std::string rawFrom;
    std::string rawTo;
    if (!luaBytes(L, 1, &rawFrom) || !luaBytes(L, 2, &rawTo)) {
        pushOkError(L, false, "ide.fs.rename expects (from, to)");
        return 2;
    }
    QString errorMessage;
    const QString from = QString::fromStdString(rawFrom);
    const QString to = QString::fromStdString(rawTo);
    bool ok = ensureParentDirectory(to, &errorMessage);
    if (ok) {
        const QFileInfo info(from);
        if (!info.exists()) {
            ok = false;
            errorMessage = QStringLiteral("source path does not exist");
        } else if (info.isDir()) {
            ok = QDir().rename(from, to);
            if (!ok) {
                errorMessage = QStringLiteral("cannot rename directory");
            }
        } else {
            if (QFileInfo::exists(to)) {
                QFile::remove(to);
            }
            ok = QFile::rename(from, to);
            if (!ok) {
                errorMessage = QStringLiteral("cannot rename file");
            }
        }
    }
    pushOkError(L, ok, errorMessage.toStdString());
    return 2;
}

int luaFsMkdir(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string error;
    if (!requireFsPermission(impl, true, &error)) {
        pushOkError(L, false, error);
        return 2;
    }
    std::string rawPath;
    if (!luaBytes(L, 1, &rawPath)) {
        pushOkError(L, false, "ide.fs.mkdir expects (path)");
        return 2;
    }
    const bool ok = QDir().mkpath(QString::fromStdString(rawPath));
    pushOkError(L, ok, ok ? std::string()
                          : std::string("cannot create directory"));
    return 2;
}

int luaFsCopy(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string error;
    if (!requireFsPermission(impl, false, &error)
        || !requireFsPermission(impl, true, &error)) {
        pushOkError(L, false, error);
        return 2;
    }
    std::string rawFrom;
    std::string rawTo;
    if (!luaBytes(L, 1, &rawFrom) || !luaBytes(L, 2, &rawTo)) {
        pushOkError(L, false, "ide.fs.copy expects (from, to)");
        return 2;
    }
    QString errorMessage;
    const QString from = QString::fromStdString(rawFrom);
    const QString to = QString::fromStdString(rawTo);
    bool ok = ensureParentDirectory(to, &errorMessage);
    if (ok) {
        if (!QFileInfo::exists(from)) {
            ok = false;
            errorMessage = QStringLiteral("source path does not exist");
        } else {
            if (QFileInfo::exists(to)) {
                QFile::remove(to);
            }
            ok = QFile::copy(from, to);
            if (!ok) {
                errorMessage = QStringLiteral("cannot copy file");
            }
        }
    }
    pushOkError(L, ok, errorMessage.toStdString());
    return 2;
}

int luaFsStat(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string error;
    if (!requireFsPermission(impl, false, &error)) {
        lua_pushnil(L);
        lua_pushlstring(L, error.data(), error.size());
        return 2;
    }
    std::string rawPath;
    if (!luaBytes(L, 1, &rawPath)) {
        lua_pushnil(L);
        lua_pushliteral(L, "ide.fs.stat expects (path)");
        return 2;
    }
    const QString path = QString::fromStdString(rawPath);
    const QFileInfo info(path);
    if (!info.exists()) {
        lua_pushnil(L);
        lua_pushliteral(L, "not found");
        return 2;
    }
    lua_createtable(L, 0, 12);
    auto setBool = [L](const char* key, bool value) {
        lua_pushboolean(L, value ? 1 : 0);
        lua_setfield(L, -2, key);
    };
    auto setString = [L](const char* key, const QString& value) {
        const QByteArray bytes = value.toUtf8();
        lua_pushlstring(L, bytes.constData(), static_cast<size_t>(bytes.size()));
        lua_setfield(L, -2, key);
    };
    setBool("exists", true);
    setBool("isFile", info.isFile());
    setBool("isDir", info.isDir());
    setBool("isSymlink", info.isSymLink());
    setBool("isReadable", info.isReadable());
    setBool("isWritable", info.isWritable());
    setBool("isHidden", info.isHidden());
    lua_pushnumber(L, static_cast<lua_Number>(info.size()));
    lua_setfield(L, -2, "size");
    lua_pushinteger(L, static_cast<lua_Integer>(info.lastModified().toSecsSinceEpoch()));
    lua_setfield(L, -2, "modified");
    lua_pushnumber(L, static_cast<lua_Number>(info.lastModified().toMSecsSinceEpoch()));
    lua_setfield(L, -2, "modifiedMs");
    setString("lastModified", info.lastModified().toString(Qt::ISODate));
    setString("path", path);
    setString("absolutePath", info.absoluteFilePath());
    setString("fileName", info.fileName());
    setString("suffix", info.suffix());
    return 1;
}

// --- plugin storage --------------------------------------------------------

int luaStorageRoot(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const QString root = impl != nullptr ? impl->storageDirectory() : QString();
    const QByteArray bytes = root.toUtf8();
    lua_pushlstring(L, bytes.constData(), static_cast<size_t>(bytes.size()));
    return 1;
}

int luaStoragePath(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        lua_pushnil(L);
        lua_pushliteral(L, "ide.storage.path expects (name)");
        return 2;
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        lua_pushnil(L);
        lua_pushlstring(L, error.data(), error.size());
        return 2;
    }
    const QByteArray bytes = path.toUtf8();
    lua_pushlstring(L, bytes.constData(), static_cast<size_t>(bytes.size()));
    lua_pushliteral(L, "");
    return 2;
}

int luaStorageRead(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        lua_pushlstring(L, "", 0);
        lua_pushliteral(L, "ide.storage.read expects (name)");
        return 2;
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        lua_pushlstring(L, "", 0);
        lua_pushlstring(L, error.data(), error.size());
        return 2;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        const std::string message = file.errorString().toStdString();
        lua_pushlstring(L, "", 0);
        lua_pushlstring(L, message.data(), message.size());
        return 2;
    }
    const QByteArray data = file.readAll();
    lua_pushlstring(L, data.constData(), static_cast<size_t>(data.size()));
    lua_pushliteral(L, "");
    return 2;
}

int luaStorageWrite(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string data;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name) || !luaBytes(L, 2, &data)) {
        pushOkError(L, false, "ide.storage.write expects (name, data)");
        return 2;
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        pushOkError(L, false, error);
        return 2;
    }
    QString mkdirError;
    if (!ensureParentDirectory(path, &mkdirError)) {
        pushOkError(L, false, mkdirError.toStdString());
        return 2;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        pushOkError(L, false, file.errorString().toStdString());
        return 2;
    }
    const qint64 written =
        file.write(data.data(), static_cast<qint64>(data.size()));
    if (written != static_cast<qint64>(data.size()) || !file.flush()) {
        pushOkError(L, false, file.errorString().toStdString());
        return 2;
    }
    file.close();
    pushOkError(L, true, std::string());
    return 2;
}

int luaStorageExists(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const QString path = impl->storagePath(name, &error);
    lua_pushboolean(L, !path.isEmpty() && QFileInfo::exists(path));
    return 1;
}

int luaStorageDelete(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        pushOkError(L, false, "ide.storage.delete expects (name)");
        return 2;
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        pushOkError(L, false, error);
        return 2;
    }
    const QFileInfo info(path);
    bool ok = true;
    if (!info.exists()) {
        ok = true;
    } else if (info.isDir()) {
        ok = QDir(path).removeRecursively();
        if (!ok) {
            error = "cannot remove directory";
        }
    } else {
        ok = QFile::remove(path);
        if (!ok) {
            error = "cannot remove file";
        }
    }
    pushOkError(L, ok, error);
    return 2;
}

int luaStorageList(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    QStringList entries;
    if (impl != nullptr) {
        std::string sub;
        luaBytes(L, 1, &sub);
        QString dir;
        std::string error;
        if (sub.empty()) {
            dir = impl->storageDirectory();
        } else {
            dir = impl->storagePath(sub, &error);
        }
        if (!dir.isEmpty()) {
            entries = QDir(dir).entryList(
                QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
                QDir::Name | QDir::IgnoreCase);
        }
    }
    pushStringArray(L, entries);
    return 1;
}

int luaStorageMkdir(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        pushOkError(L, false, "ide.storage.mkdir expects (name)");
        return 2;
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        pushOkError(L, false, error);
        return 2;
    }
    const bool ok = QDir().mkpath(path);
    pushOkError(L, ok, ok ? std::string()
                          : std::string("cannot create directory"));
    return 2;
}

int luaStorageReadJson(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        lua_pushnil(L);
        lua_pushliteral(L, "ide.storage.readJson expects (name)");
        return 2;
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        lua_pushnil(L);
        lua_pushlstring(L, error.data(), error.size());
        return 2;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (!file.exists()) {
            lua_pushnil(L);
            lua_pushliteral(L, "");
            return 2;
        }
        const std::string message = file.errorString().toStdString();
        lua_pushnil(L);
        lua_pushlstring(L, message.data(), message.size());
        return 2;
    }
    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        const std::string message = parseError.errorString().toStdString();
        lua_pushnil(L);
        lua_pushlstring(L, message.data(), message.size());
        return 2;
    }
    pushJsonValue(L, document.isObject() ? QJsonValue(document.object())
                                         : QJsonValue(document.array()));
    lua_pushliteral(L, "");
    return 2;
}

int luaStorageWriteJson(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string name;
    std::string error;
    if (impl == nullptr || !luaBytes(L, 1, &name)) {
        pushOkError(L, false, "ide.storage.writeJson expects (name, value)");
        return 2;
    }
    QJsonValue value;
    if (!luaValueToJson(L, 2, value)) {
        return luaL_error(L, "ide.storage.writeJson: value cannot be "
                             "represented as JSON");
    }
    const QString path = impl->storagePath(name, &error);
    if (path.isEmpty()) {
        pushOkError(L, false, error);
        return 2;
    }
    QString mkdirError;
    if (!ensureParentDirectory(path, &mkdirError)) {
        pushOkError(L, false, mkdirError.toStdString());
        return 2;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        pushOkError(L, false, file.errorString().toStdString());
        return 2;
    }
    const QJsonDocument document =
        value.isArray() ? QJsonDocument(value.toArray())
                        : QJsonDocument(value.toObject());
    const QByteArray bytes = document.toJson(QJsonDocument::Indented);
    const bool ok = file.write(bytes) == bytes.size() && file.flush();
    file.close();
    pushOkError(L, ok, ok ? std::string()
                          : file.errorString().toStdString());
    return 2;
}

// --- settings (preferences dot paths) --------------------------------------

int luaSettingKeys(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    QStringList keys;
    if (impl != nullptr && impl->services != nullptr) {
        keys = impl->services->settingKeys();
    }
    pushStringArray(L, keys);
    return 1;
}

int luaSettingGet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string key;
    if (impl == nullptr || impl->services == nullptr
        || !luaBytes(L, 1, &key)) {
        lua_pushnil(L);
        return 1;
    }
    const QString json = impl->services->settingValue(
        QString::fromStdString(key));
    if (json.isEmpty()) {
        lua_pushnil(L);
        return 1;
    }
    QJsonValue value;
    if (!::LightCpp::Plugin::detail::parsePluginJsonValue(json, &value)) {
        lua_pushnil(L);
        return 1;
    }
    pushJsonValue(L, value);
    return 1;
}

int luaSettingSet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        lua_pushboolean(L, 0);
        return 1;
    }
    std::string key;
    if (!luaBytes(L, 1, &key)) {
        return luaL_error(L, "ide.settings.set expects a string key");
    }
    QJsonValue value;
    if (!luaValueToJson(L, 2, value)) {
        return luaL_error(L, "ide.settings.set: value cannot be represented "
                             "as JSON");
    }
    const QString json = ::LightCpp::Plugin::detail::compactPluginJson(value);
    lua_pushboolean(L, impl->services->setSettingValue(
                           QString::fromStdString(key), json)
                           ? 1
                           : 0);
    return 1;
}

int luaSettingClear(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string key;
    if (impl == nullptr || impl->services == nullptr
        || !luaBytes(L, 1, &key)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    lua_pushboolean(L, impl->services->clearSettingValue(
                           QString::fromStdString(key))
                           ? 1
                           : 0);
    return 1;
}

int luaSettingIsSet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    std::string key;
    if (impl == nullptr || impl->services == nullptr
        || !luaBytes(L, 1, &key)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    lua_pushboolean(L, impl->services->settingIsSet(
                           QString::fromStdString(key))
                           ? 1
                           : 0);
    return 1;
}

int luaSettingSchema(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr
        || !lua_istable(L, 1)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const QJsonObject schema = luaSpecToJson(L, 1);
    if (schema.isEmpty()) {
        lua_pushboolean(L, 0);
        return 1;
    }
    impl->services->registerPluginSettingsSchema(impl->commands.pluginName,
                                                 schema);
    lua_pushboolean(L, 1);
    return 1;
}

// --- sandbox limits --------------------------------------------------------

int luaSandboxLimits(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const SandboxLimits limits =
        impl != nullptr && impl->sandbox != nullptr
            ? impl->sandbox->limits()
            : SandboxLimits{};
    lua_createtable(L, 0, 4);
    lua_pushnumber(L, static_cast<lua_Number>(limits.memoryCeilingBytes));
    lua_setfield(L, -2, "memoryCeilingBytes");
    lua_pushinteger(L, static_cast<lua_Integer>(limits.instructionBudget));
    lua_setfield(L, -2, "instructionBudget");
    lua_pushinteger(L, static_cast<lua_Integer>(limits.timeBudgetMs));
    lua_setfield(L, -2, "timeBudgetMs");
    lua_pushinteger(L, static_cast<lua_Integer>(limits.hookInterval));
    lua_setfield(L, -2, "hookInterval");
    return 1;
}

int luaSandboxSetLimits(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->sandbox == nullptr
        || !lua_istable(L, 1)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    SandboxLimits limits = impl->sandbox->limits();
    auto readInteger = [L](const char* key, lua_Integer* out) {
        lua_getfield(L, 1, key);
        const bool ok = lua_isnumber(L, -1);
        if (ok) {
            *out = lua_tointeger(L, -1);
        }
        lua_pop(L, 1);
        return ok;
    };
    lua_Integer value = 0;
    if (readInteger("memoryCeilingBytes", &value) && value > 0) {
        limits.memoryCeilingBytes = static_cast<qint64>(value);
    }
    if (readInteger("instructionBudget", &value) && value > 0) {
        limits.instructionBudget = static_cast<qint64>(value);
    }
    if (readInteger("timeBudgetMs", &value) && value > 0) {
        limits.timeBudgetMs = static_cast<qint64>(value);
    }
    if (readInteger("hookInterval", &value) && value > 0) {
        limits.hookInterval = static_cast<qint64>(value);
    }
    impl->sandbox->setLimits(limits);
    lua_pushboolean(L, 1);
    return 1;
}

// --- process.run with options ----------------------------------------------

int luaProcessRun(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr || !*impl->alive
        || impl->sandbox == nullptr) {
        lua_pushboolean(L, 0);
        return 1;
    }
    std::string program;
    if (!luaBytes(L, 1, &program) || program.empty()) {
        return luaL_error(
            L, "ide.process.run expects (program, argsTable, function[, "
               "options])");
    }
    ::LightCpp::Plugin::ProcessRequest request;
    request.program = QString::fromStdString(program);

    const int top = lua_gettop(L);
    if (lua_istable(L, 2)) {
        for (lua_Integer index = 1;; ++index) {
            lua_rawgeti(L, 2, index);
            if (lua_isnil(L, -1)) {
                lua_pop(L, 1);
                break;
            }
            std::string argument;
            if (!luaBytes(L, -1, &argument)) {
                lua_pop(L, 1);
                impl->services->log(QStringLiteral(
                    "[Lua %1] ide.process.run: every argument must be a "
                    "string")
                                        .arg(impl->commands.pluginName));
                lua_pushboolean(L, 0);
                return 1;
            }
            lua_pop(L, 1);
            request.arguments.append(QString::fromStdString(argument));
        }
    } else if (!lua_isnoneornil(L, 2)) {
        impl->services->log(QStringLiteral(
            "[Lua %1] ide.process.run expects (program, argsTable, "
            "function[, options])")
                                .arg(impl->commands.pluginName));
        lua_pushboolean(L, 0);
        return 1;
    }

    int callbackIndex = 0;
    int optionsIndex = 0;
    for (int index = 3; index <= top; ++index) {
        if (lua_isfunction(L, index) && callbackIndex == 0) {
            callbackIndex = index;
        } else if (lua_istable(L, index) && optionsIndex == 0) {
            optionsIndex = index;
        }
    }
    if (callbackIndex == 0) {
        return luaL_error(
            L, "ide.process.run expects (program, argsTable, function[, "
               "options])");
    }

    auto optionString = [L, optionsIndex](const char* key, QString* out) {
        if (optionsIndex == 0) {
            return false;
        }
        lua_getfield(L, optionsIndex, key);
        std::string value;
        const bool ok = luaBytes(L, -1, &value);
        lua_pop(L, 1);
        if (ok) {
            *out = QString::fromStdString(value);
        }
        return ok;
    };
    auto optionInteger = [L, optionsIndex](const char* key, qint64* out) {
        if (optionsIndex == 0) {
            return false;
        }
        lua_getfield(L, optionsIndex, key);
        const bool ok = lua_isnumber(L, -1);
        if (ok) {
            *out = static_cast<qint64>(lua_tonumber(L, -1));
        }
        lua_pop(L, 1);
        return ok;
    };

    if (optionsIndex != 0) {
        QString text;
        if (optionString("workingDirectory", &text)
            || optionString("working_dir", &text)
            || optionString("cwd", &text)) {
            if (!text.isEmpty()) {
                if (!QDir::isAbsolutePath(text) && !impl->pluginDir.empty()) {
                    text = QDir(QString::fromStdString(impl->pluginDir))
                               .filePath(text);
                }
                request.workingDirectory = text;
            }
        }
        lua_getfield(L, optionsIndex, "standardInput");
        if (!lua_isstring(L, -1)) {
            lua_pop(L, 1);
            lua_getfield(L, optionsIndex, "stdin");
        }
        if (lua_isstring(L, -1)) {
            size_t length = 0;
            const char* bytes = lua_tolstring(L, -1, &length);
            request.standardInput = QByteArray(bytes, static_cast<qsizetype>(length));
        }
        lua_pop(L, 1);
        qint64 number = 0;
        if (optionInteger("timeoutMs", &number)
            || optionInteger("timeout_ms", &number)
            || optionInteger("timeout", &number)) {
            request.timeoutMs = static_cast<int>(std::max<qint64>(1, number));
        } else if (optionInteger("timeoutSeconds", &number)
                   || optionInteger("timeout_seconds", &number)) {
            request.timeoutMs =
                static_cast<int>(std::max<qint64>(1, number) * 1000);
        }
        if (optionInteger("outputLimitBytes", &number)
            || optionInteger("output_limit_bytes", &number)
            || optionInteger("outputLimit", &number)
            || optionInteger("maxOutputBytes", &number)) {
            request.outputLimitBytes =
                static_cast<int>(std::max<qint64>(0, number));
        }
        lua_getfield(L, optionsIndex, "clearEnvironment");
        request.clearEnvironment = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        lua_getfield(L, optionsIndex, "replaceEnvironment");
        if (lua_toboolean(L, -1) != 0) {
            request.clearEnvironment = true;
        }
        lua_pop(L, 1);
        lua_getfield(L, optionsIndex, "env");
        if (lua_istable(L, -1)) {
            const int envIndex = lua_gettop(L);
            lua_pushnil(L);
            while (lua_next(L, envIndex) != 0) {
                if (lua_isstring(L, -2)) {
                    size_t keyLength = 0;
                    const char* keyText = lua_tolstring(L, -2, &keyLength);
                    const QString key =
                        QString::fromUtf8(keyText, static_cast<qsizetype>(keyLength));
                    std::string valueText;
                    if (luaBytes(L, -1, &valueText)) {
                        request.environment.append(
                            {key, QString::fromStdString(valueText)});
                    }
                }
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }

    lua_pushvalue(L, callbackIndex);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    impl->runProcessRequest(std::move(request), ref);
    lua_pushboolean(L, 1);
    return 1;
}

// --- declarative UI extension bindings -------------------------------------

struct ParsedUiCall {
    QString id;
    QString title;
    QString area;
    QString beforeMenuId;
    QJsonObject spec;
    int callbackIndex = 0;
    bool pushedCallback = false;
};

bool parseUiCall(lua_State* L, int first, bool allowArea, ParsedUiCall* out)
{
    if (out == nullptr || lua_gettop(L) < first) {
        return false;
    }
    if (lua_istable(L, first)) {
        out->spec = luaSpecToJson(L, first);
        out->id = out->spec.value(QStringLiteral("id")).toString();
        out->title = out->spec.value(QStringLiteral("title")).toString();
        out->area = out->spec.value(QStringLiteral("area")).toString();
        out->beforeMenuId =
            out->spec.value(QStringLiteral("beforeMenuId")).toString();
        if (out->beforeMenuId.isEmpty()) {
            out->beforeMenuId =
                out->spec.value(QStringLiteral("before")).toString();
        }
        lua_getfield(L, first, "onEvent");
        if (!lua_isfunction(L, -1)) {
            lua_pop(L, 1);
            lua_getfield(L, first, "onAction");
        }
        if (lua_isfunction(L, -1)) {
            out->callbackIndex = lua_gettop(L);
            out->pushedCallback = true;
        } else {
            lua_pop(L, 1);
        }
        return true;
    }
    std::string text;
    if (!luaBytes(L, first, &text)) {
        return false;
    }
    out->id = QString::fromStdString(text);
    const int top = lua_gettop(L);
    bool haveTitle = false;
    bool haveSpec = false;
    for (int index = first + 1; index <= top; ++index) {
        if (lua_istable(L, index) && !haveSpec) {
            out->spec = luaSpecToJson(L, index);
            haveSpec = true;
        } else if (lua_isfunction(L, index)
                   && out->callbackIndex == 0) {
            out->callbackIndex = index;
        } else if (luaBytes(L, index, &text)) {
            if (!haveTitle) {
                out->title = QString::fromStdString(text);
                haveTitle = true;
            } else if (allowArea && out->area.isEmpty()) {
                out->area = QString::fromStdString(text);
            } else if (out->beforeMenuId.isEmpty()) {
                out->beforeMenuId = QString::fromStdString(text);
            }
        }
    }
    if (out->title.isEmpty()) {
        out->title = out->spec.value(QStringLiteral("title")).toString();
    }
    if (out->area.isEmpty()) {
        out->area = out->spec.value(QStringLiteral("area")).toString();
    }
    return true;
}

QString uiKey(const char* kind, const QString& owner, const QString& id)
{
    return QString::fromLatin1(kind) + QLatin1Char('/') + owner
           + QLatin1Char('/') + id;
}

int luaUiShowPanel(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || !*impl->alive || impl->services == nullptr) {
        lua_pushstring(L, "");
        return 1;
    }
    std::string rawId;
    std::string rawTitle;
    if (!luaBytes(L, 1, &rawId)) {
        return luaL_error(L, "ide.ui.showPanel expects (id, title, content)");
    }
    luaBytes(L, 2, &rawTitle);
    const QString id = QString::fromStdString(rawId);
    const QString title = QString::fromStdString(rawTitle);
    const QString owner = impl->commands.pluginName;
    const QString fullId = QStringLiteral("pluginPanel.%1.%2").arg(owner, id);

    if (!lua_istable(L, 3)) {
        std::string html;
        luaBytes(L, 3, &html);
        impl->showPanel(rawId, rawTitle, html);
        lua_pushstring(L, fullId.toUtf8().constData());
        return 1;
    }

    ParsedUiCall call;
    call.id = id;
    call.title = title;
    if (!parseUiCall(L, 3, true, &call)) {
        return luaL_error(L, "ide.ui.showPanel expects a widget spec table");
    }
    if (call.id.isEmpty()) {
        call.id = id;
    }
    QString panelTitle = call.title.isEmpty() ? title : call.title;
    if (panelTitle.isEmpty()) {
        panelTitle = impl->panelTitles.value(id);
    }
    if (!panelTitle.isEmpty()) {
        impl->panelTitles.insert(id, panelTitle);
    }
    impl->panelIds.insert(id);
    const QString key = uiKey("panel", owner, id);
    int callbackIndex = call.callbackIndex;
    if (callbackIndex == 0 && lua_gettop(L) >= 4
        && lua_isfunction(L, 4)) {
        callbackIndex = 4;
    }
    const int ref = impl->setUiCallback(key, L, callbackIndex);
    if (call.pushedCallback) {
        lua_pop(L, 1);
    }
    impl->services->showPluginWidgetPanel(owner, id, panelTitle, call.spec,
                                          impl->uiEventCallback(ref));
    lua_pushstring(L, fullId.toUtf8().constData());
    return 1;
}

int luaUiSidebarPanel(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        lua_pushstring(L, "");
        return 1;
    }
    ParsedUiCall call;
    if (!parseUiCall(L, 1, true, &call) || call.id.isEmpty()) {
        return luaL_error(L,
                          "ide.ui.addSidebarPanel expects (id, title, area, "
                          "spec[, callback])");
    }
    const QString owner = impl->commands.pluginName;
    const QString key = uiKey("sidebar", owner, call.id);
    const int ref = impl->setUiCallback(key, L, call.callbackIndex);
    if (call.pushedCallback) {
        lua_pop(L, 1);
    }
    if (call.area.isEmpty()) {
        call.area = QStringLiteral("left");
    }
    QString returned = impl->services->registerPluginSidebarPanel(
        owner, call.id, call.title, call.area, call.spec,
        impl->uiEventCallback(ref));
    if (returned.isEmpty()) {
        returned = QStringLiteral("pluginSidebar.%1.%2").arg(owner, call.id);
    }
    impl->panelIds.insert(call.id);
    lua_pushstring(L, returned.toUtf8().constData());
    return 1;
}

int luaUiSettingsPage(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        lua_pushstring(L, "");
        return 1;
    }
    ParsedUiCall call;
    if (!parseUiCall(L, 1, false, &call) || call.id.isEmpty()) {
        return luaL_error(L,
                          "ide.ui.addSettingsPage expects (id, title, "
                          "spec[, callback])");
    }
    const QString owner = impl->commands.pluginName;
    const QString key = uiKey("settings", owner, call.id);
    const int ref = impl->setUiCallback(key, L, call.callbackIndex);
    if (call.pushedCallback) {
        lua_pop(L, 1);
    }
    QString returned = impl->services->registerPluginSettingsPage(
        owner, call.id, call.title, call.spec, impl->uiEventCallback(ref));
    if (returned.isEmpty()) {
        returned = QStringLiteral("pluginSettings.%1.%2").arg(owner, call.id);
    }
    lua_pushstring(L, returned.toUtf8().constData());
    return 1;
}

int luaUiStatusBarWidget(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        lua_pushstring(L, "");
        return 1;
    }
    ParsedUiCall call;
    if (!parseUiCall(L, 1, true, &call) || call.id.isEmpty()) {
        return luaL_error(L,
                          "ide.ui.addStatusBarWidget expects (id, spec[, area, "
                          "callback])");
    }
    const QString owner = impl->commands.pluginName;
    const QString key = uiKey("status", owner, call.id);
    const int ref = impl->setUiCallback(key, L, call.callbackIndex);
    if (call.pushedCallback) {
        lua_pop(L, 1);
    }
    if (call.area.isEmpty()) {
        call.area = QStringLiteral("right");
    }
    QString returned = impl->services->registerPluginStatusBarWidget(
        owner, call.id, call.area, call.spec, impl->uiEventCallback(ref));
    if (returned.isEmpty()) {
        returned = QStringLiteral("pluginStatusBar.%1.%2").arg(owner, call.id);
    }
    lua_pushstring(L, returned.toUtf8().constData());
    return 1;
}

int luaUiEditorTopBar(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        lua_pushstring(L, "");
        return 1;
    }
    ParsedUiCall call;
    if (!parseUiCall(L, 1, false, &call) || call.id.isEmpty()) {
        return luaL_error(L,
                          "ide.ui.addEditorTopBar expects (id, spec[, "
                          "callback])");
    }
    const QString owner = impl->commands.pluginName;
    const QString key = uiKey("editorTopBar", owner, call.id);
    const int ref = impl->setUiCallback(key, L, call.callbackIndex);
    if (call.pushedCallback) {
        lua_pop(L, 1);
    }
    QString returned = impl->services->registerPluginEditorTopBar(
        owner, call.id, call.spec, impl->uiEventCallback(ref));
    if (returned.isEmpty()) {
        returned = QStringLiteral("pluginEditorTopBar.%1.%2").arg(owner, call.id);
    }
    lua_pushstring(L, returned.toUtf8().constData());
    return 1;
}

int luaUiMenuBar(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        lua_pushstring(L, "");
        return 1;
    }
    ParsedUiCall call;
    if (!parseUiCall(L, 1, false, &call) || call.id.isEmpty()) {
        return luaL_error(L,
                          "ide.ui.addMenuBar expects (id, title, "
                          "spec[, callback])");
    }
    const QString owner = impl->commands.pluginName;
    const QString key = uiKey("menubar", owner, call.id);
    const int ref = impl->setUiCallback(key, L, call.callbackIndex);
    if (call.pushedCallback) {
        lua_pop(L, 1);
    }
    const auto event = impl->uiEventCallback(ref);
    std::function<void(const QString&)> onAction;
    if (event) {
        onAction = [event](const QString& action) {
            event(action, QJsonObject{{QStringLiteral("id"), action}});
        };
    }
    QString returned = impl->services->registerPluginMenuBar(
        owner, call.id, call.title, call.beforeMenuId, call.spec, onAction);
    if (returned.isEmpty()) {
        returned = QStringLiteral("pluginMenu.%1.%2").arg(owner, call.id);
    }
    lua_pushstring(L, returned.toUtf8().constData());
    return 1;
}

int luaUiSurfaceStyle(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* rawRole = luaL_optstring(L, 1, "window");
    const auto role =
        ::LightCpp::Plugin::surfaceRoleFromId(QString::fromUtf8(rawRole));
    const QJsonObject obj =
        (impl != nullptr && impl->services != nullptr)
            ? impl->services->surfaceStyle(role).toJson()
            : ::LightCpp::Plugin::SurfaceRoleStyle{}.toJson();
    pushJsonValue(L, obj);
    return 1;
}

int luaUiSetSurfaceStyle(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    if (impl == nullptr || impl->services == nullptr) {
        return 0;
    }
    const char* rawRole = luaL_checkstring(L, 1);
    if (!lua_istable(L, 2)) {
        return luaL_error(L, "ide.ui.setSurfaceStyle expects (role, table)");
    }
    QJsonValue jsonVal;
    if (!luaValueToJson(L, 2, jsonVal) || !jsonVal.isObject()) {
        return luaL_error(
            L, "ide.ui.setSurfaceStyle expects a plain table of style keys");
    }
    const auto role =
        ::LightCpp::Plugin::surfaceRoleFromId(QString::fromUtf8(rawRole));
    const auto prev = impl->services->surfaceStyle(role);
    impl->uiUndo.noteSurfaceStyle(role, prev);
    QJsonObject merged = prev.toJson();
    const QJsonObject patch = jsonVal.toObject();
    for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
        merged.insert(it.key(), it.value());
    }
    impl->services->setSurfaceStyle(
        role, ::LightCpp::Plugin::SurfaceRoleStyle::fromJson(merged));
    return 0;
}

int luaUiThemeTokens(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const QJsonObject tokens =
        (impl != nullptr && impl->services != nullptr)
            ? impl->services->themeTokens()
            : QJsonObject{};
    pushJsonValue(L, tokens);
    return 1;
}

/// Builds the whitelisted `ide` table for one state. The lambdas capture the
/// plugin's Impl: it is heap-allocated and outlives the Lua state (the state
/// is closed in releaseState(), before Impl itself goes away), so the pointer
/// stays valid for as long as any closure can be called.
void registerIdeApi(lua_State* L, LuaPlugin::Impl* impl)
{
    lua_pushlightuserdata(L, impl);
    lua_setfield(L, LUA_REGISTRYINDEX, kImplRegistryKey);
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
                .addFunction("read",
                             static_cast<lua_CFunction>(&luaFsRead))
                .addFunction("readBytes",
                             static_cast<lua_CFunction>(&luaFsRead))
                .addFunction("write",
                             static_cast<lua_CFunction>(&luaFsWrite))
                .addFunction("writeBytes",
                             static_cast<lua_CFunction>(&luaFsWrite))
                .addFunction("lastError",
                             static_cast<lua_CFunction>(&luaFsLastError))
                .addFunction("exists", [impl](const std::string& path) {
                    return impl->fs.exists(path);
                })
                .addFunction("list", [impl](const std::string& path) {
                    return impl->fs.list(path);
                })
                .addFunction("delete",
                             static_cast<lua_CFunction>(&luaFsDelete))
                .addFunction("remove",
                             static_cast<lua_CFunction>(&luaFsDelete))
                .addFunction("rename",
                             static_cast<lua_CFunction>(&luaFsRename))
                .addFunction("move",
                             static_cast<lua_CFunction>(&luaFsRename))
                .addFunction("mkdir",
                             static_cast<lua_CFunction>(&luaFsMkdir))
                .addFunction("makeDirectory",
                             static_cast<lua_CFunction>(&luaFsMkdir))
                .addFunction("copy",
                             static_cast<lua_CFunction>(&luaFsCopy))
                .addFunction("stat",
                             static_cast<lua_CFunction>(&luaFsStat))
                .addFunction("info",
                             static_cast<lua_CFunction>(&luaFsStat))
                .addFunction("metadata",
                             static_cast<lua_CFunction>(&luaFsStat))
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
                             static_cast<lua_CFunction>(&luaUiShowPanel))
                .addFunction("updatePanel",
                             static_cast<lua_CFunction>(&luaUiShowPanel))
                .addFunction("setPanel",
                             static_cast<lua_CFunction>(&luaUiShowPanel))
                .addFunction("addSidebarPanel",
                             static_cast<lua_CFunction>(&luaUiSidebarPanel))
                .addFunction("registerSidebarPanel",
                             static_cast<lua_CFunction>(&luaUiSidebarPanel))
                .addFunction("addSidebar",
                             static_cast<lua_CFunction>(&luaUiSidebarPanel))
                .addFunction("addSettingsPage",
                             static_cast<lua_CFunction>(&luaUiSettingsPage))
                .addFunction("registerSettingsPage",
                             static_cast<lua_CFunction>(&luaUiSettingsPage))
                .addFunction("addStatusBarWidget",
                             static_cast<lua_CFunction>(&luaUiStatusBarWidget))
                .addFunction("registerStatusBarWidget",
                             static_cast<lua_CFunction>(&luaUiStatusBarWidget))
                .addFunction("addStatusBar",
                             static_cast<lua_CFunction>(&luaUiStatusBarWidget))
                .addFunction("addEditorTopBar",
                             static_cast<lua_CFunction>(&luaUiEditorTopBar))
                .addFunction("registerEditorTopBar",
                             static_cast<lua_CFunction>(&luaUiEditorTopBar))
                .addFunction("addMenuBar",
                             static_cast<lua_CFunction>(&luaUiMenuBar))
                .addFunction("registerMenuBar",
                             static_cast<lua_CFunction>(&luaUiMenuBar))
                .addFunction("closePanel", [impl](const std::string& id) {
                    const QString key = QString::fromStdString(id);
                    if (impl->services != nullptr && *impl->alive) {
                        if (const int ref =
                                impl->uiCallbackRefs.value(
                                    uiKey("panel",
                                          impl->commands.pluginName, key),
                                    LUA_NOREF);
                            ref != LUA_NOREF) {
                            // The ref stays valid until sandbox teardown;
                            // dropping the callback entry is enough to stop
                            // future events.
                            impl->uiCallbackRefs.remove(
                                uiKey("panel",
                                      impl->commands.pluginName, key));
                        }
                    }
                    impl->closePanel(id);
                })
                .addFunction("windowOpacity", [impl] {
                    return impl->services != nullptr
                               ? impl->services->windowOpacity()
                               : 1.0;
                })
                .addFunction("setWindowOpacity", [impl](double opacity) {
                    if (impl->services == nullptr) {
                        return;
                    }
                    impl->uiUndo.noteWindowOpacity(
                        impl->services->windowOpacity());
                    impl->services->setWindowOpacity(opacity);
                })
                .addFunction("surfaceStyle",
                             static_cast<lua_CFunction>(&luaUiSurfaceStyle))
                .addFunction("setSurfaceStyle",
                             static_cast<lua_CFunction>(&luaUiSetSurfaceStyle))
                .addFunction("themeToken",
                             [impl](const std::string& key) -> std::string {
                                 if (impl->services == nullptr) {
                                     return {};
                                 }
                                 return impl->services
                                     ->themeToken(QString::fromStdString(key))
                                     .toStdString();
                             })
                .addFunction("themeTokens",
                             static_cast<lua_CFunction>(&luaUiThemeTokens))
                .addFunction("repaintSurface",
                             [impl](const std::string& roleName) {
                                 if (impl->services == nullptr) {
                                     return;
                                 }
                                 const auto role =
                                     ::LightCpp::Plugin::surfaceRoleFromId(
                                         QString::fromStdString(roleName));
                                 impl->services->repaintSurface(role);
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
                             static_cast<lua_CFunction>(&luaProcessRun))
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
            .beginNamespace("settings")
                .addFunction("keys",
                             static_cast<lua_CFunction>(&luaSettingKeys))
                .addFunction("get",
                             static_cast<lua_CFunction>(&luaSettingGet))
                .addFunction("set",
                             static_cast<lua_CFunction>(&luaSettingSet))
                .addFunction("clear",
                             static_cast<lua_CFunction>(&luaSettingClear))
                .addFunction("isSet",
                             static_cast<lua_CFunction>(&luaSettingIsSet))
                .addFunction("schema",
                             static_cast<lua_CFunction>(&luaSettingSchema))
                .addFunction("defineSchema",
                             static_cast<lua_CFunction>(&luaSettingSchema))
                .addFunction("setSchema",
                             static_cast<lua_CFunction>(&luaSettingSchema))
                .addFunction("registerSchema",
                             static_cast<lua_CFunction>(&luaSettingSchema))
            .endNamespace()
            .beginNamespace("storage")
                .addFunction("root",
                             static_cast<lua_CFunction>(&luaStorageRoot))
                .addFunction("path",
                             static_cast<lua_CFunction>(&luaStoragePath))
                .addFunction("read",
                             static_cast<lua_CFunction>(&luaStorageRead))
                .addFunction("write",
                             static_cast<lua_CFunction>(&luaStorageWrite))
                .addFunction("exists",
                             static_cast<lua_CFunction>(&luaStorageExists))
                .addFunction("delete",
                             static_cast<lua_CFunction>(&luaStorageDelete))
                .addFunction("remove",
                             static_cast<lua_CFunction>(&luaStorageDelete))
                .addFunction("list",
                             static_cast<lua_CFunction>(&luaStorageList))
                .addFunction("mkdir",
                             static_cast<lua_CFunction>(&luaStorageMkdir))
                .addFunction("readJson",
                             static_cast<lua_CFunction>(&luaStorageReadJson))
                .addFunction("writeJson",
                             static_cast<lua_CFunction>(&luaStorageWriteJson))
            .endNamespace()
            .beginNamespace("sandbox")
                .addFunction("limits",
                             static_cast<lua_CFunction>(&luaSandboxLimits))
                .addFunction("setLimits",
                             static_cast<lua_CFunction>(&luaSandboxSetLimits))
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

bool FsApi::readBytes(const std::string& path, std::string* data,
                      std::string* error) const
{
    lastError.clear();
    if (data != nullptr) {
        data->clear();
    }
    if (services == nullptr) {
        lastError = "filesystem service is not available";
        if (error != nullptr) {
            *error = lastError;
        }
        return false;
    }
    if (!allowRead) {
        lastError = "read refused: the plugin did not declare "
                    "filesystem.read";
        services->log(QStringLiteral("[Lua] %1")
                          .arg(QString::fromStdString(lastError)));
        if (error != nullptr) {
            *error = lastError;
        }
        return false;
    }
    QByteArray bytes;
    QString message;
    if (!services->readFile(QString::fromStdString(path), &bytes, &message)) {
        lastError = message.toStdString();
        services->log(QStringLiteral("[Lua] read failed: %1").arg(message));
        if (error != nullptr) {
            *error = lastError;
        }
        return false;
    }
    // Binary-safe: keep the raw bytes, do not round-trip through UTF-8.
    if (data != nullptr) {
        data->assign(bytes.constData(), static_cast<size_t>(bytes.size()));
    }
    return true;
}

std::string FsApi::read(const std::string& path) const
{
    std::string data;
    readBytes(path, &data, nullptr);
    return data;
}

bool FsApi::writeBytes(const std::string& path, const std::string& data,
                       std::string* error)
{
    lastError.clear();
    if (services == nullptr) {
        lastError = "filesystem service is not available";
        if (error != nullptr) {
            *error = lastError;
        }
        return false;
    }
    if (!allowWrite) {
        lastError = "write refused: the plugin did not declare "
                    "filesystem.write";
        services->log(QStringLiteral("[Lua] %1")
                          .arg(QString::fromStdString(lastError)));
        if (error != nullptr) {
            *error = lastError;
        }
        return false;
    }
    QString message;
    const QString target = QString::fromStdString(path);
    const QByteArray bytes(data.data(), static_cast<qsizetype>(data.size()));
    if (!services->writeFile(target, bytes, &message)) {
        lastError = message.toStdString();
        services->log(QStringLiteral("[Lua] write failed: %1").arg(message));
        if (error != nullptr) {
            *error = lastError;
        }
        return false;
    }
    return true;
}

bool FsApi::write(const std::string& path, const std::string& text)
{
    return writeBytes(path, text, nullptr);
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
    impl->pluginDir = info.absolutePath().toStdString();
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
    // Keep the IDE painting and responsive while a long script call runs.
    impl->sandbox->setEventPump([] {
        if (QCoreApplication* app = QCoreApplication::instance()) {
            app->processEvents(QEventLoop::ExcludeUserInputEvents, 5);
        }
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
