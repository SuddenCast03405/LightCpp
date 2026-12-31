#pragma once

#include <QMainWindow>

class QPaintEvent;
#include <QFont>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPair>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QByteArray>

#include "LightCpp/App/CompileDatabaseWatch.hpp"
#include "LightCpp/App/DebugInspector.hpp"
#include "LightCpp/App/DebugLogWindow.hpp"
#include "LightCpp/App/CustomTitleBar.hpp"
#include "LightCpp/App/IconRail.hpp"
#include "LightCpp/App/SurfaceCompositor.hpp"
#include "LightCpp/App/DebugView.hpp"
#include "LightCpp/App/DebuggerController.hpp"
#include "LightCpp/App/ConsoleDecoder.hpp"
#include "LightCpp/App/LanguageServerClient.hpp"
#include "LightCpp/App/MsvcToolchain.hpp"
#include "LightCpp/App/OutputPanel.hpp"
#include "LightCpp/App/ProcessShutdown.hpp"
#include "LightCpp/App/ProcessTree.hpp"
#include "LightCpp/App/RunConfiguration.hpp"
#include "LightCpp/App/StartupPage.hpp"
#include "LightCpp/App/TestController.hpp"
#include "LightCpp/App/TestExplorer.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginTypes.hpp"
#include "LightCpp/Project/BuildConfiguration.hpp"
#include "LightCpp/Project/GitStatus.hpp"
#include "LightCpp/Settings/SettingsStore.hpp"
#include "LightCpp/Text/Encoding.hpp"
#include "LightCpp/Testing/TestPresets.hpp"
#include "LightCpp/Text/TextFile.hpp"
#include "LightCpp/Workbench/PtyProcess.hpp"

#include <memory>
#include <optional>
#include <vector>

class CodeEditor;
class FileExplorer;
class GitBranchDialog;
class GitHistoryDialog;
class ProjectManager;
class FindBar;
class AnalysisPanel;
class DebugViewsPanel;
class MarkdownPreviewDialog;
class QDialog;
class TerminalWidget;
class TestExplorerPanel;
class QFileSystemWatcher;
class QHBoxLayout;
class OutputPanel;
class QLabel;
class QListWidget;
class QTabWidget;
class QComboBox;
class QMenuBar;
class QAction;
class QActionGroup;
class QProcess;
class QProgressBar;
class QPushButton;
class QPlainTextEdit;
class QStackedWidget;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QNetworkAccessManager;
class QSplitter;
namespace LightCpp::App {

class NotificationCenter;
class BatchFormatter;
namespace Debug {
class BreakpointModel;
class DebugViewsModel;
}
class CodeFormatter;
class GitClient;
class LanguageServerClient;
class LibClangCompleter;
}

