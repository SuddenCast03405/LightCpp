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
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QList>
#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QPair>
#include <QString>
#include <QStringList>
#include <functional>

#include "LightCpp/Plugin/Notification.hpp"
#include "LightCpp/Plugin/SurfaceRole.hpp"

class QAction;

namespace LightCpp::Plugin {

class IdeServices;

/// One external process a plugin asks the host to run.
///
/// The host owns the process: it applies the timeout, captures both streams
/// and reports the result on the UI thread. `outputLimitBytes` truncates the
/// captured streams, so a chatty program cannot make the result grow without
/// bound.
struct ProcessRequest {
    QString program;
    QStringList arguments;
    QString workingDirectory;
    QByteArray standardInput;
    int timeoutMs = 10'000;
    int outputLimitBytes = 4 * 1024 * 1024;
    /// Extra environment variables merged over the inherited environment.
    QList<QPair<QString, QString>> environment;
    /// When true the inherited environment is dropped before `environment`
    /// is applied. Off by default so tools that need PATH keep working.
    bool clearEnvironment = false;
};

/// What a ProcessRequest produced. `started == false` means the program could
/// not be launched at all and `error` explains why.
struct ProcessResult {
    bool started = false;
    bool timedOut = false;
    bool crashed = false;
    int exitCode = -1;
    QByteArray standardOutput;
    QByteArray standardError;
    qint64 durationMs = 0;
    QString error;
};

/// One HTTP request a plugin asks the host to perform.
///
/// The host owns the QNetworkAccessManager, applies the timeout/redirect
/// policy and truncates the response body. Only http/https is accepted.
struct HttpRequest {
    QString method = QStringLiteral("GET");
    QString url;
    QList<QPair<QString, QString>> headers;
    QByteArray body;
    int timeoutMs = 10'000;
    int maxResponseBytes = 8 * 1024 * 1024;
};

/// What an HttpRequest produced. `status == 0` means no HTTP response was
/// received at all; `error` then says why. A 4xx/5xx answer still comes back
/// with its status/body so a judge can read the server's error payload.
struct HttpResponse {
    int status = 0;
    QByteArray body;
    QList<QPair<QString, QString>> headers;
    QString error;
    qint64 durationMs = 0;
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

namespace detail {

inline QStringList splitSettingPath(const QString& key)
{
    if (key.isEmpty() || key.startsWith(QLatin1Char('.'))
        || key.endsWith(QLatin1Char('.'))) {
        return {};
    }
    const QStringList parts = key.split(QLatin1Char('.'));
    for (const QString& part : parts) {
        if (part.isEmpty()) {
            return {};
        }
    }
    return parts;
}

inline QString compactPluginJson(const QJsonValue& value)
{
    if (value.isUndefined()) {
        return {};
    }
    const QByteArray array = QJsonDocument(QJsonArray{value})
                                 .toJson(QJsonDocument::Compact);
    // Drop the wrapping '[' and ']'.
    if (array.size() < 2) {
        return {};
    }
    return QString::fromUtf8(array.mid(1, array.size() - 2));
}

inline bool parsePluginJsonValue(const QString& text, QJsonValue* out)
{
    if (out == nullptr) {
        return false;
    }
    const QByteArray wrapped = "[" + text.toUtf8() + "]";
    QJsonParseError error{};
    const QJsonDocument document =
        QJsonDocument::fromJson(wrapped, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray()) {
        return false;
    }
    const QJsonArray array = document.array();
    if (array.size() != 1) {
        return false;
    }
    *out = array.at(0);
    return true;
}

inline QJsonValue valueAtSettingPath(const QJsonObject& root,
                                     const QString& key)
{
    const QStringList path = splitSettingPath(key);
    if (path.isEmpty()) {
        return QJsonValue(QJsonValue::Undefined);
    }
    QJsonValue current = root;
    for (const QString& part : path) {
        if (!current.isObject()) {
            return QJsonValue(QJsonValue::Undefined);
        }
        const QJsonObject object = current.toObject();
        if (!object.contains(part)) {
            return QJsonValue(QJsonValue::Undefined);
        }
        current = object.value(part);
    }
    return current;
}

inline bool setAtSettingPath(QJsonObject& root, const QString& key,
                             const QJsonValue& value)
{
    const QStringList path = splitSettingPath(key);
    if (path.isEmpty()) {
        return false;
    }
    // Rebuild from the leaf upwards: QJsonObject's non-const operator[]
    // returns a proxy, so a pointer cannot be carried down the path.
    std::function<QJsonValue(const QJsonValue&, int)> rewrite =
        [&](const QJsonValue& current, int index) -> QJsonValue {
        if (index == path.size()) {
            return value;
        }
        QJsonObject object = current.isObject() ? current.toObject()
                                                : QJsonObject();
        object.insert(path.at(index), rewrite(object.value(path.at(index)),
                                             index + 1));
        return object;
    };
    const QJsonValue rewritten = rewrite(root, 0);
    root = rewritten.toObject();
    return true;
}

inline void removeAtSettingPath(QJsonObject& root, const QString& key)
{
    const QStringList path = splitSettingPath(key);
    if (path.isEmpty()) {
        return;
    }
    std::function<void(QJsonObject&, int)> remove =
        [&](QJsonObject& object, int index) {
        if (index >= path.size()) {
            return;
        }
        if (index == path.size() - 1) {
            object.remove(path.at(index));
            return;
        }
        const QString part = path.at(index);
        if (!object.value(part).isObject()) {
            return;
        }
        QJsonObject child = object.value(part).toObject();
        remove(child, index + 1);
        object.insert(part, child);
    };
    remove(root, 0);
}

inline bool isWritableSettingPath(const QString& key)
{
    const QStringList path = splitSettingPath(key);
    if (path.isEmpty()) {
        return false;
    }
    if (path.first() == QLatin1String("type")
        || path.first() == QLatin1String("id")) {
        return false;
    }
    return path.first() != QLatin1String("plugins");
}

inline void collectSettingKeys(const QJsonObject& object, const QString& prefix,
                               QStringList& out)
{
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (prefix.isEmpty()
            && (it.key() == QLatin1String("type")
                || it.key() == QLatin1String("id"))) {
            continue;
        }
        const QString key = prefix.isEmpty()
                                ? it.key()
                                : prefix + QLatin1Char('.') + it.key();
        // Arrays and objects are leaves: merging replaces them whole, so
        // there is nothing addressable below them.
        if (it.value().isObject() || it.value().isArray()) {
            out.append(key);
        } else {
            out.append(key);
        }
    }
}

}  // namespace detail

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

