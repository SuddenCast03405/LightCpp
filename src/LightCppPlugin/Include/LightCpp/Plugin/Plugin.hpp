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
#include <QList>
#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QPair>
#include <QString>
#include <QStringList>
#include <functional>

#include "LightCpp/Plugin/Notification.hpp"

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
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")