/// Main IDE window — menu bar, toolbar, tabbed editors and a status bar
/// showing encoding / cursor / language.
///
/// The explorer and output panels are plain widgets embedded in nested
/// QSplitters, so the whole shell behaves as one layout: no panel can be
/// torn off into a floating window.
///
/// The window also implements LightCpp::Plugin::IdeServices: it is the
/// object handed to every plugin at initialize time, so the plugin-visible
/// IDE surface is exactly what that interface declares.
class MainWindow : public QMainWindow, public LightCpp::Plugin::IdeServices {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    // --- LightCpp::Plugin::IdeServices (the plugin-facing IDE surface) -----
    void log(const QString& message) override;
    [[nodiscard]] QString activeEditorPath() const override;
    [[nodiscard]] QString editorText() const override;
    void setEditorText(const QString& text) override;
    void insertAtCursor(const QString& text) override;
    void gotoLine(int line) override;
    [[nodiscard]] bool isActiveEditorModified() const override;
    bool saveActiveEditor(QString* error) override;
    [[nodiscard]] QStringList actionIds() const override;
    [[nodiscard]] QString actionText(const QString& id) const override;
    void setActionText(const QString& id, const QString& text) override;
    [[nodiscard]] QStringList menuIds() const override;
    [[nodiscard]] QString menuTitle(const QString& id) const override;
    void setMenuTitle(const QString& id, const QString& title) override;
    void registerCommand(const QString& pluginName, const QString& id,
                         const QString& label, const QString& shortcut,
                         std::function<void()> callback) override;
    void openFile(const QString& path) override;
    void openProject(const QString& descriptorPath) override;
    bool readFile(const QString& path, QByteArray* contents,
                  QString* error) override;
    bool writeFile(const QString& path, const QByteArray& contents,
                   QString* error) override;
    bool createFile(const QString& path, const QString& text,
                    QString* error) override;
    void downloadFile(const QString& url, const QString& targetPath,
                      std::function<void(bool, const QString&)> done) override;
    void runProcess(const QString& pluginName,
                    const LightCpp::Plugin::ProcessRequest& request,
                    std::function<void(const LightCpp::Plugin::ProcessResult&)>
                        done) override;
    [[nodiscard]] QString activeProjectPath() const override;
    [[nodiscard]] QStringList workspaceFolders() const override;
    [[nodiscard]] QString pluginConfigRoot() const override;
    [[nodiscard]] QStringList listDirectory(const QString& path) const override;
    void httpRequest(const QString& pluginName,
                     const LightCpp::Plugin::HttpRequest& request,
                     std::function<void(const LightCpp::Plugin::HttpResponse&)>
                         done) override;
    void appendOutput(const QString& channel, const QString& text) override;
    void clearOutput(const QString& channel) override;
    int beginTask(const QString& pluginName, const QString& title,
                  std::function<void()> onCancel = {}) override;
    void reportTaskProgress(int taskId, int percent,
                            const QString& message = {}) override;
    void finishTask(int taskId, bool success = true,
                    const QString& message = {}) override;
    [[nodiscard]] bool isTaskCancelled(int taskId) const override;
    int subscribe(const QString& pluginName, const QString& event,
                  std::function<void(const QJsonObject&)> callback) override;
    void unsubscribe(int subscriptionId) override;
    void showPluginPanel(const QString& pluginName, const QString& panelId,
                         const QString& title, const QString& html) override;
    void closePluginPanel(const QString& pluginName,
                          const QString& panelId) override;
    [[nodiscard]] double windowOpacity() const override;
    void setWindowOpacity(double opacity) override;
    [[nodiscard]] LightCpp::Plugin::SurfaceRoleStyle
    surfaceStyle(LightCpp::Plugin::SurfaceRole role) const override;
    void setSurfaceStyle(
        LightCpp::Plugin::SurfaceRole role,
        const LightCpp::Plugin::SurfaceRoleStyle& style) override;
    [[nodiscard]] QString themeToken(const QString& key) const override;
    [[nodiscard]] QJsonObject themeTokens() const override;
    void repaintSurface(LightCpp::Plugin::SurfaceRole role) override;
    [[nodiscard]] QJsonObject
    settingsDocument(const QString& type) const override;
    bool updateSettingsDocument(const QString& type, const QString& id,
                                const QJsonObject& patch,
                                QString* error) override;
    [[nodiscard]] QStringList settingKeys() const override;
    [[nodiscard]] QString settingValue(const QString& key) const override;
    [[nodiscard]] bool settingIsSet(const QString& key) const override;
    bool setSettingValue(const QString& key, const QString& jsonValue) override;
    bool clearSettingValue(const QString& key) override;
    QString showPluginWidgetPanel(const QString& pluginName,
                                  const QString& panelId,
                                  const QString& title,
                                  const QJsonObject& spec,
                                  PluginUiEventCallback onEvent) override;
    QString registerPluginSidebarPanel(
        const QString& pluginName, const QString& id, const QString& title,
        const QString& area, const QJsonObject& spec,
        PluginUiEventCallback onEvent) override;
    QString registerPluginSettingsPage(const QString& pluginName,
                                       const QString& id,
                                       const QString& title,
                                       const QJsonObject& spec,
                                       PluginUiEventCallback onEvent) override;
    QString registerPluginStatusBarWidget(
        const QString& pluginName, const QString& id, const QString& area,
        const QJsonObject& spec, PluginUiEventCallback onEvent) override;
    QString registerPluginEditorTopBar(const QString& pluginName,
                                       const QString& id,
                                       const QJsonObject& spec,
                                       PluginUiEventCallback onEvent) override;
    QString registerPluginMenuBar(
        const QString& pluginName, const QString& id, const QString& title,
        const QString& beforeMenuId, const QJsonObject& spec,
        std::function<void(const QString&)> onAction) override;
    void registerPluginSettingsSchema(const QString& pluginName,
                                      const QJsonObject& schema) override;
    void removePluginUi(const QString& pluginName) override;
    void setWindowTitleSuffix(const QString& suffix) override;
    void setMenuVisible(const QString& id, bool visible) override;
    void showNotification(const QString& pluginName,
                          const LightCpp::Plugin::Notification& notification) override;
    [[nodiscard]] QString toolsDirectory() const override;
    void openSettingsPage(const QString& pageTitle) override;
    void openPluginPage(const QString& pluginName, const QString& title,
                        const QString& html) override;
    void openExternalUrl(const QString& url) override;
    void downloadTool(const QString& url, const QString& suggestedFileName,
                      std::function<void(bool, const QString&)> done) override;

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    /// Dropping files onto the window (or the Explorer) opens them in editor
    /// tabs. Folders are ignored — use File > Open Folder for those.
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private slots:
    void onNewFile();
    void onOpenFile();
    void onSaveFile();
    void onSaveAs();
    void onSaveAll();
    /// Auto-save tick: every modified, already-named buffer goes back to
    /// disk without any prompting.
    void onAutoSaveTimeout();
    /// A watched file changed (or vanished) on disk. Unmodified buffers
    /// reload silently; buffers with unsaved changes only get a note.
    void onWatchedFileChanged(const QString& path);
    void onCloseTab(int index);
    void onFileActivated(const QString& path);
    /// The Explorer created or deleted an entry: the project file list is
    /// refreshed, and a deleted file's open tab keeps its buffer but notes
    /// the file is gone.
    void onExplorerFilesystemChanged(const QString& path);
    /// The Explorer renamed an entry: any tab showing the old path is
    /// re-pointed to the new one (and the project file list refreshed).
    void onExplorerEntryRenamed(const QString& oldPath,
                                const QString& newPath);
    /// Rebuild the Project page's file list from disk (no-op without a
    /// project).
    void refreshProjectManager();
    void openProjectEntryFile();
    void onCursorPositionChanged();
    void onEncodingChanged(int index);
    void onAbout();
    void onSyntaxCheckToggled(bool enabled);
    void onLintTimerTimeout();
    /// Re-read the configuration files from disk and re-apply everything
    /// that derives from them (Tools > Reload Settings).
    void onReloadSettings();
    /// Open the settings dialog (Edit > Settings...). Accepted changes
    /// trigger a full reload + re-apply, exactly like Reload Settings.
    void onSettings();
    /// Start-up check gated by preferences.general.checkCompilersAtStartup:
    /// when the default kit's compilers cannot be found on disk, offer to
    /// open the settings. Runs once, from the event loop after show().
    void checkStartupCompilers();
    /// A recent entry activated on the start page: project descriptors
    /// (CMakeLists.txt, or anything a loaded backend claims) go to
    /// openProjectFile(), everything else to onFileActivated().
    void openFromRecent(const QString& path);
    void onCompileCurrentFile();
    /// Compile the active file and, if the build succeeds, run the result.
    void onCompileAndRun();
    /// Run the binary produced by an earlier build. Prompts to build first
    /// when nothing has been compiled yet, or when the binary is older than
    /// its source.
    void onRunCurrentFile();
    /// Kill a program started by onRunCurrentFile() / onCompileAndRun().
    void onStopProgram();
    // --- debugging ---------------------------------------------------------
    /// F9 on the current editor line: plant or remove a breakpoint.
    void onToggleBreakpoint();
    /// Launch the configured debugger on the last built binary.
    void onStartDebugging();
    /// Kill the debug session.
    void onStopDebugging();
    /// Attach instead of running: ask what to attach to, get the command
    /// spelling from the plugin, start that session.
    void onAttachDebugging();
    /// Show (or raise) the debug console window, creating it on first use.
    void showDebugLogWindow();
    void showCommandPalette();
    void showMarkdownPreview();
    void showAnalysisPanel();
    void showTerminalPanel();
    void startEmbeddedTerminal();
    void showTestRunnerPanel();
    void showDebugViewsPanel();
    /// The target hit a breakpoint or signal: jump to the reported position.
    void onDebugPaused(const QString& file, int line);
    /// Ask the debugger plugin's dialect for the state of the paused target
    /// and print what comes back into the Debug channel.
    void refreshDebugInspection();
    /// The debugger process ended: restore the action states.
    void onDebuggerStopped();
    /// Repaint every open editor's gutter from breakpointKeys_.
    void syncBreakpointMarkers();
    /// Debugger for the active kit (kit.debugger / the toolchain directory /
    /// the Windows SDK cdb for MSVC kits), or empty when none is found.
    [[nodiscard]] QString resolveDebuggerPath() const;
    /// The prefix arguments the debugger plugin named for `program`, empty
    /// when no plugin recognises it (the controller then uses its defaults).
    [[nodiscard]] QStringList
    debuggerLaunchArguments(const QString& program) const;
    /// Push the settings a session starts with into the controller: the
    /// Debugger page's block for the current backend (arguments, environment,
    /// pretty-printing, symbol search paths) plus the global `debug.symbols`
    /// document (source mappings, natvis, extra symbol files, display
    /// switches).
    void applyDebuggerUserSettings();
    /// Write the symbol batch the next session will start with to the debug
    /// output, so a setting that did nothing is visible before the run.
    void reportSymbolLayer();
    /// Tell the controller which wire protocol the profile speaks and hand it
    /// the plugin's framing adapter (nullptr keeps the built-in DAP framing).
    void applyDebuggerProtocol(const QString& profileId);
    /// Jump to the source position of a Problems-list entry.
    /// `line` / `column` are 0-based.
    void onProblemActivated(const QString& filePath, int line, int column,
                            bool compilerColumn);
    /// Reindent the active file with the tool that formats its language. The
    /// answer is async, so the request id is remembered and a late reply for a
    /// superseded buffer is dropped.
    void onFormatDocument();
    /// Single-file formatting policy: the language server formats first (its
    /// formatter sees the same parse the server does), the standalone tool
    /// runs when the server is not running or declines. Returns true when a
    /// server request was sent, in which case onFormatDocument() stops there.
    bool tryFormatWithLanguageServer(CodeEditor* editor);
    void onLspFormattingReady(int requestId, const QString& filePath,
                              const QList<LightCpp::App::LspTextEdit>& edits);
    /// The tool half of the policy: run whichever plugin formatter claims the
    /// buffer (clang-format for C/C++, gofmt for Go, prettier for JSON, ...).
    /// Also the fallback when the server declines.
    void formatWithTool(CodeEditor* editor);
    void onFormatted(int requestId, const QString& text);
    void onFormatFailed(int requestId, const QString& message);
    /// Ask for a folder and clang-format every C/C++ file under it. Above
    /// BatchFormatter::kWarnThreshold files a confirmation is asked first.
    void onFormatFolder();
    /// clang-format every C/C++ file under the open project's root.
    void onFormatProject();
    /// Shared body: collect files, apply the threshold, run the batch.
    /// Connected to the Explorer's context-menu request too, so the right-
    /// click path and the menu path land in the same place.
    void formatFolder(const QString& dir);
    void onBatchProgress(int done, int total, const QString& file,
                         bool success);
    void onBatchFinished(int requestId, int formatted, int failed,
                         const QStringList& failures);
    /// Ask for a project file (CMakeLists.txt or anything the installed
    /// project plugins claim) and open it.
    void onOpenProject();
    /// Ask for a folder. What happens next depends on what is in it: a folder
    /// holding a project descriptor is opened as that project, and anything
    /// else simply fills the Explorer. See openFolder().
    void onOpenFolder();
    /// Prepare the build tree. CMake needs this once per configuration;
    /// plugin-backed formats are configured by their descriptor, so this only
    /// reports for them.
    void onConfigureProject();
    void onBuildProject();
    /// Build the project and start it as soon as the build succeeds.
    void onBuildAndRunProject();
    void onRunProject();
    void onCloseProject();
    /// Project: remove build products of the selected configuration.
    void onCleanProject();
    /// Project: clean, then build.
    void onRebuildProject();
    /// Project: install the build output (backend capability).
    void onInstallProject();
    /// Project: package/deploy the build output (backend capability).
    void onDeployProject();
    /// Edit the project's run arguments, working directory and environment.
    void onRunConfiguration();
    /// Project > Show Compile Command: what compile_commands.json says the
    /// active file is compiled with.
    void onShowCompileCommand();
    /// Load a project from an explicit path — the body of
    /// File > Open Project..., separated out so it takes a path rather than
    /// going through a dialog every time.
    ///
    /// `showInExplorer` points the Explorer at the project's own root
    /// directory. Opening a *file* leaves the user's chosen folder on screen
    /// (there is no folder to replace it with), but opening a *folder* that
    /// turns out to hold a project deeper down should show that project's
    /// root, which is what the user was really looking for.
    void openProjectFile(const QString& path, bool showInExplorer = false);
    /// Open a folder: show it in the Explorer, and if a project descriptor
    /// sits directly inside it, open that project too. Also the IdeServices
    /// implementation plugins call.
    void openFolder(const QString& dir) override;
    /// Edit > Search in Project: scan the Explorer root (or the active
    /// file's folder, or a folder the user picks) in a background thread
    /// and show the hits in a modeless dialog; activating a hit opens the
    /// file at that line.
    void onSearchInProject();
    /// Edit > Switch Header/Source: open the header (or source) that pairs
    /// with the active file — same basename, the matching extension family,
    /// looked up next to the file first.
    void onSwitchHeaderSource();
    /// Shared request builder for the three navigation menu actions:
    /// 0 = go to declaration, 1 = go to implementation, 2 = find references.
    void requestNavigation(int kind);
    // --- git ---------------------------------------------------------------
    void onGitRefresh();
    void onGitStageAll();
    void onGitUnstageAll();
    void onGitCommit();
    void onGitLog();
    void onGitBranches();
    void onGitClone();
    void onGitInit();
    /// Shared body of Initialise (clonePreselected=false) and Clone (true).
    void startGitWizard(bool clonePreselected);
    /// A status refresh answered: update the status bar and the Git pane.
    void onGitStatusReady(const LightCpp::Project::GitStatusSummary& summary);
    /// A git command answered: print its transcript.
    void onGitCommandFinished(const QString& title, const QString& text, int exitCode);

private:
    /// Bottom-right notification surface (a separate top-level card window
    /// with a history dialog): created lazily, one card per plugin-owned
    /// prompt. Actions are executed here so a plugin can never open a link or
    /// run a program without the user's confirmation.
    void ensureNotificationCenter();
    void runNotificationAction(const QString& pluginName,
                               const LightCpp::Plugin::NotificationAction& action);
    void createActions();
    /// Sync the View menu's activity-bar page ticks with the rail's current
    /// page and visibility (F4). Runs on rail page changes/collapses and
    /// after the menu itself switches a page.
    void syncSidePanelToggles();
    /// Push the formatter plugins and their options into the per-window
    /// formatter objects: the buffer formatter follows `filePath`, the batch
    /// formatter stays on the C/C++ provider because Format Folder/Project run
    /// one tool over a whole tree. Called whenever the formatting settings
    /// change and before every format request, so both stay in step with the
    /// registry and with the active file instead of caching a provider that a
    /// later reload or tab switch replaced.
    void applyFormatterProviders(const QString& filePath);
    /// The options one provider is called with. Only the C/C++ provider takes
    /// its executable and style from the IDE's clang-format settings; every
    /// other language plugin reads its own settings page.
    [[nodiscard]] LightCpp::Plugin::FormatOptions
    formatterOptionsFor(const LightCpp::Plugin::DocumentFormatter* provider) const;
    /// True when a formatter plugin claims `filePath` AND its tool exists for
    /// the current settings. The IDE no longer has a built-in fallback.
    [[nodiscard]] bool formattingAvailable(const QString& filePath) const;
    /// Whether Format Document applies to `filePath`: a plugin claims it and
    /// the user has not switched the C/C++ formatter off. Separate from
    /// formattingAvailable() because a missing tool is reported when the
    /// action runs, not by greying the menu out.
    [[nodiscard]] bool formattingEnabledFor(const QString& filePath) const;
    /// Whether saving `filePath` may format it: the global switch is on, the
    /// file's provider supports format-on-save, and formatting is enabled.
    [[nodiscard]] bool formatOnSaveAppliesTo(const QString& filePath) const;
    /// Enable Format Document only for a buffer whose language has a
    /// formatter. Runs on tab switches, like updateEditActions().
    void updateFormatActions();
    /// Grey the clipboard actions out when no editor tab is current.
    void updateEditActions();
    /// Enable the language-server navigation actions only while there is an
    /// active buffer the running server actually serves.
    void updateNavigationActions();
    /// Enable the Git diff actions only when the active file belongs to the
    /// open repository (and, for the staged diff, when something is staged).
    void updateGitDiffActionsState();
    /// Forward an edit action (undo/redo/cut/copy/paste) to the focused widget
    /// of a plugin-provided editor, which has no CodeEditor behind it.
    bool dispatchPluginEdit(const char* method);
    /// One entry in the status-bar file-type picker. `extension` is the
    /// canonical extension (leading dot included, e.g. ".cpp"); `aliases`
    /// holds every extension that belongs to the same language variant,
    /// canonical first. The built-in plain-text entry has none.
    struct FileTypeInfo {
        QString id;
        QString displayName;
        QString extension;
        QStringList aliases;
        QString languageId;
        bool plainText = false;
    };

    /// Rebuild the picker from the loaded language plugins. The IDE itself
    /// contributes only plain text; every other entry is a plugin's
    /// SyntaxHighlighterProvider (or a server-only provider).
    void rebuildFileTypeCatalog();
    [[nodiscard]] QList<QPair<QString, QString>> fileTypeChoices() const;
    [[nodiscard]] const FileTypeInfo* fileTypeForId(const QString& id) const;
    /// Accept both the picker id ("rs") and the plugin's language id
    /// ("rust") so hand-written config files keep working.
    [[nodiscard]] const FileTypeInfo*
    fileTypeForIdOrLanguage(const QString& value) const;
    [[nodiscard]] const FileTypeInfo* fileTypeForPath(const QString& path) const;
    [[nodiscard]] const FileTypeInfo* fileTypeForEditor(CodeEditor* editor) const;
    [[nodiscard]] QString defaultFileTypeId() const;
    /// Unified open/save dialog filters built from the language catalog.
    /// A non-empty current type is placed first (the default selection) and
    /// the plain-text entry maps to the Text filter. Empty keeps All Files
    /// first, which is the open dialog's historical default.
    [[nodiscard]] QStringList fileDialogFilters(
        const QString& currentTypeId = QString()) const;
    /// Ensure a save path has an extension: an extensionless name gets the
    /// current type's canonical extension ("main" -> "main.cpp").
    [[nodiscard]] QString ensureFileExtension(const QString& path,
                                              const QString& typeId) const;
    /// Point `editor` at `id`: rebuild its highlighter, retarget its virtual
    /// path, and move the language server to the plugin that claims it.
    void applyFileType(CodeEditor* editor, const QString& id);
    /// Show `editor`'s type in the status-bar picker (nullptr disables it).
    void updateFileTypeCombo(CodeEditor* editor);
    void onFileTypeChanged(int index);
    /// Reconfigure/restart the server for the active editor's language, or
    /// stop it when nothing claims the file.
    void refreshLanguageServerForActiveEditor();