    // --- opening things ------------------------------------------------------
    /// Open `path` in an editor tab (creating a new tab when needed).
    virtual void openFile(const QString& path) { (void)path; }
    /// Point the Explorer at `path`; opens a project when the folder holds
    /// one. This is the same entry point the File menu uses.
    virtual void openFolder(const QString& path) { (void)path; }
    /// Open a project descriptor (CMakeLists.txt, Cargo.toml, …).
    virtual void openProject(const QString& descriptorPath)
    {
        (void)descriptorPath;
    }

    // --- files ---------------------------------------------------------------
    /// Write `data` to `path`, creating parent directories. Atomic where the
    /// platform allows it. Returns false and fills `error` on failure.
    virtual bool writeFile(const QString& path, const QByteArray& data,
                           QString* error)
    {
        (void)path;
        (void)data;
        if (error != nullptr) {
            *error = QStringLiteral("file writes are not supported by this host");
        }
        return false;
    }
    /// Convenience for writeFile() with UTF-8 text.
    virtual bool createFile(const QString& path, const QString& text,
                            QString* error)
    {
        return writeFile(path, text.toUtf8(), error);
    }
    /// Download `url` to `targetPath` without blocking the UI thread.
    /// `done` is called on the UI thread with (success, error/status text).
    /// The default reports failure, so a host without networking stays safe.
    virtual void downloadFile(const QString& url, const QString& targetPath,
                              std::function<void(bool, const QString&)> done)
    {
        (void)url;
        (void)targetPath;
        if (done) {
            done(false, QStringLiteral("downloads are not supported by this host"));
        }
    }