    /// Sync the line-ending combo with `editor`: the per-tab override when
    /// one is set, else what the buffer actually contains (LF vs CRLF), else
    /// the global save default for an empty buffer.
    void updateEolCombo(CodeEditor* editor);
    /// The line-ending combo changed: record the override on the active tab.
    void onEolChanged(int index);
    void createMenuBar();
    void createToolBar();
    void createStatusBar();
    /// The Kit drop-down at the right of the toolbar. Kits are the settings'
    /// build environments; the selected one decides the compiler, the flags
    /// and which headers clangd resolves against.
    QWidget* createKitWidget();
    /// The Debug/Release picker that sits at the far right of the toolbar.
    /// Owns configCombo_, so it has to be built before buildConfiguration()
    /// returns anything but the default.
    QWidget* createBuildConfigurationWidget();
    /// Rebuild the Kit combo from the loaded kits, keeping the selection
    /// when it still exists (default: the settings' defaultKitId).
    void syncKitUi();
    /// Rebuild the configuration combo from the active kit's
    /// buildConfigurations (Debug/Release when the kit defines none).
    void syncConfigCombo();
    /// The configuration currently selected in the toolbar, as the name the
    /// kit's buildConfigurations are keyed by. Also decides the flags of a
    /// single-file compile, so "Debug" means the same thing whether the file
    /// is built on its own or as part of a project.
    [[nodiscard]] QString currentBuildConfigurationName() const;
    /// The configuration currently selected, parsed back into the enum the
    /// project models (CMake/Dev-C++) understand.
    [[nodiscard]] LightCpp::Project::BuildConfiguration buildConfiguration() const;
    /// The kit currently selected in the toolbar, or nullopt when none is.
    [[nodiscard]] std::optional<LightCpp::Settings::Kit> activeKit() const;
    /// true when the active kit's C++ compiler is cl.exe (or the combo has
    /// no selection and the legacy default applies — it does not).
    [[nodiscard]] bool isMsvcKit(const LightCpp::Settings::Kit& kit) const;
    [[nodiscard]] bool activeKitIsMsvc() const;
    /// The directory holding the active kit's compiler (`cCompiler`, or
    /// `cppCompiler` when only a C++ compiler is configured), empty when no
    /// kit is selected or neither is set. Put first on the build steps' PATH
    /// so CMake's compiler detection finds the kit's compiler instead of
    /// whichever one the IDE's own tool directory happens to hold.
    [[nodiscard]] QString kitToolchainDirectory() const;

    /// Resolve a build tool from the active kit, the bundled tool directory,
    /// PATH, or the Visual Studio installation (for MSVC kits).
    [[nodiscard]] QString resolveBuildTool(const QString& role,
                                           const QString& executable) const;
    /// Wait for the background MSVC detection when it is still running and
    /// apply its result. Every path that needs msvcToolchain_ calls this
    /// first, so F7 and Build Project cannot disagree about the toolset.
    void ensureMsvcToolchainDetected();
    /// Drop the remembered project/single-file binaries. The files on disk
    /// were produced for the previous configuration (or kit), so running them
    /// would silently start the wrong build.
    void invalidateBuiltExecutables();

    /// Load the configuration: write the starter files on first run, then
    /// read base + overlays. Runs before anything else reads the store.
    void loadSettings();
    /// Push the loaded preferences into the UI: fonts, encoding/line-ending
    /// defaults, large-file limits, language-service gates, tool paths,
    /// shortcuts. Safe to call again whenever the settings change.
    void applyPreferences();
    /// Tell the user that a changed language waits for the next start: Qt
    /// cannot retranslate the widgets already built, and removing the current
    /// translator would leave the open window half-translated.
    void reportPendingLanguageChange();
    /// Every `Semantics::` slot a loaded plugin declares, resolved from that
    /// plugin's own settings file. The core reads these by meaning, so a
    /// plugin can rename its keys without the host knowing the names.
    [[nodiscard]] QHash<QString, QString> pluginSemanticValues() const;
    /// The clang-format fallback style implied by the settings and the
    /// active kit ("file" keeps the built-in default).
    [[nodiscard]] QString resolvedClangFormatFallbackStyle() const;
    /// git: defaults.gitPath, else the active kit's git.path, else the
    /// compiled-in location — and PATH when none of those exist.
    [[nodiscard]] QString resolvedGitPath() const;
    /// Point the settings at the current workspace's config overlay
    /// (project root /config) and re-read + re-apply. Called when a folder
    /// or project is opened or closed.
    void syncSettingsOverlays();
    /// The workspace's own config overlay directory — the open project's
    /// root /config — or empty when there is nowhere to overlay. Shared by
    /// syncSettingsOverlays() and the settings dialog.
    [[nodiscard]] QString overlayConfigDirectory() const;
    /// true when `path` is above `limitMB` (0 = no limit).
    [[nodiscard]] bool fileExceeds(const QString& path, int limitMB) const;
    /// Log a disabled feature for an oversized file, once per file+feature.
    void noteLargeFile(const QString& path, const QString& feature);

    // --- start page / recent files ------------------------------------------
    /// How many entries the recent list keeps. Older ones fall off.
    static constexpr int kMaxRecentFiles = 10;
    /// Open the start page as the first tab — it replaces the auto-opened
    /// "Untitled" editor when preferences.general.showStartupPage is on.
    void openStartupTab();
    /// Remove the start page tab (if it is still up) and delete it. Called
    /// once the user picked something to do from it.
    void closeStartupTab();
    // --- session restore ----------------------------------------------------
    /// Record the open file tabs (untitled buffers excepted) plus the active
    /// one into config/session.json. Called from closeEvent; restore happens
    /// in the constructor when preferences.general.restoreSession is on.
    void saveSessionState() const;
    /// Read back what saveSessionState() wrote: the file paths in tab order
    /// and the index of the tab that was active (-1 when none). Empty list
    /// when there is nothing usable (first run, preference off, unreadable).
    [[nodiscard]] QPair<QStringList, int> loadSessionState() const;
    /// Pane sizes remembered in session.json ("mainSplitter"/"outerSplitter").
    [[nodiscard]] QList<int> storedSplitterSizes(const char* key) const;
    /// The Watch list survives restarts: it is the user's question about the
    /// program, not part of any one session.
    void saveWatchExpressions() const;
    void loadWatchExpressions();
    /// The environment check plan for the start page: one row per toolchain
    /// (its compiler exists) and one per enabled kit (its toolchain
    /// reference resolves and its compiler exists).
    [[nodiscard]] QList<StartupPage::StartupCheckItem>
    buildStartupChecks() const;
    /// The start page tab while it is up; auto-nulls when the user closes
    /// the tab by hand.
    /// The open start page — the built-in StartupPage or a plugin-supplied
    /// page. QWidget so a plugin page needs no special type.
    QPointer<QWidget> startupTab_;
    /// Record a successfully opened file/project at the front of the recent
    /// list (deduplicated, capped) and persist it into preferences.json.
    void noteRecentFile(const QString& path);
    /// Write recentFiles / showStartupPage into the base layer's
    /// preferences.json ("general" key), leaving every other field
    /// untouched, then reload the store so the in-memory snapshot matches.
    bool persistGeneralPrefs(const QStringList& recentFiles,
                             bool showStartupPage);
    /// true when `path` names something the IDE opens as a project:
    /// CMakeLists.txt, or any format a loaded project backend claims. Not
    /// static: "can anything open this?" is a question only the loaded
    /// plugins can answer.
    [[nodiscard]] bool isProjectDescriptorPath(const QString& path) const;

    CodeEditor* currentEditor() const;
    /// The tab title as shown, without the modification dot — for messages
    /// that name the file the user is looking at.
    [[nodiscard]] QString tabTitleFor(const CodeEditor* editor) const;
    /// Re-derive every tab label from its file path. Two files called
    /// main.cpp get their parent directories prepended; the unsaved dot and
    /// the "(deleted)" marker are kept.
    void refreshTabLabels();
    CodeEditor* openFileInTab(const QString& path);
    CodeEditor* createEditorTab(const QString& title);
    void updateEncodingCombo(CodeEditor* editor);
    void setEncodingInfo(CodeEditor* editor, const QString& encodingName);
    /// Record whether this tab's encoding was detected or guessed, and say so
    /// in the output channel (R2-37).
    ///
    /// A guessed read and a verified one look identical on screen, yet only
    /// the guess is written back over the original bytes on the next save: a
    /// legacy code page re-encodes the whole file, and U+FFFD in place of the
    /// bytes that did not decode. The flag lives on the tab, the tooltip and
    /// the log carry it, and saveEditorToDisk() asks once before persisting it.
    void noteEncodingGuess(
        CodeEditor* editor,
        const LightCpp::Text::TextFileContent& content);
    /// Re-open the current editor's file with a forced encoding.
    void reloadWithEncoding(LightCpp::Text::TextEncoding encoding);
    /// Encode the editor's buffer for saving in the tab's own encoding
    /// (the encoding drop-down selection), including the CRLF translation
    /// and the UTF-16/32 byte-order mark. nullopt (after showing an error
    /// message) when the encoding cannot represent the text — the caller
    /// must not write a half-converted file in that case.
    [[nodiscard]] std::optional<QByteArray> encodedSavePayload(CodeEditor* editor);
    /// The line-ending style a save of this editor writes with: the
    /// per-tab status-bar override, else the style the file was loaded
    /// with, else the global files.lineEnding default. Both
    /// encodedSavePayload() and the post-save bookkeeping use it so the
    /// priority cannot drift apart.
    [[nodiscard]] QString effectiveLineEnding(CodeEditor* editor) const;
    /// Disk-write half of saving, shared by Ctrl+S and the auto-save timer.
    [[nodiscard]] bool saveEditorToDisk(CodeEditor* editor);
    /// Start/stop watching `ed`'s file for external changes.
    void watchEditorFile(CodeEditor* ed, bool watch);
    /// Re-read `ed`'s file from disk (detected encoding), keeping folds.
    void reloadEditorFromDisk(CodeEditor* ed);
    /// Push the editor's current text to the language server (debounced).
    void scheduleLint(CodeEditor* editor);
    /// Show `filePath` at (line, column): focus the tab that already holds it
    /// (possibly an unsaved buffer under its virtual lint path) and only load
    /// from disk when no tab matches. Shared by the Problems list and by
    /// go-to-definition, so both land the caret identically.
    void jumpToLocation(const QString& filePath, int line, int column,
                        bool compilerColumn = false);
    /// Rebuild the Output panel's Problems list from diagnosticsByFile_.
    void rebuildProblems();
    // --- compiler problems (parsed from the compiler / build log) ---------
    /// Drop every compiler diagnostic and strip its editor markers
    /// (LSP squiggles are restored from diagnosticsByFile_). Called when a
    /// new build starts.
    void clearCompilerProblems();
    /// Split decoded compiler output into whole log lines and parse each;
    /// `tail` holds the unfinished last line between chunks. Shared by the
    /// single-file compiler and the project-build process.
    void consumeCompilerLines(const QString& text, QString& tail);
    /// Parse one compiler log line into the Problems (Compiler) list and
    /// refresh the editors' merged markers. Non-diagnostic lines are ignored.
    /// The grammar itself comes from the C/C++ plugin (DiagnosticsParser);
    /// with no such plugin loaded every line stays plain output.
    void processCompilerLogLine(const QString& line);
    /// Push LSP+compiler diagnostics into every open editor: the LSP list is
    /// the base layer, compiler entries are added only on lines the LSP does
    /// not already cover. Runs under applyingCompilerDiagnostics_ so the
    /// editors' diagnosticsChanged echo does not write back into the
    /// LSP-only store.
    void applyCompilerDiagnosticsToEditors();
    /// True when a loaded language-server plugin claims this file. The host
    /// asks the plugins rather than keeping a C/C++ extension table, so a
    /// Rust or Go file gets the same LSP treatment as C++.
    [[nodiscard]] bool usesLanguageServer(const QString& path) const;
    /// LSP languageId for a path, as the claiming plugin spells it ("cpp",
    /// "rust", "go", …). Empty when no server claims the file.
    [[nodiscard]] QString languageIdForFile(const QString& path) const;
    /// C/C++ source files under `dir`, excluding build trees and vendored
    /// dependencies. Sorted for stable log output.
    [[nodiscard]] QStringList collectFormatFiles(const QString& dir) const;
    /// Re-read open, unmodified tabs whose files were just rewritten on
    /// disk, so the editor stays in step with the formatting that happened
    /// behind it. Modified buffers are left alone — the user's edits win.
    void reloadFormattedOpenTabs(const QStringList& paths);
    /// Paths of files open in a tab with unsaved changes — skipped on a
    /// disk-format batch so a later save does not throw the formatting away.
    [[nodiscard]] QSet<QString> openModifiedFilePaths() const;

    // --- open project -----------------------------------------------------
    /// One external command in a project build. A build is a short queue of
    /// these (configure, then build) run one after another, because an early
    /// step failing makes the later ones meaningless.
    struct ProjectStep {
        QString program;
        QStringList arguments;
        QString workingDirectory;
        QString label;  // echoed into the Build Log before the step runs
        QStringList environment;  // "NAME=value" entries from the backend
    };

    /// What is open. `Plugin` covers every format, CMake included: the IDE
    /// no longer distinguishes one project format from another — the backend
    /// that opened the descriptor answers for it.
    enum class ProjectKind { None, Plugin };

    /// Convert plugin build steps into the internal queue's step type.
    [[nodiscard]] QList<ProjectStep>
    toProjectSteps(const QList<LightCpp::Plugin::BuildStep>& steps) const;
    /// Which project operation the build queue is running (clean, rebuild,
    /// install, deploy, or the default empty = build).
    enum class ProjectOperation { Build, Clean, Rebuild, Install, Deploy };
    ProjectOperation currentProjectOperation_ = ProjectOperation::Build;
    /// Fill the backend's steps for `operation` into the queue and start it.
    void runProjectOperation(ProjectOperation operation);
    /// Refresh the toolbar target selector from the open backend.
    void refreshProjectTargets();
    /// True when the open project is a C/C++ project (what clang-format's
    /// project-wide formatting applies to).
    [[nodiscard]] bool projectSupportsCppFormatting() const;
    /// Close unmodified tabs whose files live under `root` (old project's
    /// files when switching or closing a project).
    void closeTabsUnderDirectory(const QString& root,
                                 const QString& keepRoot = QString());
    /// Resolve the tool paths and configuration a project backend needs.
    [[nodiscard]] LightCpp::Plugin::BuildRequest makeBuildRequest() const;
    /// Add what the Build page's settings contribute to `request`: the
    /// compiler options and the cross toolchain file as extra configure
    /// arguments, and the job count. Silent — it runs on every capability
    /// check, so it must not log.
    void applyBuildServiceSettings(LightCpp::Plugin::BuildRequest* request) const;
    /// Say once, at the start of a build, what those settings will do (or why
    /// a cross build will not happen). The flags never appear in the tool's
    /// own output, so this is the only place they are visible.
    void reportBuildServiceSetup();
    /// Write the Build Log channel to `<folder>/build-<timestamp>.log` when
    /// the Build page asks for it.
    void saveProjectBuildLog(const QString& operation);

    /// The steps that make up "build the open project" for the selected
    /// configuration, or an empty list with a reason in the Build Log.
    [[nodiscard]] QList<ProjectStep> projectBuildSteps();
    /// Start the queue produced by projectBuildSteps().
    void startProjectBuildSteps();
    /// Run the next queued step, or finish when the queue is empty.
    void runNextProjectStep();
    /// Tell the user the build ended and refresh what can be run.
    void finishProjectBuild(bool succeeded, int exitCode);
    /// Enable/disable the project actions for the current state.
    void updateProjectActions();
    /// Name for the window title and log lines.
    [[nodiscard]] QString projectDisplayName() const;
    /// What Run Project starts for the open project: a backend's runProgram
    /// when it names one (an interpreter), else the built output. Empty when
    /// no project is open or the backend produced nothing runnable yet.
    [[nodiscard]] QString projectRunTarget() const;
    /// The directory the project lives in — what the Explorer shows while a
    /// project is open. Falls back to the descriptor's own directory.
    [[nodiscard]] QString projectRootDirectory() const;
    /// Forget the open project and put the window back to having none. The
    /// Explorer is deliberately left alone: it is showing a directory the user
    /// chose, which outlives whichever project happened to be inside it.
    void clearProjectState();
    /// After a successful build, check whether the compilation database the
    /// running language server was launched against changed (G10). If it did,
    /// restart the server so clangd reloads it instead of keeping the
    /// pre-build answers.
    void reloadLanguageServerForCompileDatabase();
    /// When the open project changes (open/switch/close), close the documents
    /// the language server still holds from outside the new project and
    /// restart it against the new root, so the old project's files stop
    /// receiving diagnostics under the new one's flags (G11).
    void syncLanguageServerForProjectChange(const QString& previousRoot);

    // --- git ---------------------------------------------------------------
    /// Directory git should run in: the open project, else the active file's
    /// directory, else the process's own. Git finds the repository itself.
    [[nodiscard]] QString gitWorkingDirectory() const;
    /// Point the git client at wherever the user is working now, and refresh
    /// the status if that is somewhere new.
    void syncGitWorkingDirectory();
    /// Print a status into the Git pane: one line by default, or the whole
    /// file list when the user asked for a refresh.
    void showGitStatus(const LightCpp::Project::GitStatusSummary& summary,
                       bool withFileList);
    /// `git diff` for the active file, or the whole tree when none is open.
    void showGitDiff(bool staged);
    /// Commit arguments for the panel's "Sign commit" choice. GIT_TERMINAL_PROMPT
    /// is disabled for every queued command, so a missing GPG key fails with
    /// git's own message instead of hanging on a prompt.
    [[nodiscard]] QStringList gitCommitArguments(const QString& message) const;
    /// Bring a modeless Git window to the user's attention.
    void showGitWindow(QWidget* window);
    /// A message from one of the Git windows, in the Git output channel.
    void logGitWindowMessage(const QString& text);
    /// Grey out what the current repository state cannot do.
    void setGitActionsEnabled();

    /// Source the compiler reads and binary it produces for one editor.
    /// Build and run share this, so "run" always looks exactly where the
    /// last build wrote (unsaved buffers are built from a temp copy).
    struct BuildTarget {
        QString srcPath;          // what the compiler is invoked on
        QString exePath;          // what the linker writes
        bool tempSource = false;  // true when srcPath lives in %TEMP%
    };
    [[nodiscard]] BuildTarget resolveBuildTarget(CodeEditor* editor) const;
    /// Launch `exePath`, capturing its output into the Program Output channel.
    /// `arguments` reach the program in every output mode (captured, console
    /// pauser, embedded/external terminal).
    void startProgram(const QString& exePath, const QString& workDir,
                      const QStringList& arguments = {},
                      const QStringList& environment = {});
    /// Create the embedded program runner (a merged-channel QProcess whose
    /// output goes through the run decoder) exactly once. Used both by the
    /// captured Program Output mode and by embedded terminal modes.
    QProcess* ensureProgramRunner();
    /// The embedded terminal session's shell process (cmd / PowerShell …),
    /// lazily created and separate from runner_: its raw bytes land in the
    /// dedicated terminal channel, not in Program Output.
    QProcess* ensureTerminalRunner();
    /// Begin watching the user program launched inside the embedded
    /// terminal: a Toolhelp32 poll finds the program among the shell's
    /// descendants and pins the pid it found, so "can run again" follows the
    /// program's lifetime, not the shell's (a `cmd /k` shell outlives the
    /// program by design — and the program outlives the shell once it is
    /// stopped, which is the half that used to go unnoticed).
    void startTerminalProgramWatch(const QString& exePath);
    /// One poll tick: update the embedded-terminal program-alive state.
    void pollTerminalProgram();
    /// Stop the four child processes the window itself starts — the
    /// single-file compiler, the embedded program runner, the project build
    /// and the terminal shell — in one bounded sweep (see
    /// App::stopProcesses for the policy).
    ///
    /// The debugger's process is deliberately not in here: it belongs to
    /// DebuggerController, which has its own stop() and its own teardown
    /// rules (see R2-45).
    ///
    /// Called from closeEvent once the close is certain. Left to the
    /// destructors instead, the project build and the terminal shell would
    /// only be killed during the QObject teardown: after the save prompts and
    /// after the language server's own shutdown, i.e. with the window already
    /// unresponsive and the build tools still holding their file locks.
    LightCpp::App::ProcessShutdownReport stopChildProcesses();
    /// Stop the embedded terminal's program before the shell that started
    /// it: the tree kill plus, for anything that refused to go, a line in
    /// the terminal saying which image stayed alive.
    void stopTerminalProgram();
    /// Launch `exePath` through ConsolePauser.exe in its own console window
    /// (preferences run.output = "consolePauser"). Nothing is captured; the
    /// console owns the program's input and output.
    void startWithConsolePauser(const QString& exePath, const QString& workDir,
                                const QStringList& arguments,
                                const QStringList& environment = {});
    /// Launch `exePath` inside a user-defined terminal from the editable
    /// list (preferences run.output = a terminal id). Embedded terminals are
    /// captured by the Program Output channel; non-embedded ones open their
    /// own console window. Either way the IDE keeps no input field.
    void startInTerminal(const QString& exePath, const QString& workDir,
                         const QStringList& arguments,
                         const QStringList& environment = {});
    /// The system's default console code page as an iconv name ("GBK" on
    /// zh-CN Windows). Console-backed run modes compile the program's
    /// narrow literals for it, since their output lands in a real console
    /// window that starts at that code page.
    [[nodiscard]] static QString systemConsoleCharset();
    /// The execution charset the current run mode's output needs: empty for
    /// captured Program Output (the panel probes each line, so any encoding
    /// displays), the system console charset for ConsolePauser and terminal
    /// modes.
    [[nodiscard]] QString requiredExecCharset() const;
    /// The ConsolePauser.exe to run a given program with: one next to the
    /// program, else one next to the IDE, else the compiled-in fallback
    /// location. When found elsewhere it is copied next to the program, so
    /// the pairing travels with the binary. Empty when none was found.
    [[nodiscard]] QString resolveConsolePauser(const QString& exePath) const;
    /// Detached start through `cmd /c start`: `start` always allocates a
    /// brand-new console window, so the child never inherits the console of
    /// whatever terminal the IDE itself was launched from (an MSYS2
    /// mintty/bash session included — plain startDetached would print the
    /// program's output into that terminal).
    bool startDetachedInNewConsole(const QString& program,
                                   const QStringList& args,
                                   const QString& workDir,
                                   const QProcessEnvironment& env);
    /// Enable/disable the build and run actions for the current states.
    void updateRunActionStates();
    /// Tell the language server whose headers to resolve includes against,
    /// following the selected toolchain, and restart it when that changes —
    /// a language server reads its include paths once, at start-up.
    void applyToolchainHeaders();