    // --- settings by dot path (preferences) ---------------------------------
    //
    // The preference document addressed by dot path ("files.longLineMode").
    // Values cross this boundary as compact JSON text so one mechanism covers
    // strings, numbers, booleans, null, arrays and objects.
    [[nodiscard]] virtual QStringList settingKeys() const
    {
        QStringList keys;
        const QJsonObject document = settingsDocument(QStringLiteral("preferences"));
        detail::collectSettingKeys(document, QString(), keys);
        keys.removeDuplicates();
        keys.sort();
        return keys;
    }
    [[nodiscard]] virtual QString settingValue(const QString& key) const
    {
        const QJsonValue value = detail::valueAtSettingPath(
            settingsDocument(QStringLiteral("preferences")), key);
        return value.isUndefined() ? QString() : detail::compactPluginJson(value);
    }
    [[nodiscard]] virtual bool settingIsSet(const QString& key) const
    {
        return !detail::valueAtSettingPath(
                    settingsDocument(QStringLiteral("preferences")), key)
                    .isUndefined();
    }
    virtual bool setSettingValue(const QString& key, const QString& jsonValue)
    {
        QJsonValue value;
        if (!detail::parsePluginJsonValue(jsonValue, &value)
            || !detail::isWritableSettingPath(key)) {
            return false;
        }
        QJsonObject document = settingsDocument(QStringLiteral("preferences"));
        if (!detail::setAtSettingPath(document, key, value)) {
            return false;
        }
        QString error;
        return updateSettingsDocument(QStringLiteral("preferences"),
                                      QString(), document, &error);
    }
    virtual bool clearSettingValue(const QString& key)
    {
        if (!detail::isWritableSettingPath(key)) {
            return false;
        }
        QJsonObject document = settingsDocument(QStringLiteral("preferences"));
        detail::removeAtSettingPath(document, key);
        QString error;
        return updateSettingsDocument(QStringLiteral("preferences"),
                                      QString(), document, &error);
    }