    /// Ask the loaded plugins for the launch configuration of the selected
    /// C/C++ engine and hand it to the client.
    ///
    /// Everything engine-specific — executable, flags, initialization
    /// options — comes from the plugin; this method only gathers the host's
    /// half of the context (project root, toolchain headers, settings).
    /// Returns true when the configuration changed, which is the signal a
    /// running server needs a restart.
    bool configureLanguageServer();
    /// The background MSVC detection finished: store it, report it in the
    /// build channel, and hand clangd the MSVC headers it implies.
    void onMsvcDetected(const LightCpp::App::Msvc::Toolchain& toolchain);

    // --- code-completion backends -----------------------------------------
    /// Route a completion request to the configured backend (clangd/ccls as
    /// language servers, libclang in-process). Shared by every editor tab.
    void requestCompletionFor(CodeEditor* editor, int line, int column,
                              const QString& triggerChar);
    /// Run the last completion request against libclang and show the popup.
    /// The parse itself runs on the completer's worker thread.
    void deliverLibClangCompletion();
    /// Push the buffer and ask the language server for a completion at the
    /// position remembered in `lastCompletion_`. The server must already be
    /// initialized; callers that have to wait for the handshake go through
    /// LanguageServerClient::whenReady() first (R2-08). Shared by the first
    /// attempt and the retry so both take the same protocol path
    /// (changeDocument before requestCompletion).
    void requestLspCompletion(CodeEditor* editor);
    /// The libclang answer, back from the worker thread. Answers whose token
    /// is not the newest request describe text the caret has left behind and
    /// are dropped.
    void onLibClangCompleted(
        quint64 token, const QList<LightCpp::App::LspCompletionItem>& items,
        const QString& error);
    /// Schedule one re-issue of the most recent completion request. Returns
    /// false when the retry budget (preferences.completion.retryCount) is
    /// spent or nothing is pending.
    bool scheduleCompletionRetry();
    /// The user's server executable for `engine` ("clangd" | "ccls"), when
    /// one can be named. clangd honours `defaults.clangdPath`; ccls is looked
    /// for next to it and in the executable's directory. An empty answer
    /// means "let the plugin resolve it through PATH" — the plugin owns that
    /// fallback, this method only says what the user configured.
    [[nodiscard]] QString languageServerToolPath(const QString& engine) const;
    /// Candidate libclang.dll locations, best first: the toolchain the IDE
    /// itself runs on (its libstdc++/libwinpthread are already in the
    /// process), the configured clangd directory, then the executable's
    /// directory. Empty when none exists.
    [[nodiscard]] QStringList resolveLibClangPaths() const;

    /// A completion request kept around so a failed one can be re-issued.
    struct PendingCompletion {
        QPointer<CodeEditor> editor;
        QString lintPath;
        int line = 0;
        int column = 0;
        QString triggerChar;
        /// Which user-initiated request this is. A retry keeps the generation it
        /// was scheduled under, so a queued (ready-edge) callback from an older
        /// request can tell that the user has typed on and dropped it — without
        /// this it would ask at a position nobody is looking at and spend the
        /// newer request's retry budget.
        quint64 generation = 0;
    };
    /// preferences.completion.*: which engine answers completions, and how
    /// many times a failed request is retried.
    QString completionBackend_ = QStringLiteral("clangd");
    int completionRetryCount_ = 2;
    int completionAttempts_ = 0;
    PendingCompletion lastCompletion_;
    /// Bumped for every request the user starts; see PendingCompletion.
    quint64 completionGeneration_ = 0;
    /// In-process completion engine (libclang.dll), used when the
    /// preferences name it as the backend. Created in the constructor.
    LightCpp::App::LibClangCompleter* libClang_ = nullptr;
    /// Token of the libclang request whose answer is still wanted; bumped for
    /// every new request so a slow parse cannot overwrite a newer popup.
    quint64 libclangToken_ = 0;
    quint64 libclangTokenCounter_ = 0;

    // --- widgets ---
    std::unique_ptr<LightCpp::Settings::SettingsStore> settings_;
    QTabWidget* tabWidget_;
    /// The vertical activity bar on the far left, VSCode style: an icon
    /// column plus one page stack. The icon column replaced a west-facing
    /// QTabWidget whose vertical titles consumed ~100 px of the sidebar.
    IconRail* sideTabs_ = nullptr;
    /// The shell's two splitters, kept so plugin panels can be inserted on
    /// the right and bottom edges after start-up.
    QSplitter* mainSplitter_ = nullptr;
    QSplitter* outerSplitter_ = nullptr;
    /// Editors created by an EditorProvider, keyed by their tab widget.
    QHash<QWidget*, LightCpp::Plugin::EditorHandle*> pluginEditors_;
    /// One background task a plugin started (IdeServices::beginTask), as the
    /// status bar shows it.
    struct PluginTask {
        QString title;
        QString message;
        int percent = -1;  // negative: indeterminate
        bool cancelled = false;
        std::function<void()> onCancel;
    };
    QHash<int, PluginTask> pluginTasks_;
    int nextPluginTaskId_ = 1;
    int currentPluginTaskId_ = 0;
    QWidget* pluginTaskWidget_ = nullptr;
    QLabel* pluginTaskLabel_ = nullptr;
    QProgressBar* pluginTaskProgress_ = nullptr;
    QToolButton* pluginTaskCancel_ = nullptr;
    /// One host event subscription. The callback lives here, so removing the
    /// entry is what stops it from firing.
    struct PluginSubscription {
        QString pluginName;
        QString event;
        std::function<void(const QJsonObject&)> callback;
    };
    QHash<int, PluginSubscription> pluginSubscriptions_;
    int nextPluginSubscriptionId_ = 1;
    /// Panels created through IdeServices::showPluginPanel, keyed by
    /// "pluginName/panelId". The host owns the widgets and their tab.
    QHash<QString, QWidget*> pluginPanels_;
    QTabWidget* pluginPanelTabs_ = nullptr;
    /// Declarative UI extension records from Lua plugins (panels, sidebar
    /// pages, settings pages, status widgets, editor bars and menus).
    struct PluginWidgetRecord {
        QString pluginName;
        QString kind;
        QString title;
        QWidget* widget = nullptr;
        QJsonObject spec;
        PluginUiEventCallback onEvent;
    };
    QHash<QString, PluginWidgetRecord> pluginWidgets_;
    /// Declarative settings schemas announced by Lua plugins.
    QHash<QString, QJsonObject> pluginSettingsSchemasJson_;
    /// Build the QWidget tree for a declarative widget spec.
    QWidget* buildPluginWidget(const QJsonObject& spec,
                               const PluginUiEventCallback& onEvent);
    /// Rebuild the status-bar task widget from pluginTasks_ (creating it on
    /// first use).
    void updatePluginTaskUi();
    /// Deliver `payload` to every subscription of `event`.
    void emitPluginEvent(const QString& event, const QJsonObject& payload);
    /// Plugin-contributed panels docked on the right and along the bottom.
    /// Created on demand by the first SidebarPanelProvider for that edge.
    QTabWidget* rightTabs_ = nullptr;
    QTabWidget* bottomTabs_ = nullptr;
    /// Lazily created QNetworkAccessManager for plugin downloads.
    QNetworkAccessManager* network_ = nullptr;
    /// Outline page: the active document's symbol tree (documentSymbol).
    QTreeWidget* outlineTree_ = nullptr;
    /// Breadcrumb bar: the enclosing-symbol chain of the caret, one flat
    /// button per scope level.
    QWidget* breadcrumbBar_ = nullptr;
    QHBoxLayout* breadcrumbLayout_ = nullptr;
    /// The strip plugin EditorTopBarProviders fill, directly above the editor
    /// tabs. Hidden while no provider contributes a widget.
    QWidget* editorTopBarArea_ = nullptr;
    /// Names of the last breadcrumb chain — rebuilding is skipped while the
    /// chain is unchanged (cursor moves fire per keystroke).
    QString breadcrumbKey_;
    /// A plugin-supplied suffix appended to the window title (see
    /// IdeUiExtension::setWindowTitleSuffix). Empty by default.
    QString windowTitleSuffix_;
    QListWidget* pluginList_ = nullptr;
    /// The "this change needs a restart" banner above the plugin list plus
    /// its Restart IDE button. Shown only while a C++ plugin is disabled
    /// but still loaded — Lua plugins apply immediately.
    QWidget* restartBanner_ = nullptr;
    QPushButton* restartButton_ = nullptr;
    FileExplorer* fileExplorer_;
    ProjectManager* projectManager_ = nullptr;
    OutputPanel* outputPanel_;
    LightCpp::App::SurfaceCompositor* surfaceCompositor_ = nullptr;
    LightCpp::App::CustomTitleBar* customTitleBar_ = nullptr;
    bool framelessModeActive_ = false;
    double hostWindowOpacity_ = 1.0;
    LightCpp::Plugin::WindowRenderMode windowRenderMode_ =
        LightCpp::Plugin::WindowRenderMode::Opaque;
    void applySurfaceVisuals();
    void updateCustomTitleBarChrome(bool enableFrameless);
    void notifyIdeUiExtensionsSurfaceChanged();
    /// Variables / Watch / Call Stack / Registers. A table, not a transcript:
    /// see DebugView's header for why this is not part of the Output panel.
    LightCpp::App::DebugView* debugView_ = nullptr;
    /// The Tests page: setup, case tree, run log and coverage summary. The
    /// process lives in the controller, not here.
    LightCpp::App::TestExplorer* testExplorer_ = nullptr;
    /// The test presets read from the build tree, in file order. Refreshed
    /// when the executable changes, because that is what names the tree.
    QList<LightCpp::Testing::CtestPreset> testPresets_;
    LightCpp::App::TestController* testController_ = nullptr;
    /// The debugger's raw console in its own window (Debug > Debug Console).
    /// Created on first use, kept afterwards so closing and reopening it does
    /// not throw the transcript away.
    LightCpp::App::DebugLogWindow* debugLogWindow_ = nullptr;
    QDialog* analysisDialog_ = nullptr;
    AnalysisPanel* analysisPanel_ = nullptr;
    QDialog* terminalDialog_ = nullptr;
    TerminalWidget* terminalWidget_ = nullptr;
    /// The real pseudo-terminal session (POSIX). Null when the platform has no
    /// pty implementation; `terminalProcess_` is the pipe-based fallback then.
    std::unique_ptr<LightCpp::Workbench::Terminal::PtyProcess> terminalPty_;
    QProcess* terminalProcess_ = nullptr;
    QDialog* testRunnerDialog_ = nullptr;
    TestExplorerPanel* testRunnerPanel_ = nullptr;
    QDialog* debugViewsDialog_ = nullptr;
    DebugViewsPanel* debugViewsPanel_ = nullptr;
    LightCpp::App::Debug::DebugViewsModel* debugViewsModel_ = nullptr;
    LightCpp::App::Debug::BreakpointModel* debugBreakpointModel_ = nullptr;
    MarkdownPreviewDialog* markdownPreviewDialog_ = nullptr;
    /// Find/replace bar docked under the editor tabs; hidden until Ctrl+F.
    FindBar* findBar_ = nullptr;
    QComboBox* encodingCombo_;
    /// The line-ending drop-down (LF / CRLF) to the left of the encoding
    /// combo. Reflects the active buffer's line endings; picking one sets a
    /// per-tab override that encodedSavePayload() honours on the next save.
    QComboBox* eolCombo_ = nullptr;
    /// Status-bar file-type picker. Built from the loaded language plugins;
    /// plain text is the only entry the IDE core itself provides.
    QComboBox* fileTypeCombo_ = nullptr;
    QLabel* statusCursor_;
    QLabel* statusFile_;
    /// Plugin-provided file types, plain text first.
    QList<FileTypeInfo> fileTypes_;
    QString defaultFileType_ = QStringLiteral("plaintext");
    bool updatingFileTypeCombo_ = false;

    // --- actions ---
    QAction* actNew_;
    QAction* actOpen_;
    QAction* actSave_;
    QAction* actSaveAs_;
    QAction* actSaveAll_;
    QAction* actExit_;
    QAction* actAbout_;
    QAction* actOpenFolder_;
    QAction* actReloadSettings_ = nullptr;  // re-read config/*.json
    QAction* actSettings_ = nullptr;        // edit config/*.json in a dialog
    QAction* actOpenConfigDir_ = nullptr;   // open the config folder in Explorer
    QAction* actCommandPalette_ = nullptr;
    QAction* actMarkdownPreview_ = nullptr;
    QAction* actNotificationCenter_ = nullptr;
    QAction* actOpenAnalysisPanel_ = nullptr;
    QAction* actOpenTerminalPanel_ = nullptr;
    QAction* actOpenTestRunnerPanel_ = nullptr;
    QAction* actOpenDebugViewsPanel_ = nullptr;
    QAction* actToggleExplorer_ = nullptr;  // show/hide the explorer panel
    QAction* actToggleOutput_ = nullptr;    // show/hide the output panel
    // View menu entries for the remaining activity-bar pages: each is
    // checkable and checked while that page is the visible one (F4: before
    // these the View menu only offered Explorer and Output).
    QAction* actToggleProjectPanel_ = nullptr;
    QAction* actToggleGitPanel_ = nullptr;
    QAction* actToggleDebugPanel_ = nullptr;
    QAction* actToggleTestsPanel_ = nullptr;
    QAction* actToggleOutlinePanel_ = nullptr;
    QAction* actTogglePluginsPanel_ = nullptr;
    QAction* actSyntaxCheck_;
    QAction* actCompile_ = nullptr;        // single-file compile (F7)
    QAction* actCompileRun_ = nullptr;     // compile, then run (F5)
    QAction* actRun_ = nullptr;            // run the last build (Ctrl+F5)
    QAction* actStopRun_ = nullptr;        // kill the running program (Shift+F5)
    QAction* actDebugStart_ = nullptr;     // start a debug session (F4)
    QAction* actDebugStop_ = nullptr;      // kill the debug session
    QAction* actDebugContinue_ = nullptr;  // resume after a breakpoint
    QAction* actDebugPause_ = nullptr;     // interrupt a running target (F6)
    QAction* actDebugAttach_ = nullptr;    // attach to a pid / core / stub
    QAction* actDebugLogWindow_ = nullptr; // the raw console window
    QAction* actDebugSelectTarget_ = nullptr;  // Debug > Select Debug Target...
    QAction* actDebugStepOver_ = nullptr;  // F10
    QAction* actDebugStepInto_ = nullptr;  // F11
    QAction* actDebugStepOut_ = nullptr;   // Shift+F11
    QAction* actTestRefresh_ = nullptr;    // re-list the cases (Tests > Refresh)
    QAction* actTestRunAll_ = nullptr;
    QAction* actTestRunSelected_ = nullptr;
    QAction* actTestRerun_ = nullptr;
    QAction* actTestRerunFailed_ = nullptr;
    QAction* actTestStop_ = nullptr;
    QAction* actTestCoverage_ = nullptr;   // load an lcov / gcov report
    QAction* actToggleBreakpoint_ = nullptr;  // F9
    QAction* actFold_ = nullptr;           // collapse the block at the caret
    QAction* actUnfold_ = nullptr;         // expand the block around the caret
    QAction* actFoldAll_ = nullptr;
    QAction* actUnfoldAll_ = nullptr;
    QAction* actFind_ = nullptr;           // open the find bar (Ctrl+F)
    QAction* actFindNext_ = nullptr;       // F3
    QAction* actFindPrev_ = nullptr;       // Shift+F3
    QAction* actReplace_ = nullptr;        // open the bar in replace mode (Ctrl+H)
    QAction* actUndo_ = nullptr;           // Edit > Undo (Ctrl+Z)
    QAction* actRedo_ = nullptr;           // Edit > Redo (Ctrl+Y)
    QAction* actCut_ = nullptr;            // Edit > Cut (Ctrl+X)
    QAction* actCopy_ = nullptr;           // Edit > Copy (Ctrl+C)
    QAction* actPaste_ = nullptr;          // Edit > Paste (Ctrl+V)
    QAction* actSearchInProject_ = nullptr; // Edit > Search in Project (Ctrl+Shift+F)
    QAction* actSwitchHeaderSource_ = nullptr; // Edit > Switch Header/Source (Alt+O)
    QAction* actGotoDeclaration_ = nullptr;    // Edit > Go to Declaration (Ctrl+F12)
    QAction* actGotoImplementation_ = nullptr; // Edit > Go to Implementation (Ctrl+F11)
    QAction* actFindReferences_ = nullptr;     // Edit > Find References (Shift+F12)
    QAction* actGoToSymbol_ = nullptr;         // Edit > Go to Symbol in File (Ctrl+Shift+O)
    QAction* actRenameSymbol_ = nullptr;       // Edit > Rename Symbol (Ctrl+Shift+R)
    QAction* actQuickFix_ = nullptr;           // Edit > Quick Fix (Ctrl+.)
    QAction* actToggleBookmark_ = nullptr;     // Edit > Toggle Bookmark (Ctrl+F2)
    QAction* actNextBookmark_ = nullptr;       // Edit > Next Bookmark (F2)
    QAction* actPrevBookmark_ = nullptr;       // Edit > Previous Bookmark (Shift+F2)
    QAction* actFormat_ = nullptr;         // clang-format the whole file
    QAction* actFormatFolder_ = nullptr;   // clang-format a folder
    QAction* actFormatProject_ = nullptr;  // clang-format the open project
    QAction* actOpenProject_ = nullptr;    // File > Open Project...
    QAction* actNewProject_ = nullptr;     // File > New Project...
    QAction* actConfigureProject_ = nullptr;
    QAction* actBuildProject_ = nullptr;
    QAction* actBuildRunProject_ = nullptr;
    QAction* actRunProject_ = nullptr;
    QAction* actCleanProject_ = nullptr;
    QAction* actRebuildProject_ = nullptr;
    QAction* actInstallProject_ = nullptr;
    QAction* actDeployProject_ = nullptr;
    QAction* actShowCompileCommand_ = nullptr;
    QAction* actRunConfig_ = nullptr;
    QAction* actCloseProject_ = nullptr;
    QAction* actGitRefresh_ = nullptr;
    QAction* actGitStageAll_ = nullptr;
    QAction* actGitUnstageAll_ = nullptr;
    QAction* actGitCommit_ = nullptr;
    QAction* actGitLog_ = nullptr;
    QAction* actGitDiff_ = nullptr;
    QAction* actGitDiffStaged_ = nullptr;
    QAction* actGitBranches_ = nullptr;
    QAction* actGitClone_ = nullptr;
    QAction* actGitInit_ = nullptr;

    // --- git state ---
    LightCpp::App::GitClient* git_ = nullptr;
    /// Branch / drift / dirty marker, at the right of the status bar.
    QLabel* statusGit_ = nullptr;
    /// Latest status, kept so commands can report drift without re-querying.
    LightCpp::Project::GitStatusSummary gitStatus_;
    bool inRepository_ = false;
    /// Set by an explicit refresh, so the next status answer prints the whole
    /// file list while an automatic one stays to a single line.
    bool gitStatusWantsFileList_ = false;
    /// Whether statusGit_ is currently part of the status bar's item list.
    /// removeWidget() does not reparent, so parentWidget() cannot tell —
    /// only this flag can, and re-inserting without it would double-insert.
    bool gitSlotInserted_ = false;

    // --- plugin notifications (bottom-right prompt window + history) ---
    LightCpp::App::NotificationCenter* notificationCenter_ = nullptr;
    /// One missing-language-server prompt per language per session is enough.
    QSet<QString> lspMissingNotified_;
    /// Last server-failure text, so the same message is not logged every time
    /// a retry re-triggers the identical failure (it used to flood the pane).
    QString lastLanguageServerError_;

    // --- git panel ---
    QWidget* gitPanel_ = nullptr;
    /// The Outline and Plugins activity-bar pages. The page wrappers
    /// (not the inner tree/list) are what the rail holds, so the View menu
    /// needs these handles to switch to them (F4).
    QWidget* outlinePanel_ = nullptr;
    QWidget* pluginPanel_ = nullptr;
    QStackedWidget* gitStack_ = nullptr;
    QWidget* gitNoFolderPage_ = nullptr;
    QWidget* gitNoRepoPage_ = nullptr;
    QWidget* gitRepoPage_ = nullptr;
    QLabel* gitNoRepoLabel_ = nullptr;
    QLabel* gitBranchLabel_ = nullptr;
    QPlainTextEdit* gitCommitMessage_ = nullptr;
    QCheckBox* gitSignCommit_ = nullptr;
    QPushButton* gitCommitButton_ = nullptr;
    /// Modeless windows, kept alive between uses; they follow the project.
    QPointer<GitBranchDialog> gitBranchDialog_;
    QPointer<GitHistoryDialog> gitHistoryDialog_;
    QPushButton* gitCreateRepositoryButton_ = nullptr;
    QToolButton* statusNotifications_ = nullptr;
    QToolButton* gitStageAllButton_ = nullptr;
    QToolButton* gitUnstageAllButton_ = nullptr;
    QToolButton* gitRefreshButton_ = nullptr;
    QToolButton* gitSyncButton_ = nullptr;
    QToolButton* gitMoreButton_ = nullptr;
    QTreeWidget* gitChangesTree_ = nullptr;
    /// Repository root the tree was last filled from.
    QString gitPanelRepositoryRoot_;
    /// True while the commit currently running came from the panel's box, so
    /// a successful command is the moment the box may be cleared.
    bool gitCommitFromPanel_ = false;
    /// Where a clone started from the wizard should be opened on success.
    QString pendingCloneTarget_;
    /// Where an init started from the wizard should be opened on success.
    QString pendingInitTarget_;

    // --- open project state ---
    ProjectKind projectKind_ = ProjectKind::None;
    /// Summary of the open project, whatever its format. The full model —
    /// units, flags, makefile choices, CMake options — stays inside the
    /// project backend plugin; the IDE only ever sees this summary and the
    /// build steps the backend answers with.
    LightCpp::Plugin::ProjectSummary pluginSummary_;
    bool hasPluginProject_ = false;
    /// The file the user opened; kept for the window title even when the
    /// project model itself only needs the directory.
    QString projectPath_;
    /// Process running the current project build step; lazily created.
    QProcess* projectProcess_ = nullptr;
    /// Steps still to run. The one at the front is in flight.
    QList<ProjectStep> projectSteps_;
    /// Binary the last project build produced, i.e. what "Run Project" starts.
    QString lastProjectExe_;
    QString debugTargetOverride_;
    qint64 lastSingleBuildMs_ = 0;
    qint64 lastProjectBuildMs_ = 0;
    /// Set by "Build and Run Project": the next successful build starts the
    /// program instead of stopping at the build log.
    bool runAfterProjectBuild_ = false;
    /// Selected build target from the toolbar (empty = all/default).
    QString projectTarget_;
    /// Toolbar target selector.
    QComboBox* projectTargetCombo_ = nullptr;
    /// The window's one QMenuBar. Kept as a member because the frameless
    /// chrome wrapper becomes the menu widget: QWidget::menuBar() would
    /// otherwise create a fresh QMenuBar and replace (deleting) the wrapper.
    QMenuBar* hostMenuBar_ = nullptr;
    /// Run settings for the open project (arguments, working directory,
    /// environment), loaded when the project opens.
    LightCpp::App::ProjectRunConfiguration runConfig_;