    // --- declarative plugin UI extension points -----------------------------
    //
    // A Lua script cannot build QWidget objects itself, so the host renders a
    // small declarative widget tree (see LuaPluginHost.hpp) and calls back
    // with (event, payload). The defaults are no-ops so test stubs stay
    // unaffected.
    using PluginUiEventCallback =
        std::function<void(const QString&, const QJsonObject&)>;
    virtual QString showPluginWidgetPanel(const QString& pluginName,
                                          const QString& panelId,
                                          const QString& title,
                                          const QJsonObject& spec,
                                          PluginUiEventCallback onEvent)
    {
        (void)pluginName;
        (void)panelId;
        (void)title;
        (void)spec;
        (void)onEvent;
        return {};
    }
    virtual QString registerPluginSidebarPanel(
        const QString& pluginName, const QString& id, const QString& title,
        const QString& area, const QJsonObject& spec,
        PluginUiEventCallback onEvent)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        (void)area;
        (void)spec;
        (void)onEvent;
        return {};
    }
    virtual QString registerPluginSettingsPage(
        const QString& pluginName, const QString& id, const QString& title,
        const QJsonObject& spec, PluginUiEventCallback onEvent)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        (void)spec;
        (void)onEvent;
        return {};
    }
    virtual QString registerPluginStatusBarWidget(
        const QString& pluginName, const QString& id, const QString& area,
        const QJsonObject& spec, PluginUiEventCallback onEvent)
    {
        (void)pluginName;
        (void)id;
        (void)area;
        (void)spec;
        (void)onEvent;
        return {};
    }
    virtual QString registerPluginEditorTopBar(
        const QString& pluginName, const QString& id, const QJsonObject& spec,
        PluginUiEventCallback onEvent)
    {
        (void)pluginName;
        (void)id;
        (void)spec;
        (void)onEvent;
        return {};
    }
    virtual QString registerPluginMenuBar(
        const QString& pluginName, const QString& id, const QString& title,
        const QString& beforeMenuId, const QJsonObject& spec,
        std::function<void(const QString&)> onAction)
    {
        (void)pluginName;
        (void)id;
        (void)title;
        (void)beforeMenuId;
        (void)spec;
        (void)onAction;
        return {};
    }
    virtual void registerPluginSettingsSchema(const QString& pluginName,
                                              const QJsonObject& schema)
    {
        (void)pluginName;
        (void)schema;
    }
    /// Remove every menu, panel, tab, widget and settings page the plugin
    /// contributed through the extension points above (hot reload support).
    virtual void removePluginUi(const QString& pluginName)
    {
        (void)pluginName;
    }

    // --- settings ------------------------------------------------------------
    /// The merged settings document of `type` ("preferences", "defaults",
    /// "kits", "toolchains") as the IDE currently sees it. Empty when the
    /// host exposes no settings.
    [[nodiscard]] virtual QJsonObject settingsDocument(const QString& type) const
    {
        (void)type;
        return {};
    }
    /// Merge `patch` into the base layer's `type` document, write it, and
    /// have the IDE re-read its settings. `id` selects one document of a
    /// multi-document type (kits); empty means the singleton document.
    /// Returns false and fills `error` when the write fails.
    virtual bool updateSettingsDocument(const QString& type, const QString& id,
                                        const QJsonObject& patch, QString* error)
    {
        (void)type;
        (void)id;
        (void)patch;
        if (error != nullptr) {
            *error = QStringLiteral("settings are not writable in this host");
        }
        return false;
    }

    // --- window chrome -------------------------------------------------------
    /// Append `suffix` to the window title (separated by " — "). An empty
    /// string removes a previously set suffix. Multiple plugins are joined
    /// in registration order.
    virtual void setWindowTitleSuffix(const QString& suffix) { (void)suffix; }
    /// Show or hide an existing menu by its objectName.
    virtual void setMenuVisible(const QString& id, bool visible)
    {
        (void)id;
        (void)visible;
    }

    // --- tool prompts (bottom-right notifications) --------------------------
    /// Show `notification` in the IDE's bottom-right corner. Actions are
    /// rendered as buttons; the host asks the user for confirmation before
    /// opening a link, starting a program or downloading anything. The
    /// default is a no-op so headless hosts and test stubs stay unaffected.
    virtual void showNotification(const QString& pluginName,
                                  const Notification& notification)
    {
        (void)pluginName;
        (void)notification;
    }
    /// The directory portable tools should be downloaded to by default
    /// (<exe dir>/tools). Empty when the host has no writable location.
    [[nodiscard]] virtual QString toolsDirectory() const { return {}; }
    /// Open the settings dialog on the page whose title is `pageTitle`
    /// (empty = the first page). Used by a notification's Settings action.
    virtual void openSettingsPage(const QString& pageTitle)
    {
        (void)pageTitle;
    }
    /// Show a plugin-authored HTML page in a dialog. Never confirmed: it is
    /// the plugin's own content, not an external resource.
    virtual void openPluginPage(const QString& pluginName, const QString& title,
                                const QString& html)
    {
        (void)pluginName;
        (void)title;
        (void)html;
    }
    /// Open `url` in the user's browser. The host always asks for
    /// confirmation first, so a plugin cannot navigate anywhere silently.
    virtual void openExternalUrl(const QString& url) { (void)url; }
    /// Download `url` to the user-confirmed location (default: a file named
    /// `suggestedFileName` inside toolsDirectory()). The user is always
    /// asked first. `done` runs on the UI thread with (success, error/status).
    virtual void downloadTool(
        const QString& url, const QString& suggestedFileName,
        std::function<void(bool, const QString&)> done)
    {
        (void)url;
        (void)suggestedFileName;
        if (done) {
            done(false, QStringLiteral("downloads are not supported by this host"));
        }
    }

    // --- capabilities added in 0.3 ------------------------------------------
    //
    // Appended, never inserted: a plugin built against an older SDK keeps its
    // vtable offsets, so an in-tree rebuild is the only thing these methods
    // require. The host is the implementer, and it overrides all of them.
    /// True when the active buffer has edits that are not on disk yet. A
    /// plugin that submits or builds the active file must check this before
    /// it reads the path: the buffer and the file disagree until it is saved.
    [[nodiscard]] virtual bool isActiveEditorModified() const { return false; }
    /// Save the active buffer to its existing path. Returns false and fills
    /// `error` when there is no path (an Untitled buffer) or the write fails.
    /// A host that cannot save reports "not supported".
    virtual bool saveActiveEditor(QString* error)
    {
        if (error != nullptr) {
            *error = QStringLiteral("saving the active editor is not supported "
                                    "by this host");
        }
        return false;
    }
    /// Read `path` into `data`. Fills `error` and returns false on failure.
    /// This is the read half the write API used to lack: a plugin that judges
    /// a submission reads its test data through here instead of opening the
    /// file behind the host's back.
    virtual bool readFile(const QString& path, QByteArray* data, QString* error)
    {
        (void)path;
        if (data != nullptr) {
            data->clear();
        }
        if (error != nullptr) {
            *error = QStringLiteral("file reads are not supported by this host");
        }
        return false;
    }
    /// Run `request.program` for the plugin named `pluginName`. The host
    /// checks that the plugin's manifest declares `process.execute`, applies
    /// the timeout and output limit, and calls `done` on the UI thread.
    ///
    /// The default reports "not supported" and never blocks, so a headless
    /// host stays safe and a plugin sees an honest failure instead of a hang.
    virtual void runProcess(const QString& pluginName,
                            const ProcessRequest& request,
                            std::function<void(const ProcessResult&)> done)
    {
        (void)pluginName;
        (void)request;
        if (done) {
            ProcessResult result;
            result.error = QStringLiteral(
                "external programs are not supported by this host");
            done(result);
        }
    }

    // --- project context and HTTP (added in 0.4) ----------------------------
    /// Absolute path of the open project's root, or empty when no project is
    /// open. A plugin that judges a file must resolve relative includes and
    /// test data against this, not against the editor file's directory.
    [[nodiscard]] virtual QString activeProjectPath() const { return {}; }
    /// Every folder the IDE currently considers part of the workspace. This
    /// host opens at most one, but a plugin must iterate instead of assuming
    /// a single path.
    [[nodiscard]] virtual QStringList workspaceFolders() const { return {}; }
    /// Per-user root for plugin data (the same root PluginStorage expects).
    /// Plugins create their own subdirectory under it.
    [[nodiscard]] virtual QString pluginConfigRoot() const { return {}; }
    /// Entry names directly inside `path`, sorted, without "." / "..".
    /// Empty when the directory cannot be read.
    [[nodiscard]] virtual QStringList listDirectory(const QString& path) const
    {
        (void)path;
        return {};
    }
    /// Perform `request` for the plugin named `pluginName`. The host checks
    /// that the plugin declared the `network` permission, applies the timeout
    /// and response limit, and calls `done` on the UI thread.
    ///
    /// The default reports "not supported", so a headless host stays safe.
    virtual void httpRequest(const QString& pluginName,
                             const HttpRequest& request,
                             std::function<void(const HttpResponse&)> done)
    {
        (void)pluginName;
        (void)request;
        if (done) {
            HttpResponse response;
            response.error = QStringLiteral(
                "HTTP requests are not supported by this host");
            done(response);
        }
    }

    // --- output channels, tasks, events and panels (added in 0.5) ----------
    //
    // Appended like everything above: a plugin built against 0.4 keeps its
    // vtable offsets and simply never calls these.
    /// Append `text` to the output channel titled `channel`, creating the
    /// channel at the end of the drop-down on first use. A plugin that judges
    /// submissions writes the judge's log here instead of drowning the shared
    /// Plugins channel.
    virtual void appendOutput(const QString& channel, const QString& text)
    {
        (void)channel;
        (void)text;
    }
    /// Clear the named output channel (no-op when it does not exist).
    virtual void clearOutput(const QString& channel) { (void)channel; }
    /// Start a task shown in the status bar with a progress bar and a Cancel
    /// button. Returns an id (> 0) for reportTaskProgress/finishTask/
    /// isTaskCancelled, or 0 when the host has no task UI. `onCancel` runs on
    /// the UI thread when the user presses Cancel; the plugin then decides how
    /// to stop (a synchronous loop instead polls isTaskCancelled).
    virtual int beginTask(const QString& pluginName, const QString& title,
                          std::function<void()> onCancel = {})
    {
        (void)pluginName;
        (void)title;
        (void)onCancel;
        return 0;
    }
    /// Set a task's progress (clamped to 0–100; negative shows a busy bar) and
    /// optional one-line message.
    virtual void reportTaskProgress(int taskId, int percent,
                                    const QString& message = {})
    {
        (void)taskId;
        (void)percent;
        (void)message;
    }
    /// Finish a task: removes its status-bar entry. `success` colours the
    /// final message, which stays visible briefly.
    virtual void finishTask(int taskId, bool success = true,
                            const QString& message = {})
    {
        (void)taskId;
        (void)success;
        (void)message;
    }
    /// True once the user pressed Cancel on this task.
    [[nodiscard]] virtual bool isTaskCancelled(int taskId) const
    {
        (void)taskId;
        return false;
    }
    /// Subscribe to a host event. Returns an id for unsubscribe(), or 0 when
    /// the host knows no such event. Events currently emitted:
    ///   "file.saved"           { path }
    ///   "file.opened"          { path }
    ///   "file.closed"          { path }
    ///   "project.opened"       { path, descriptor }
    ///   "build.finished"       { success, exitCode, executable }
    ///   "run.finished"         { exitCode, crashed }
    ///   "editor.activeChanged" { path }
    ///   "theme.changed"        { themeId, isDark, renderMode, windowOpacity }
    ///   "surface.backgroundChanged" { role, hasCustomBackground }
    /// The callback runs on the UI thread; it must not block.
    virtual int subscribe(const QString& pluginName, const QString& event,
                          std::function<void(const QJsonObject&)> callback)
    {
        (void)pluginName;
        (void)event;
        (void)callback;
        return 0;
    }
    /// Drop one subscription. Safe to call with 0 or an already-removed id.
    virtual void unsubscribe(int subscriptionId) { (void)subscriptionId; }
    /// Show (or raise) a host-owned side panel titled `title` showing `html`.
    /// Calling it again with the same `panelId` replaces the content; `html`
    /// empty leaves the current content alone.
    virtual void showPluginPanel(const QString& pluginName,
                                 const QString& panelId, const QString& title,
                                 const QString& html)
    {
        (void)pluginName;
        (void)panelId;
        (void)title;
        (void)html;
    }
    /// Close a panel previously created by showPluginPanel().
    virtual void closePluginPanel(const QString& pluginName,
                                  const QString& panelId)
    {
        (void)pluginName;
        (void)panelId;
    }

    // ---- Visual / surface theming hooks (UI-02 / UI-04 / API-01..04) ----

    /// Current host window opacity in [0.1, 1.0].
    [[nodiscard]] virtual double windowOpacity() const { return 1.0; }
    /// Set host window opacity (clamped by host policy).
    virtual void setWindowOpacity(double opacity) { (void)opacity; }

    /// Query the effective style configured for a surface role.
    [[nodiscard]] virtual SurfaceRoleStyle surfaceStyle(SurfaceRole role) const
    {
        (void)role;
        return {};
    }
    /// Update the surface style override for a role and repaint affected surfaces.
    virtual void setSurfaceStyle(SurfaceRole role, const SurfaceRoleStyle& style)
    {
        (void)role;
        (void)style;
    }

    /// Resolve a semantic theme color/font token by key (empty if unknown).
    [[nodiscard]] virtual QString themeToken(const QString& key) const
    {
        (void)key;
        return {};
    }
    /// Return all active semantic theme tokens.
    [[nodiscard]] virtual QJsonObject themeTokens() const { return {}; }
    /// Request repaint of a specific surface role (or all surfaces for Window).
    virtual void repaintSurface(SurfaceRole role) { (void)role; }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")