    /// MSVC located at start-up, in the background. cl.exe cannot be launched
    /// bare — it needs INCLUDE/LIB pointing at both its own toolset and the
    /// Windows SDK, which normally vcvarsall.bat would set up. See
    /// MsvcToolchain.hpp; the detector must outlive the window because its
    /// worker thread emits through itself.
    LightCpp::App::Msvc::ToolchainDetector* msvcDetector_ = nullptr;
    LightCpp::App::Msvc::Toolchain msvcToolchain_;
    /// The detection result has been stored (and reported) once already.
    bool msvcDetectionApplied_ = false;
    /// Compiler launched by the most recent build, so the failure message can
    /// name the path that was actually missing.
    QString lastCompilerPath_;

    // --- syntax check (clangd over LSP) ---
    LightCpp::App::LanguageServerClient* lsp_;
    QTimer* lintDebounceTimer_;      // batches didChange notifications
    CodeEditor* pendingLintEditor_ = nullptr;
    /// Maps an LSP completion request id to the editor that issued it,
    /// so the async response can be routed back to the right popup.
    /// QPointer auto-nulls when the editor (tab) is destroyed.
    QMap<int, QPointer<CodeEditor>> pendingCompletions_;
    /// Id of the most recently issued completion request. Responses for
    /// older requests are stale (the prefix has moved on) and must be
    /// ignored — otherwise an outdated empty result dismisses the popup
    /// that a newer response just filled.
    int latestCompletionId_ = 0;

    /// Same routing for textDocument/definition: request id -> editor.
    QMap<int, QPointer<CodeEditor>> pendingDefinitions_;
    /// Id of the most recently issued definition request. A slow answer for
    /// an earlier Ctrl+Click must not yank the view away from wherever the
    /// user has navigated since.
    int latestDefinitionId_ = 0;

    /// Outstanding declaration/implementation/references requests:
    /// request id -> kind (0 = declaration, 1 = implementation,
    /// 2 = references), plus the newest request id for staleness guarding.
    QMap<int, int> navigationKinds_;
    int latestLocationRequestId_ = 0;
    /// The newest in-flight signature-help request id; older answers are
    /// stale and dropped (same guard as latestCompletionId_).
    int latestSignatureHelpId_ = 0;
    /// The newest in-flight documentSymbol request id (staleness guard).
    int latestOutlineRequestId_ = 0;
    /// One flattened outline entry — the tree walked into a list so the
    /// Ctrl+Shift+O dialog can filter it without touching the tree widget.
    struct OutlineEntry {
        QString name;
        QString detail;
        int kind = 0;
        int line = 0;
        int endLine = 0;  // last line of the symbol's body (breadcrumb scope)
        int depth = 0;
    };
    /// Flattened symbols of the outline answer currently shown.
    QList<OutlineEntry> outlineEntries_;
    /// The file the outlineEntries_ describe. The breadcrumb must not show
    /// another tab's scope chain after a tab switch.
    QString outlineFilePath_;
    /// The newest in-flight rename / codeAction request ids.
    int latestRenameRequestId_ = 0;
    int latestCodeActionRequestId_ = 0;
    /// Quick fixes returned for the current position, in server order; the
    /// popup menu's index maps into this list.
    QList<LightCpp::App::LspCodeAction> pendingCodeActions_;
    /// Format one signature-help answer into rich text for the tooltip:
    /// the label HTML-escaped with the active parameter bolded. (A plain
    /// private method, not a slot — MOC would demand a metatype for the
    /// parameter here.)
    void showSignatureHelp(const LightCpp::App::LspSignatureHelp& help);

    // --- outline / document symbols -----------------------------------------
    /// Build the "Outline" page (a symbol tree for the active editor) and
    /// add it to the side bar. Called once from the constructor.
    QWidget* createOutlinePanel();
    /// Ask clangd for the active editor's symbol tree. No-op for
    /// non-C/C++-like files, unsaved-less paths or a stopped server.
    void requestOutline();
    /// Rebuild the outline tree and the flattened symbol cache from one
    /// documentSymbol answer — but only if it is the newest request AND
    /// still describes the active editor's document.
    void applyOutlineSymbols(const QString& filePath,
                             const QList<LightCpp::App::LspSymbol>& symbols);
    /// Move the active editor's cursor to a 0-based symbol line, scroll it
    /// into view and give it focus.
    void jumpToSymbolLine(int line);
    /// Ctrl+Shift+O: a small dialog filtering the flattened symbol list of
    /// the active document; picking an entry jumps to it.
    void showSymbolSearch();

    // --- workspace edits (rename / quick fix) -------------------------------
    /// Apply a flattened workspace-edit list to the open editors whose lint
    /// path matches (edits are grouped per document and applied bottom-up so
    /// earlier insertions don't shift later positions). Returns the number
    /// of applied edits; `skippedFiles` counts distinct files with edits but
    /// no open tab.
    int applyWorkspaceEdits(const QList<LightCpp::App::LspTextEdit>& edits,
                            int* skippedFiles = nullptr);
    /// Edit > Rename Symbol: prompt for the new name, ask clangd, apply.
    void renameSymbolAtCursor();
    /// Edit > Quick Fix: request codeActions for the diagnostics around the
    /// cursor; the answer pops a menu of fixes at the caret.
    void requestQuickFix();

    // --- breadcrumb ----------------------------------------------------------
    /// Rebuild the clickable scope chain (enclosing symbols of the caret)
    /// under the editor tabs. Hidden when there is no outline data. Skipped
    /// entirely when the chain did not change since the last rebuild.
    void updateBreadcrumb();

    /// Latest diagnostics per document, keyed by the editor's lint path
    /// (a virtual temp path for unsaved buffers). Feeds the Problems list.
    QHash<QString, QList<LightCpp::App::LspDiagnostic>> diagnosticsByFile_;
    /// Compiler diagnostics parsed out of the last build's log — the
    /// Problems (Compiler) channel and the editors' second diagnostic layer.
    QList<ProblemEntry> compilerProblems_;
    /// Unfinished trailing log lines between output chunks (one per
    /// compiler process; a chunk can end mid-line).
    QString compilerLineTail_;
    QString projectLineTail_;
    /// Length of the Build Log channel when the current project build
    /// started; "save the build log" writes from here, so the file holds this
    /// build and not the channel's history.
    int buildLogStartOffset_ = 0;
    /// Working directory of the build in flight — compiler log lines with
    /// relative paths are resolved against it.
    QString currentBuildWorkingDir_;
    /// Headers the language server should resolve includes against, following
    /// the selected kit. Held here rather than inside the LSP client: the
    /// client is protocol code now, and "which compiler is selected" is a host
    /// question the plugin is told the answer to.
    LightCpp::App::ToolchainHeaders toolchainHeaders_;
    /// clangd's --fallback-style (a kit may override the global preference).
    /// Passed to the plugin as data; the plugin turns it into a flag.
    QString clangdFallbackStyle_;
    /// Set while merged diagnostics are pushed INTO the editors, so the
    /// diagnosticsChanged echo is not stored back into diagnosticsByFile_.
    bool applyingCompilerDiagnostics_ = false;
    /// The compilation database the running language server was launched
    /// against. After a build writes a new one (G10), the stamp no longer
    /// matches and the server is restarted so clangd reloads it.
    LightCpp::App::CompileDatabaseWatch::Stamp lspDatabaseStamp_;
    /// Documents the current language-server session has been told are open
    /// (lint paths, including virtual paths for unsaved buffers). On a project
    /// switch (G11) entries outside the new root get a didClose, so the
    /// server stops answering for the old project's files.
    QSet<QString> lspOpenDocuments_;

    // --- single-file compiler / runner ---
    QProcess* compiler_ = nullptr;   // lazily created; reused across builds
    QProcess* runner_ = nullptr;     // lazily created; reused across runs
    /// The embedded terminal session's shell, separate from runner_: its
    /// raw output goes to the dedicated terminal channel.
    QProcess* terminalRunner_ = nullptr;
    /// Terminal-program lifetime watch: image name of the exe typed into
    /// the shell, the pid it was pinned to, the current aliveness, and the
    /// launch-time grace timer source. There is no "seen it once" flag any
    /// more: remembering the pid says the same thing and answers more.
    QString terminalProgramImage_;
    /// The pid the watch pinned the program to once it saw it, or 0 while it
    /// has not. Kept because the shell's lifetime is not the program's: once
    /// the shell is gone this is the only thing that can answer "is it still
    /// running?" — and it answers with the image too, so a reused pid reads
    /// as gone instead of as alive.
    unsigned long terminalProgramPid_ = 0;
    bool terminalProgramRunning_ = false;
    QElapsedTimer terminalProgramLaunch_;
    QTimer* terminalProgramTimer_ = nullptr;
    /// The terminal channel's stack/combo index once it has been opened.
    int terminalChannel_ = -1;
    /// The debug session (gdb / lldb / cdb). Created in the constructor.
    LightCpp::App::DebuggerController* debugger_ = nullptr;
    LightCpp::App::DebugInspector* inspector_ = nullptr;
    /// Breakpoints as "normalizedPath:line" keys — survives tab switches and
    /// is replayed into every new debug session.
    QSet<QString> breakpointKeys_;
    /// Set by onCompileAndRun(): run the produced binary once the build
    /// finishes successfully.
    bool runAfterBuild_ = false;
    /// Binary produced by the most recent build, i.e. what "Run" launches.
    QString lastBuildExe_;
    /// Narrow-literal execution charset the last single-file build used
    /// ("" = the compiler's default). A console-backed run mode needs the
    /// system code page, so switching run modes invalidates the binary
    /// until it is rebuilt with the matching -fexec-charset.
    QString lastBuildExecCharset_;
    /// Console-output decoders (UTF-8 vs local code page probe): single-file
    /// compiler, project build steps, and the embedded program runner.
    LightCpp::App::ConsoleDecoder buildDecoder_;
    LightCpp::App::ConsoleDecoder projectBuildDecoder_;
    LightCpp::App::ConsoleDecoder runDecoder_;
    /// The embedded terminal gets the streaming variant: its lines do not end
    /// (a prompt has no newline for minutes), so the line decoder's "wait for
    /// the terminator" would make the terminal look dead — but decoding each
    /// chunk raw would cut multi-byte characters at the seam (R2-41).
    LightCpp::App::ConsoleStreamDecoder terminalStreamDecoder_;
    /// preferences.run.output — "program" (default), "consolePauser", or
    /// the id of a terminal from the editable list.
    QString programOutputMode_ = QStringLiteral("program");
    /// The selected terminal's fields, valid when programOutputMode_ refers
    /// to a terminal id (not "program"/"consolePauser").
    QString runTerminalName_;
    QString runTerminalCommand_;
    bool runTerminalEmbedded_ = true;
    /// Debug/Release, at the far right of the toolbar.
    QComboBox* configCombo_ = nullptr;
    /// The active kit, at the right of the toolbar next to it.
    QComboBox* kitCombo_ = nullptr;

    // --- applied settings (kept in sync by applyPreferences) --------------
    /// languageService.clangd.* gates.
    bool clangdEnabledByDefault_ = true;
    bool clangdCompletionEnabled_ = true;
    bool clangdDiagnosticsEnabled_ = true;
    bool clangdNavigationEnabled_ = true;
    /// languageService.clangFormat.* gates.
    bool clangFormatEnabled_ = true;
    bool formatOnSave_ = false;
    /// Raw style string ("file" = built-in default); resolved where used.
    QString clangFormatFallbackStyle_;
    /// performance.largeFile limits in MB (0 = no limit).
    int largeFileHighlightMB_ = 0;
    int largeFileIndexMB_ = 0;
    int largeFileParseMB_ = 0;
    /// build.singleFileOutputDirectory (empty = next to the source file).
    QString singleFileOutputDir_;
    /// files.longLineMode == "wrap": lines longer than the editor are broken
    /// at its edge instead of scrolling sideways.
    bool longLinesWrap_ = false;
    /// files.showWhitespaces / files.showIndentGuides, applied to every
    /// editor created later as well as to the open ones.
    bool editorsShowWhitespaces_ = false;
    bool editorsShowIndentGuides_ = false;
    /// general.autoSave — the tick writes every modified named buffer.
    QTimer* autoSaveTimer_ = nullptr;
    /// Watches every open editor's file for changes made outside the IDE.
    QFileSystemWatcher* fileWatcher_ = nullptr;
    /// When our own save fired a fileChanged, the event within this window
    /// (ms since the write) is ours and must not reload the buffer.
    QHash<QString, qint64> selfWriteMs_;
    /// files.encoding default for new buffers (canonical encoding name).
    QString defaultEncodingName_ = QStringLiteral("UTF-8");
    /// files.lineEnding resolved for this platform: "LF" or "CRLF".
    QString lineEndingForSaving_ = QStringLiteral("CRLF");
    /// fonts.editor, when the settings name one; applied to new tabs too.
    QFont editorFont_;
    /// The application font as it was before any preference touched it —
    /// what "(built-in default)" restores when the user un-picks a custom
    /// toolbar font. Captured before the first applyPreferences() runs.
    QFont defaultAppFont_;
    /// One log line per oversized file+feature, not one per keystroke.
    QSet<QString> largeFileNoted_;

    // --- code formatting (clang-format) ---
    LightCpp::App::CodeFormatter* formatter_ = nullptr;
    /// Editor that asked for the format in flight, so the answer lands in the
    /// buffer it describes even if the user switched tabs meanwhile.
    QPointer<CodeEditor> formatTarget_;
    int latestFormatRequest_ = 0;
    /// Outstanding textDocument/formatting request; 0 when none. Kept apart
    /// from latestFormatRequest_ because the two answers come from different
    /// processes and an id from one must not be mistaken for the other's.
    int latestLspFormatRequest_ = 0;

    // --- batch formatting (clang-format -i) ---
    LightCpp::App::BatchFormatter* batchFormatter_ = nullptr;
    /// Id of the batch in flight; a late `finished` for an earlier one is
    /// dropped so it cannot clobber the summary of the current run.
    int latestBatchRequestId_ = 0;
    /// Paths that were actually written on disk by the last batch — used to
    /// reload the open, clean tabs that match them.
    QStringList batchFormattedPaths_;

    // new-file counter
    int untitledCounter_ = 0;

    // --- plugins ------------------------------------------------------------
    /// Owns the loaded C++ plugins (QPluginLoader) and the Lua host's
    /// script adapters. Created in the constructor; loads once, no hot reload.
    LightCpp::Plugin::PluginManager* pluginManager_ = nullptr;
    /// The resolved plugins directory, cached by loadPlugins() so every
    /// consumer — the panel list, the enable/disable/uninstall actions —
    /// uses exactly the directory the plugins were loaded from (R2-17).
    QString pluginDir_;
    /// The Plugins menu, created lazily by the first registered command.
    class QMenu* pluginsMenu_ = nullptr;
    /// Set by onRestartIde(): the accepted closeEvent spawns a fresh
    /// instance, so the unsaved-file prompts still run before the restart.
    bool restartPending_ = false;
    /// Set when a C++ plugin was enabled that is not running yet — it only
    /// loads at the next start, so the plugin panel offers the restart.
    bool cppReloadPending_ = false;
    /// Route a language-server / completion-backend log line to the Output
    /// channel of the backend it belongs to — Clangd Output, ccls Output or
    /// libclang Output — so the three never mix in one view.
    void appendLanguageServerLog(const QString& text);
    /// The Output channel matching the configured completion backend.
    [[nodiscard]] OutputPanel::Channel serverLogChannel() const;
    /// The Output channel of the language-server PROCESS (Clangd Output or
    /// ccls Output), decided by the executable rather than by the current
    /// backend setting — so a server's own messages, including its death, land
    /// in its own pane even after the user switches backends.
    [[nodiscard]] OutputPanel::Channel serverProcessLogChannel() const;
    void appendServerProcessLog(const QString& text);
    /// libclang's own chatter, always in the libclang Output pane.
    void appendLibClangLog(const QString& text);
    /// Look up an action by its objectName (the id plugins use).
    [[nodiscard]] QAction* findNamedAction(const QString& id) const;
    /// Discover and load plugins (shared libraries + Lua scripts) and log
    /// what came up. Called once, from the constructor.
    void loadPlugins();
    /// Fill the Tests panel's framework combo from the loaded adapters and
    /// restore the last setup. Runs right after loadPlugins(): the adapters
    /// are what the panel lists, and before the load there are none.
    void configureTestExplorer();
    /// Push the panel's setup into the controller (adapter, binary, timeout).
    void applyTestSetup();
    /// Re-read the build tree's CTest presets and hand their names to the
    /// panel. Cheap (two small JSON files) and called whenever the executable
    /// path changes, because for CTest that path *is* the build tree.
    void reloadTestPresets();
    /// Ask for a coverage report file and show its totals in the panel.
    void loadCoverageReport();
    /// Bring the Tests page to the front. Every test action calls it: a run
    /// the user cannot see is a run that looks like nothing happened.
    void showTestsPanel();
    /// The plugins directory in use: what loadPlugins() resolved, or — when
    /// that has not run yet — a fresh LightCpp::Plugin::resolvePluginsDirectory
    /// lookup. The panel list and the enable/disable/uninstall actions all
    /// go through here; each of them rebuilding `<exeDir>/plugins` by hand
    /// was R2-17, and running the raw build-tree exe then listed nothing.
    [[nodiscard]] QString pluginDirectory() const;

    /// One plugin file in the plugins directory — loaded, disabled or
    /// simply unloadable. The plugin panel shows all three.
    struct PluginCandidate {
        QString relPath;      // relative to the plugins directory
        QString absolutePath;
        QString fileName;
        bool lua = false;
        bool loaded = false;
        bool disabled = false;
    };
    /// Scan the plugins directory for C++ dlls and Lua scripts and mark
    /// each one's state against the loaded set and the disable list.
    [[nodiscard]] QList<PluginCandidate> pluginCandidates() const;
    /// Write the disabled / pending-delete plugin lists into the base
    /// layer's preferences.json ("plugins" key), leaving every other
    /// document field untouched.
    bool persistPluginLists(const QStringList& disabled,
                            const QStringList& pendingDeletes,
                            const QStringList& permissionGrants);
    /// Disable / enable / uninstall one plugin by plugins-directory-relative
    /// path. Lua plugins apply immediately (hot unload / load); C++ plugins
    /// mark the change and need a restart, uninstalling a loaded dll
    /// defers the file deletion to the next start (the file is locked).
    void onPluginDisable(const QString& relPath);
    void onPluginEnable(const QString& relPath);
    void onPluginUninstall(const QString& relPath);
    /// Restart the IDE: spawn a fresh instance and close this one. The
    /// closeEvent save prompts still run — a cancelled close leaves the
    /// current instance alive and drops the restart as well.
    void onRestartIde();
    /// Drop the Plugins-menu commands that belong to one Lua plugin
    /// (object names "pluginCommand.<plugin>.<id>"). Hot unloading removes
    /// the script, so its commands must not linger until a restart.
    void removePluginCommands(const QString& pluginName) override;
    /// The plugins-directory-relative paths of the disabled plugins plus
    /// the files still waiting to be deleted, as read by settings_.
    [[nodiscard]] LightCpp::Settings::Preferences pluginPrefsSnapshot() const;

    // --- side bar (the vertical Explorer / Git / Plugins activity bar) ------
    /// The Git tab: an Open Folder prompt, a Create Repository prompt, or the
    /// repository view (branch, commit box, staged/unstaged changes).
    QWidget* createGitPanel();
    /// Choose the page that matches the current folder and repository state.
    void updateGitPanelState();
    /// Fill the repository page from a fresh `git status`.
    void updateGitPanel(const LightCpp::Project::GitStatusSummary& summary);
    /// Rebuild the staged/unstaged tree from `summary`.
    void rebuildGitChangesTree(
        const LightCpp::Project::GitStatusSummary& summary);
    void stageGitPath(const QString& path, bool stage);
    void discardGitPath(const QString& path, bool untracked);
    void showGitDiffForPath(const QString& path, bool staged);
    /// The wizard behind the Create Repository button: initialise this folder
    /// or clone a remote into a chosen target.
    void onGitCreateRepository();
    void onGitCommitFromPanel();
    void onGitChangesContextMenu(const QPoint& pos);
    void onGitChangesItemActivated(QTreeWidgetItem* item, int column);
    void updateGitCommitButton();
    /// The Plugins tab: a list of every loaded plugin, one row per plugin
    /// with publisher / version / kind (C++ / Lua) tag chips.
    QWidget* createPluginPanel();
    /// Rebuild the plugin list from pluginManager_->loaded().
    void refreshPluginPanel();

    // --- plugin-supplied shell extensions -----------------------------------
    /// Mount every extension point the loaded plugins contribute: start page,
    /// side panels, menus, the editor-top bar, menu-bar buttons and status-bar
    /// widgets. Runs once, after the plugins have loaded and before the start
    /// page is shown.
    void installPluginUiExtensions();
    /// Show the install-time warning for every plugin that asks for direct
    /// access to external files or programs and has not been approved yet.
    /// Plugins the user declines are added to the returned disable list before
    /// the loader sees them; approvals are persisted. Runs from loadPlugins(),
    /// before any plugin code is initialised.
    [[nodiscard]] QStringList reviewPluginPermissions(
        const QStringList& disabled);
    /// Ask the user to save every modified buffer before a Git commit.
    /// Returns true when the commit may proceed: either nothing was modified,
    /// everything was saved, or the user chose to commit anyway. Returns false
    /// on Cancel or a failed save.
    [[nodiscard]] bool ensureSavedBeforeCommit();
    /// Open the "Create Project" wizard: one row per template a loaded
    /// ProjectCreator offers, a name and a directory, then the creator writes
    /// the project and the host opens its descriptor.
    void onNewProject();
    /// Rebuild the window title as "<file or project> - LightC++ IDE".
    void updateWindowTitle();
    void paintEvent(QPaintEvent* event) override;

    /// Wrap the host's file dialogs through the highest-priority active
    /// FileDialogProvider. Each returns what QFileDialog would.
    [[nodiscard]] QStringList chooseOpenFiles(const QString& title,
                                              const QString& filter);
    [[nodiscard]] QString chooseSaveFile(const QString& title,
                                         const QString& suggestedPath,
                                         const QString& filter);
    [[nodiscard]] QString chooseDirectory(const QString& title,
                                          const QString& startDirectory);
    /// "Source Files (…)" built from the loaded highlighters, so the core
    /// names no language's extension itself. Empty when no plugin answers.
    [[nodiscard]] QString sourceFileFilter() const;

    /// True once installPluginUiExtensions() has run.
    bool uiExtensionsInstalled_ = false;
};
