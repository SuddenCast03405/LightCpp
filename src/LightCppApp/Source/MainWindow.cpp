// MainWindow — IDE shell implementation.

#include "LightCpp/App/ProjectScaffolding.hpp"
#include "LightCpp/App/ProjectWizard.hpp"
#include "LightCpp/App/AboutInfo.hpp"
#include "LightCpp/App/AttachDialog.hpp"
#include "LightCpp/App/DebugLogWindow.hpp"
#include "LightCpp/App/AnalysisPanel.hpp"
#include "LightCpp/App/CommandPalette.hpp"
#include "LightCpp/App/Debug/DebugBreakpoints.hpp"
#include "LightCpp/App/Debug/DebuggerSettings.hpp"
#include "LightCpp/App/Debug/DebugViewsModel.hpp"
#include "LightCpp/App/DebugViewsPanel.hpp"
#include "LightCpp/App/MarkdownPreviewDialog.hpp"
#include "LightCpp/App/NotificationCenter.hpp"
#include "LightCpp/App/TerminalWidget.hpp"
#include "LightCpp/App/TestExplorerPanel.hpp"
#include "LightCpp/App/MainWindow.hpp"
#include "LightCpp/App/BatchFormatter.hpp"
#include "LightCpp/App/CodeEditor.hpp"
#include "LightCpp/App/CodeFormatter.hpp"
#include "LightCpp/App/CompileCommandDialog.hpp"
#include "LightCpp/App/CompileDatabase.hpp"
#include "LightCpp/App/CompileDatabaseWatch.hpp"
#include "LightCpp/App/ConsoleDecoder.hpp"
#include "LightCpp/App/DefaultSettings.hpp"
#include "LightCpp/App/FileExplorer.hpp"
#include "LightCpp/App/ProjectManager.hpp"
#include "LightCpp/App/WindowTitle.hpp"
#include "LightCpp/Workbench/BuildOptions.hpp"
#include <QPaintEvent>
#include <QPainter>
#include "LightCpp/Plugin/IdeUiExtension.hpp"
#include "LightCpp/Plugin/TitleBarContent.hpp"
#include "LightCpp/App/FindBar.hpp"
#include "LightCpp/App/GitBranchDialog.hpp"
#include "LightCpp/App/GitClient.hpp"
#include "LightCpp/App/GitHistoryDialog.hpp"
#include "LightCpp/App/GitInitWizard.hpp"
#include "LightCpp/App/OutputPanel.hpp"
#include "LightCpp/App/LspLocationsDialog.hpp"
#include "LightCpp/App/ProjectSearchDialog.hpp"
#include "LightCpp/App/LanguageServerClient.hpp"
#include "LightCpp/App/LibClangCompleter.hpp"
#include "LightCpp/App/MsvcToolchain.hpp"
#include "LightCpp/App/ProjectFileFilters.hpp"
#include "LightCpp/App/SettingsDialog.hpp"
#include "LightCpp/App/StartupPage.hpp"
#include "LightCpp/App/TabTitles.hpp"
#include "LightCpp/App/TerminalLaunch.hpp"
#include "LightCpp/App/TextColumns.hpp"
#include "LightCpp/App/Theme.hpp"
#include "LightCpp/App/Translation.hpp"
#include "LightCpp/App/ToolchainPaths.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/PluginManifest.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginPaths.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/PluginStorage.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include "LightCpp/Text/Converter.hpp"
#include "LightCpp/Text/Encoding.hpp"
#include "LightCpp/Text/TextFile.hpp"

#include "LightCpp/Settings/SettingsJson.hpp"

#include "LightCpp/Lua/LuaPluginHost.hpp"

#include "LightCpp/Project/FolderContents.hpp"
#include "LightCpp/Project/GitRepository.hpp"

#include <algorithm>
#include <functional>


#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QMimeData>
#include <QDir>
#include <QDirIterator>
#include <QDateTime>
#include <QThread>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QEvent>
#include <QLibrary>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QMenu>
#include <QPalette>
#include <QUrl>
#include <QInputDialog>
#include <QLabel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMetaType>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QPair>
#include <QPlainTextEdit>
#include <QProcess>
#include <QLayout>
#include <QScrollArea>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTreeWidgetItem>
#include <QProcessEnvironment>
#include <QProgressBar>
#include <QRadioButton>
#include <QSaveFile>
#include <QAbstractButton>
#include <QSettings>
#include <QSet>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextCursor>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QShortcut>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Required so QVariant can carry a TextEncoding in QComboBox item data.
Q_DECLARE_METATYPE(LightCpp::Text::TextEncoding)

namespace {

// The tool paths live in ToolchainPaths.hpp so the compiler, the language
// server and the formatter cannot disagree about where the toolchain is. They
// are fallbacks — a kit or a setting names the tools first — and every answer
// is a path that exists, so "empty" stays an honest "not found" here.
namespace ToolchainPaths = LightCpp::App::ToolchainPaths;

// The Build page's compiler options, as the workbench struct that knows how to
// spell them for a compiler and for a CMake configure step.
LightCpp::Workbench::Build::CompileOptions compileOptionsFrom(
    const LightCpp::Settings::BuildService& build)
{
    LightCpp::Workbench::Build::CompileOptions options;
    options.defines = build.defines;
    options.includePaths = build.includePaths;
    options.libraries = build.libraries;
    options.libraryPaths = build.libraryPaths;
    options.flags = build.compileFlags;
    return options;
}

/// Puts `dir` in front of the child's PATH. Empty means the toolchain was not
/// found: an empty element on PATH is not "nothing", Windows reads it as the
/// current directory, so the variable is left alone instead.
void prependToPath(QProcessEnvironment& env, const QString& dir)
{
    const QString existing = env.value(QStringLiteral("PATH"));
    if (dir.isEmpty()) {
        return;
    }
    env.insert(QStringLiteral("PATH"),
               dir + QDir::listSeparator() + existing);
}

/// What to tell the user when clang-format cannot be found. Named once
/// because two commands report it (Format Document, Format Folder) and each
/// had its own copy of the sentence — including the part that printed the
/// build toolchain's directory, which used to be a compiled-in path and could
/// name a directory that does not exist on this machine.
QString missingFormatterMessage()
{
    // The IDE no longer knows which tool formats C++: that is clang-core's
    // answer. So the message names the missing capability, not a path the IDE
    // guessed. A user who has clang-format installed but disabled the plugin
    // gets a message that points at the actual cause.
    return QCoreApplication::translate(
        "MainWindow",
        "No C/C++ formatter is available. Install the Clang Core plugin and "
        "make sure clang-format is on PATH.");
}

/// The path a formatter is looked up for when the buffer has no file name.
/// "Probe" because it is never opened: formatterFor() routes by file pattern,
/// and every C/C++ name resolves to the same provider. It is also what Format
/// Folder and Format Project use, both of which stay C/C++ only.
const QString kCppFormatterProbe = QStringLiteral("x.cpp");

/// The path that chooses a formatter for `editor`.
QString formatterProbePath(const CodeEditor* editor)
{
    if (editor != nullptr && !editor->filePath().isEmpty()) {
        return editor->filePath();
    }
    return kCppFormatterProbe;
}

/// What to tell the user when Format Document has no tool for the buffer.
/// A language plugin names its own language, because the sentence that fits
/// clang-format ("install the Clang Core plugin") says nothing useful about
/// gofmt or prettier.
QString formatterUnavailableMessage(
    const QString& filePath,
    const LightCpp::Plugin::DocumentFormatter* provider)
{
    if (provider != nullptr
        && provider->languageId() != QLatin1String("cpp")) {
        return QCoreApplication::translate(
                   "MainWindow",
                   "No %1 formatter is available. Install the tool it runs and "
                   "make sure it is on PATH, or set its path on that "
                   "language's settings page.")
            .arg(provider->languageId());
    }
    if (!filePath.isEmpty() && provider == nullptr) {
        return QCoreApplication::translate(
            "MainWindow",
            "No formatter plugin claims this file. Install the language plugin "
            "that provides one, or format the file with its own tool.");
    }
    return missingFormatterMessage();
}

/// How long the editor stays idle before the new text is pushed to the
/// language server (ms). 300ms keeps up with fast typing without spamming
/// clangd on every keystroke.
constexpr int kLintDebounceMs = 300;

/// How long a single child process may hold up a window close (ms). The four
/// processes are killed at once, so this is the whole sweep's budget, not a
/// per-process cost that adds up (see App::stopProcesses).
constexpr int kChildProcessShutdownMs = 2000;

/// Width of the left activity rail + page. The rail itself is 34 px, so 320
/// leaves ~286 px for the page: enough for project file names, the Tests
/// controls and the Debug buttons without dragging the splitter first. The
/// minimum keeps that content readable if the user narrows it.
constexpr int kSidePanelDefaultWidth = 320;
constexpr int kSidePanelMinimumWidth = 260;

/// Read a config document through a scope of its own.
///
/// The handle has to be gone before the replacement is written:
/// SettingsStore::writeDocument() commits a QSaveFile, which lands the new
/// contents by renaming over the target, and on Windows Qt opens files without
/// FILE_SHARE_DELETE — so a reader that is still open makes the commit fail.
/// Both callers below ignore the returned bool, which made that failure
/// invisible in exactly the worst way: a plugin disabled in the UI was never
/// remembered (the panel went on showing it as enabled) and the recent-files
/// list never survived a restart. Keeping the read in here means there is no
/// handle in the caller's scope to forget about.
QByteArray readDocumentBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

/// Path of the Tests panel's own state document, next to session.json and
/// preferences.json rather than in a QSettings file somewhere else.
QString testSetupPath()
{
    return QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
        .filePath(QStringLiteral("tests.json"));
}

/// The Tests panel's last-used framework / executable / timeout. A missing or
/// broken file is not an error: the panel just opens on its defaults, which
/// is exactly what a first launch should look like.
QJsonObject readTestSetup()
{
    const QJsonDocument doc =
        QJsonDocument::fromJson(readDocumentBytes(testSetupPath()));
    return doc.isObject() ? doc.object() : QJsonObject{};
}

void writeTestSetup(const QJsonObject& setup)
{
    const QString path = testSetupPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    // The config directory is swept for *.json on every load and every
    // document must say what it is, so the panel's state carries a type
    // like session.json and preferences.json do.
    QJsonObject document = setup;
    document.insert(QStringLiteral("type"), QStringLiteral("tests"));
    LightCpp::Settings::SettingsStore::writeDocument(path,
                                                     QJsonDocument(document));
}

/// All encodings the drop-down offers, in the order they should appear.
/// The first two slots (UTF-8 and the local ANSI code page) are pinned to
/// the top; the rest are alphabetical by display name.
struct ComboEntry {
    QString display;
    LightCpp::Text::TextEncoding encoding;
};

QList<ComboEntry> buildEncodingList()
{
    using namespace LightCpp::Text;
    QList<ComboEntry> list;
    // Slot 0: UTF-8.
    list.append({QString::fromLatin1(toName(TextEncoding::Utf8)),
                 TextEncoding::Utf8});
    // Slot 1: the local ANSI code page, displayed as "ANSI (<name>)" —
    // except when the host's ANSI page *is* UTF-8 (the usual UTF-8 locale on
    // Linux/macOS, and Windows with the UTF-8 system setting). Showing
    // "ANSI (UTF-8)" next to the plain "UTF-8" entry was two rows for one
    // encoding and a misleading name for it (F8), so in that case the slot
    // is skipped.
    const TextEncoding localAnsi = localAnsiEncoding();
    const bool hasLocalAnsiSlot = localAnsi != TextEncoding::Utf8;
    if (hasLocalAnsiSlot) {
        list.append({localAnsiDisplayName(), localAnsi});
    }

    // Remaining encodings, sorted alphabetically by canonical name.
    const QList<TextEncoding> rest = {
        TextEncoding::Utf16Le, TextEncoding::Utf16Be,
        TextEncoding::Utf32Le, TextEncoding::Utf32Be,
        TextEncoding::Gb18030, TextEncoding::Gbk, TextEncoding::Big5,
        TextEncoding::ShiftJis, TextEncoding::EucKr,
        TextEncoding::Windows1252, TextEncoding::Latin1,
    };
    QList<ComboEntry> tail;
    for (const TextEncoding e : rest) {
        // Skip the local ANSI encoding if it already occupies slot 1.
        if (hasLocalAnsiSlot && e == localAnsi) continue;
        tail.append({QString::fromLatin1(toName(e)), e});
    }
    std::sort(tail.begin(), tail.end(),
              [](const ComboEntry& a, const ComboEntry& b) {
                  return a.display.compare(b.display, Qt::CaseInsensitive) < 0;
              });
    list.append(tail);
    return list;
}

QString nativePath(const QString& path)
{
    return QDir::toNativeSeparators(path);
}

}  // namespace

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , settings_(std::make_unique<LightCpp::Settings::SettingsStore>())
    , tabWidget_(new QTabWidget(this))
    , fileExplorer_(new FileExplorer(this))
    , projectManager_(new ProjectManager(this))
    , outputPanel_(new OutputPanel(this))
    , debugView_(new LightCpp::App::DebugView(this))
    , testExplorer_(new LightCpp::App::TestExplorer(this))
    , testController_(new LightCpp::App::TestController(this))
    , encodingCombo_(new QComboBox(this))
    , fileTypeCombo_(new QComboBox(this))
    , statusCursor_(new QLabel(this))
    , statusFile_(new QLabel(this))
    , statusGit_(new QLabel(this))
    , lsp_(new LightCpp::App::LanguageServerClient(
          QDir(QDir::currentPath()).absolutePath(), this))
    , lintDebounceTimer_(new QTimer(this))
{
    setWindowTitle(QStringLiteral("LightC++ IDE"));
    setWindowIcon(QIcon::fromTheme(QStringLiteral("accessories-text-editor")));
    // Files dragged from the desktop, an Explorer window or the IDE's own
    // Explorer panel are opened as editor tabs (see dropEvent()).
    setAcceptDrops(true);

    // --- central widget: nested splitters ---------------------------------
    // The explorer and the output panel used to be QDockWidgets, which could
    // be dragged out into separate floating windows. They are plain widgets
    // now, arranged so the shell is a single fixed layout:
    //   +--------------+------------+
    //   | Side | Expl. | Editors    |   <- horizontal splitter; the side
    //   | tabs |       |            |      bar is a vertical tab widget
    //   +--------------+------------+      (Explorer/Git/Plugins)
    //   | Output                    |   <- vertical splitter
    //   +---------------------------+
    tabWidget_->setTabsClosable(true);
    tabWidget_->setMovable(true);
    tabWidget_->setDocumentMode(true);

    // The left-most activity bar, VSCode style: a narrow icon column and one
    // page per entry. A west-facing QTabWidget used to spell each title
    // vertically, which cost ~100 px before any content was shown; the rail
    // keeps the page width and puts the full label in the tooltip.
    sideTabs_ = new IconRail(this);
    sideTabs_->setObjectName(QStringLiteral("sideTabs"));
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("inode-directory")),
                       tr("Explorer"), fileExplorer_);
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("folder")),
                       tr("Project"), projectManager_);
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("vcs-normal")),
                       tr("Git"), createGitPanel());
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("debug-run")),
                       tr("Debug"), debugView_);
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("checkmark")),
                       tr("Tests"), testExplorer_);
    outlinePanel_ = createOutlinePanel();
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("format-indent-more")),
                       tr("Outline"), outlinePanel_);
    pluginPanel_ = createPluginPanel();
    sideTabs_->addPage(QIcon::fromTheme(QStringLiteral("preferences-plugin")),
                       tr("Plugins"), pluginPanel_);

    surfaceCompositor_ = new LightCpp::App::SurfaceCompositor(this);
    surfaceCompositor_->setPluginManager(pluginManager_);

    mainSplitter_ = new QSplitter(Qt::Horizontal, this);
    mainSplitter_->setObjectName(QStringLiteral("mainSplitter"));
    mainSplitter_->setChildrenCollapsible(false);  // panels can't be dragged shut

    // The editor area wraps the tab pages plus the find/replace bar, so the
    // bar can slide in under the tabs without moving the splitters.
    auto* editorArea = new QWidget(this);
    auto* editorLayout = new QVBoxLayout(editorArea);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(0);
    // Plugins that need a strip attached to the editor (menus, submit
    // buttons, their own status line) fill this container. It sits directly
    // above the tab bar with no margins so the strip reads as part of the
    // editor, not as another side panel.
    editorTopBarArea_ = new QWidget(editorArea);
    editorTopBarArea_->setObjectName(QStringLiteral("pluginEditorTopBarArea"));
    auto* editorTopBarLayout = new QVBoxLayout(editorTopBarArea_);
    editorTopBarLayout->setContentsMargins(0, 0, 0, 0);
    editorTopBarLayout->setSpacing(0);
    editorTopBarArea_->hide();
    editorLayout->addWidget(editorTopBarArea_);
    editorLayout->addWidget(tabWidget_);
    // Breadcrumb bar (hidden until an outline answer provides scopes).
    breadcrumbBar_ = new QWidget(editorArea);
    breadcrumbBar_->setObjectName(QStringLiteral("breadcrumbBar"));
    breadcrumbLayout_ = new QHBoxLayout(breadcrumbBar_);
    breadcrumbLayout_->setContentsMargins(6, 1, 6, 1);
    breadcrumbLayout_->setSpacing(0);
    breadcrumbLayout_->addStretch(1);
    breadcrumbBar_->hide();
    editorLayout->addWidget(breadcrumbBar_);
    findBar_ = new FindBar(editorArea);
    editorLayout->addWidget(findBar_);

    mainSplitter_->addWidget(sideTabs_);
    mainSplitter_->addWidget(editorArea);
    mainSplitter_->setStretchFactor(0, 0);
    mainSplitter_->setStretchFactor(1, 1);
    mainSplitter_->setSizes({kSidePanelDefaultWidth, 1280 - kSidePanelDefaultWidth});

    outerSplitter_ = new QSplitter(Qt::Vertical, this);
    outerSplitter_->setObjectName(QStringLiteral("outerSplitter"));
    outerSplitter_->setChildrenCollapsible(false);
    outerSplitter_->addWidget(mainSplitter_);
    outerSplitter_->addWidget(outputPanel_);
    outerSplitter_->setStretchFactor(0, 1);
    outerSplitter_->setStretchFactor(1, 0);
    outerSplitter_->setSizes({600, 190});

    fileExplorer_->setMinimumWidth(200);
    // Both dimensions on purpose: QSplitter derives its clamp from
    // qSmartMinSize(), which only honours minimumSize when width *and*
    // height are set — a width-only minimum leaves a page's size hint
    // (e.g. a wide debug table) to inflate the sidebar past the default.
    // 260 px leaves ~226 px for the page once the 34 px rail is removed:
    // below that the Plugins card's Disable/Uninstall buttons clip, the
    // Debug toolbar's buttons truncate to "consol…" and the Variables/Watch
    // Value column disappears (F6). The default 320 px keeps another ~60 px
    // of comfortable room on top.
    sideTabs_->setMinimumSize(kSidePanelMinimumWidth, 120);
    outputPanel_->setMinimumHeight(80);

    setCentralWidget(outerSplitter_);

    createActions();
    createMenuBar();
    createToolBar();
    createStatusBar();
    applySurfaceVisuals();

    // --- syntax check wiring ---
    lintDebounceTimer_->setSingleShot(true);
    lintDebounceTimer_->setInterval(kLintDebounceMs);
    connect(lintDebounceTimer_, &QTimer::timeout,
            this, &MainWindow::onLintTimerTimeout);
    // Auto-save ticks only when the setting turns it on (applyPreferences).
    autoSaveTimer_ = new QTimer(this);
    autoSaveTimer_->setInterval(30 * 1000);
    connect(autoSaveTimer_, &QTimer::timeout,
            this, &MainWindow::onAutoSaveTimeout);
    // External file changes: unmodified buffers reload, modified ones get a
    // note instead of losing the user's edits.
    fileWatcher_ = new QFileSystemWatcher(this);
    connect(fileWatcher_, &QFileSystemWatcher::fileChanged,
            this, &MainWindow::onWatchedFileChanged);
    // The server's own log (stderr + window/logMessage) goes to its own
    // channel, so it never drowns out compiler output. The channel follows
    // the configured backend: Clangd Output, ccls Output or libclang Output.
    connect(lsp_, &LightCpp::App::LanguageServerClient::serverLog, this,
            [this](const QString& text) { appendServerProcessLog(text); });
    // A request the server answered with an error (R2-22). The empty answer
    // has already been delivered, so the UI is not stuck — but "nothing found"
    // and "the request failed" used to print the same thing, and only this
    // signal can tell the user which one happened.
    connect(lsp_, &LightCpp::App::LanguageServerClient::requestFailed, this,
            [this](const QString& text) {
        appendServerProcessLog(text);
        statusBar()->showMessage(text, 6000);
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::serverStarted, this,
            [this] {
        appendServerProcessLog(tr("language server started"));
        lastLanguageServerError_.clear();
        updateEditActions();
        // A fresh server process has no documents open, so the host's record
        // of them starts empty too. Re-open only the tabs that belong to the
        // current project: a tab carrying the previous project's file must
        // not be pushed back into the session that was just re-rooted for
        // the new one (G11).
        lspOpenDocuments_.clear();
        // Use lintPath so unsaved (untitled) buffers get their virtual path
        // pushed too.
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                const QString lintPath = ed->lintPath();
                if (usesLanguageServer(lintPath)) {
                    lsp_->openDocument(lintPath, languageIdForFile(lintPath),
                                       ed->toPlainText());
                    lspOpenDocuments_.insert(lintPath);
                }
            }
        }
        requestOutline();  // the active tab gets its outline right away
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::diagnosticsReady,
            this, [this](const QString& filePath,
                         const QList<LightCpp::App::LspDiagnostic>& diags) {
        // languageService.clangd.diagnostics: the server still pushes, the
        // IDE just does not show what it does not want to see.
        if (!clangdDiagnosticsEnabled_) {
            return;
        }
        int errors = 0, warnings = 0;
        for (const auto& d : diags) {
            if (d.severity == 1) ++errors;
            else if (d.severity == 2) ++warnings;
        }
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                if (QFileInfo(ed->lintPath()).absoluteFilePath()
                        == QFileInfo(filePath).absoluteFilePath()) {
                    // Record the fresh LSP list first (the store stays
                    // LSP-only), then re-apply the merge so compiler markers
                    // survive a clangd push instead of being wiped by it.
                    const QString key = ed->lintPath();
                    if (diags.isEmpty()) {
                        diagnosticsByFile_.remove(key);
                    } else {
                        diagnosticsByFile_.insert(key, diags);
                    }
                    ed->setDiagnostics(diags);
                    applyCompilerDiagnosticsToEditors();
                    break;
                }
            }
        }
        // Throttle output: print only when the error/warning counts change.
        // clangd pushes fresh diagnostics after every keystroke, so
        // printing on every push floods the panel and slows the UI loop.
        static QHash<QString, QPair<int, int>> lastCounts;
        const QString key = QFileInfo(filePath).absoluteFilePath();
        const auto prev = lastCounts.value(key, qMakePair(-1, -1));
        if (prev.first != errors || prev.second != warnings) {
            lastCounts.insert(key, qMakePair(errors, warnings));
            appendLanguageServerLog(
                tr("%1: %2 error(s), %3 warning(s)")
                    .arg(QFileInfo(filePath).fileName())
                    .arg(errors).arg(warnings));
        }
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::completionReady,
            this, [this](int requestId, const QString& filePath,
                         const QList<LightCpp::App::LspCompletionItem>& items) {
        Q_UNUSED(filePath)
        // Ignore outdated responses: only the most recent request reflects
        // the user's current prefix. An older response (which may be empty,
        // e.g. one fired right before a trigger char) must neither replace
        // nor dismiss the popup a newer response just filled.
        if (requestId != latestCompletionId_) {
            pendingCompletions_.remove(requestId);
            return;
        }
        const auto it = pendingCompletions_.find(requestId);
        if (it == pendingCompletions_.end()) {
            return;
        }
        // QPointer auto-nulls when the editor (tab) was destroyed while
        // the request was in flight — drop the response in that case.
        if (CodeEditor* ed = it.value()) {
            if (items.isEmpty() && scheduleCompletionRetry()) {
                // The backend answered "nothing", which after a crash or a
                // restart is more often "not ready yet" than "no symbols".
                // A retry was scheduled — do not dismiss a popup for it.
                pendingCompletions_.erase(it);
                return;
            }
            ed->presentPopup(items);
        }
        pendingCompletions_.erase(it);
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::definitionReady,
            this, [this](int requestId, const QString& filePath,
                         const LightCpp::App::LspLocation& location) {
        Q_UNUSED(filePath)
        // Only the newest request may move the caret (see latestDefinitionId_).
        if (requestId != latestDefinitionId_) {
            pendingDefinitions_.remove(requestId);
            return;
        }
        pendingDefinitions_.remove(requestId);
        if (!location.isValid()) {
            // Common and expected: the click landed on whitespace, a keyword
            // or a local. Say so instead of looking like nothing happened.
            appendLanguageServerLog(
                tr("No definition found at that position."));
            return;
        }
        jumpToLocation(location.filePath, location.line, location.column);
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::locationsReady,
            this, [this](int requestId, const QString& filePath,
                         const QList<LightCpp::App::LspLocation>& locations) {
        Q_UNUSED(filePath)
        if (!navigationKinds_.contains(requestId)) {
            return;
        }
        const int kind = navigationKinds_.take(requestId);
        // Only the newest navigation request may move anything (same rule
        // as latestDefinitionId_).
        if (requestId != latestLocationRequestId_) {
            return;
        }
        if (locations.isEmpty()) {
            appendLanguageServerLog(
                tr("Nothing found at that position."));
            return;
        }
        // A single declaration/implementation target jumps right away;
        // references (or several targets) get the result list.
        if (kind != 2 && locations.size() == 1) {
            jumpToLocation(locations.first().filePath,
                           locations.first().line,
                           locations.first().column);
            return;
        }
        const QString title =
            kind == 0 ? tr("Go to Declaration")
                      : kind == 1 ? tr("Go to Implementation")
                                  : tr("Find References");
        auto* dialog = new LspLocationsDialog(title, locations, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &LspLocationsDialog::locationActivated,
                this, [this](const QString& path, int line1based) {
            if (openFileInTab(path) != nullptr) {
                // Dialog lines are 1-based; gotoLine() is 0-based.
                gotoLine(line1based - 1);
                if (CodeEditor* ed = currentEditor()) {
                    ed->setFocus();
                }
            }
        });
        dialog->show();
        dialog->raise();
        dialog->activateWindow();
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::signatureHelpReady,
            this, [this](int requestId,
                         const LightCpp::App::LspSignatureHelp& help) {
        if (requestId != latestSignatureHelpId_) {
            return;  // stale: the caret has moved on
        }
        showSignatureHelp(help);
    });
    connect(lsp_,
            &LightCpp::App::LanguageServerClient::documentSymbolsReady,
            this, [this](int requestId, const QString& filePath,
                         const QList<LightCpp::App::LspSymbol>& symbols) {
        if (requestId != latestOutlineRequestId_) {
            return;  // a newer request is already in flight
        }
        applyOutlineSymbols(filePath, symbols);
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::renameReady,
            this, [this](int requestId,
                         const QList<LightCpp::App::LspTextEdit>& edits) {
        if (requestId != latestRenameRequestId_) {
            return;
        }
        if (edits.isEmpty()) {
            // The server refused (or found nothing) — say so instead of
            // leaving the user wondering whether the keystroke registered.
            statusBar()->showMessage(
                tr("Rename: the server cannot rename this symbol here"),
                5000);
            return;
        }
        int skipped = 0;
        const int applied = applyWorkspaceEdits(edits, &skipped);
        statusBar()->showMessage(
            applied > 0
                ? tr("Renamed: %1 edit(s) applied").arg(applied)
                : tr("Rename: no matching open document to edit"),
            5000);
        if (skipped > 0) {
            outputPanel_->appendProgramOutput(tr(
                "Rename skipped %1 file(s) that are not open in a tab")
                .arg(skipped));
        }
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::codeActionsReady,
            this, [this](int requestId,
                         const QList<LightCpp::App::LspCodeAction>& actions) {
        if (requestId != latestCodeActionRequestId_ || actions.isEmpty()) {
            return;
        }
        pendingCodeActions_ = actions;
        CodeEditor* ed = currentEditor();
        if (ed == nullptr) {
            return;
        }
        // Command-only actions (clangd's applyFix) cannot run: this client
        // does not execute server commands. Showing them would produce menu
        // entries that do nothing, so they are filtered out — with a hint
        // when that leaves the menu empty.
        int commandOnly = 0;
        for (const auto& action : actions) {
            if (action.edits.isEmpty()) {
                ++commandOnly;
            }
        }
        if (commandOnly == actions.size()) {
            statusBar()->showMessage(
                tr("Quick fix: the server only offered command-based fixes, "
                   "which are not supported"),
                5000);
            return;
        }
        auto* menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (int i = 0; i < actions.size(); ++i) {
            if (actions[i].edits.isEmpty()) {
                continue;  // command-only — not executable here
            }
            QAction* fixAction = menu->addAction(actions[i].title);
            connect(fixAction, &QAction::triggered, this, [this, i] {
                if (i >= pendingCodeActions_.size()) {
                    return;
                }
                int skipped = 0;
                const int applied = applyWorkspaceEdits(
                    pendingCodeActions_[i].edits, &skipped);
                statusBar()->showMessage(
                    applied > 0
                        ? tr("Quick fix: %1 edit(s) applied").arg(applied)
                        : tr("Quick fix: nothing to apply"),
                    5000);
                if (skipped > 0) {
                    outputPanel_->appendProgramOutput(tr(
                        "Quick fix skipped %1 file(s) that are not open")
                        .arg(skipped));
                }
            });
        }
        menu->popup(ed->viewport()->mapToGlobal(
            ed->cursorRect().bottomLeft()));
    });
    connect(lsp_, &LightCpp::App::LanguageServerClient::formattingReady, this,
            &MainWindow::onLspFormattingReady);
    connect(lsp_, &LightCpp::App::LanguageServerClient::serverFailed,
            this, [this](const QString& message) {
        const bool repeated = message == lastLanguageServerError_;
        lastLanguageServerError_ = message;
        if (!repeated) {
            appendServerProcessLog(
                tr("language server error: %1").arg(message));
            // Surface the reason instead of leaving the user with a silent pane.
            outputPanel_->showChannel(serverProcessLogChannel());
        }
        // Deliberately does NOT clear the Syntax Check toggle (R2-23). The
        // toggle is the user's wish and the engine follows it, not the other
        // way round: unchecking here ran stop(), which wiped every diagnostic
        // marker and both Problems trees, and then the retry below brought the
        // server back up anyway — leaving the menu claiming "off" while clangd
        // was alive and answering. Nothing in the UI could ever correct that,
        // because only the menu is *supposed* to drive the server, so the two
        // stayed inconsistent for the rest of the session. A failure here is
        // usually transient (a restart, a killed process) and the restart
        // republishes diagnostics on its own; when it is not, the error line
        // above and the status bar say so while the setting still means what
        // the user set it to.
        if (completionBackend_ == QStringLiteral("libclang")) {
            return;
        }
        // A completion was on its way: burn one retry attempt on bringing
        // the server back up. Bounded by preferences.completion.retryCount —
        // and only when syntax check is still switched on, since a restart
        // now has to be what the user asked for.
        if (actSyntaxCheck_ != nullptr && actSyntaxCheck_->isChecked()) {
            scheduleCompletionRetry();
        }
    });

    // --- libclang (in-process completion engine) ---
    libClang_ = new LightCpp::App::LibClangCompleter(this);
    connect(libClang_, &LightCpp::App::LibClangCompleter::logMessage, this,
            [this](const QString& message) {
                // libclang's own chatter always belongs in the libclang pane,
                // whatever backend happens to be selected.
                appendLibClangLog(message);
            });
    connect(libClang_, &LightCpp::App::LibClangCompleter::completed, this,
            &MainWindow::onLibClangCompleted);

    // --- debugger session ---
    debugger_ = new LightCpp::App::DebuggerController(this);
    connect(debugger_, &LightCpp::App::DebuggerController::logLine,
            outputPanel_, &OutputPanel::appendDebugOutput);
    // The console window gets the raw records (rawLine), not the unwrapped
    // text: its job is to be the complete transcript, and an MI record with
    // its fields is more useful there than the same sentence stripped of
    // them. No other consumer sees rawLine.
    connect(debugger_, &LightCpp::App::DebuggerController::rawLine, this,
            [this](const QString& line) {
                if (debugLogWindow_ != nullptr) {
                    debugLogWindow_->appendLog(line);
                }
            });
    connect(debugger_, &LightCpp::App::DebuggerController::logLine, this,
            [this](const QString& line) {
                // Readable console text — the messages gdb prints as prose
                // ("Breakpoint 1, main () at demo.cpp:20") arrive here.
                if (debugLogWindow_ != nullptr
                    && !line.startsWith(QLatin1Char('~'))) {
                    debugLogWindow_->appendLog(line);
                }
            });
    connect(debugger_, &LightCpp::App::DebuggerController::targetOutput,
            outputPanel_, &OutputPanel::appendDebugOutput);
    connect(debugger_, &LightCpp::App::DebuggerController::started, this, [this] {
        // A new session means a new transcript: the previous run's lines are
        // not evidence about this one.
        if (debugLogWindow_ != nullptr) {
            debugLogWindow_->clearLog();
        }
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        outputPanel_->setDebuggerInputEnabled(true);
        updateRunActionStates();
        if (debugViewsModel_ != nullptr) {
            const auto b = debugger_->backend();
            debugViewsModel_->setBackend(
                b == LightCpp::App::DebuggerController::Backend::Gdb
                    ? LightCpp::App::Debug::Backend::Gdb
                : b == LightCpp::App::DebuggerController::Backend::Lldb
                    ? LightCpp::App::Debug::Backend::Lldb
                : b == LightCpp::App::DebuggerController::Backend::Cdb
                    ? LightCpp::App::Debug::Backend::Cdb
                    : LightCpp::App::Debug::Backend::Unknown);
        }
        if (debugViewsPanel_ != nullptr) {
            debugViewsPanel_->sessionStarted();
        }
    });
    connect(debugger_, &LightCpp::App::DebuggerController::paused,
            this, &MainWindow::onDebugPaused);
    connect(debugger_, &LightCpp::App::DebuggerController::stopped, this, [this] {
        outputPanel_->setDebuggerInputEnabled(false);
        onDebuggerStopped();
        if (debugViewsPanel_ != nullptr) {
            debugViewsPanel_->sessionEnded();
        }
    });

    // Inspection (locals, registers, stack, threads, evaluate) is a Q&A
    // rhythm on top of the same session: the controller keeps asking "where is
    // the target", the inspector asks "what does it look like". The dialect —
    // the commands and the reply shapes — belongs to the debugger plugin; see
    // DebuggerDialect.hpp.
    inspector_ = new LightCpp::App::DebugInspector(this);
    inspector_->setController(debugger_);
    // Every pause refreshes what the debugger can tell about the stop. The
    // answers go to two places on purpose: the tables in the debug view (the
    // same rows rewritten per step) and the Debug channel (a transcript that
    // keeps the history).
    connect(debugger_, &LightCpp::App::DebuggerController::paused, this,
            [this](const QString&, int) {
                if (debugView_ != nullptr) {
                    debugView_->setPaused(true);
                }
                refreshDebugInspection();
                if (debugViewsPanel_ != nullptr) {
                    debugViewsPanel_->sessionStoppedAt(QString(), 0);
                }
            });
    connect(debugger_, &LightCpp::App::DebuggerController::resumed, this, [this] {
        // Running again: Pause comes back, Continue goes away.
        if (debugView_ != nullptr) {
            debugView_->setPaused(false);
            debugView_->setRunning(true);
        }
    });
    connect(inspector_, &LightCpp::App::DebugInspector::localsReady, this,
            [this](const QList<LightCpp::Plugin::DebugValue>& values) {
                QStringList lines;
                lines << tr("--- locals / arguments ---");
                if (values.isEmpty()) {
                    lines << tr("(none in this frame)");
                }
                for (const auto& value : values) {
                    lines << QStringLiteral("  %1 = %2%3")
                                 .arg(value.name, value.value,
                                      value.type.isEmpty()
                                          ? QString()
                                          : QStringLiteral("   [%1]")
                                                .arg(value.type));
                }
                outputPanel_->appendDebugOutput(lines.join(QLatin1Char('\n')));
                if (debugView_ != nullptr) {
                    debugView_->setVariables(values);
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::callStackReady, this,
            [this](const QList<LightCpp::Plugin::DebugFrame>& frames) {
                QStringList lines;
                lines << tr("--- call stack ---");
                for (const auto& frame : frames) {
                    lines << (frame.file.isEmpty()
                                  ? QStringLiteral("  #%1 %2")
                                        .arg(frame.level)
                                        .arg(frame.function)
                                  : QStringLiteral("  #%1 %2  %3:%4")
                                        .arg(frame.level)
                                        .arg(frame.function, frame.file)
                                        .arg(frame.line + 1));
                }
                outputPanel_->appendDebugOutput(lines.join(QLatin1Char('\n')));
                if (debugView_ != nullptr) {
                    debugView_->setCallStack(frames);
                    // The scope line answers "which frame is this table
                    // about" before the user has to read the stack tab.
                    if (!frames.isEmpty()) {
                        const auto& frame = frames.constFirst();
                        debugView_->setScopeLabel(
                            frame.file.isEmpty()
                                ? QStringLiteral("#%1 %2")
                                      .arg(frame.level)
                                      .arg(frame.function)
                                : QStringLiteral("%1()  %2:%3")
                                      .arg(frame.function, frame.file)
                                      .arg(frame.line + 1));
                    }
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::registersReady, this,
            [this](const QList<LightCpp::Plugin::DebugValue>& values) {
                QStringList lines;
                lines << tr("--- registers ---");
                for (const auto& value : values) {
                    lines << QStringLiteral("  %1 = %2").arg(value.name, value.value);
                }
                outputPanel_->appendDebugOutput(lines.join(QLatin1Char('\n')));
                if (debugView_ != nullptr) {
                    debugView_->setRegisters(values);
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::threadsReady, this,
            [this](const QList<LightCpp::Plugin::DebugThread>& threads) {
                QStringList lines;
                lines << tr("--- threads ---");
                for (const auto& thread : threads) {
                    lines << QStringLiteral("  #%1 %2 %3")
                                 .arg(thread.id)
                                 .arg(thread.name, thread.state);
                }
                outputPanel_->appendDebugOutput(lines.join(QLatin1Char('\n')));
                if (debugView_ != nullptr) {
                    debugView_->setThreads(threads);
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::evaluateReady, this,
            [this](const QString& expression,
                   const QList<LightCpp::Plugin::DebugValue>& values) {
                outputPanel_->appendDebugOutput(
                    tr("%1  =>  %2")
                        .arg(expression,
                             values.isEmpty()
                                 ? tr("(no value)")
                                 : values.constFirst().value));
                if (debugView_ != nullptr) {
                    debugView_->setWatchResult(
                        expression, values.isEmpty()
                                        ? tr("(no value)")
                                        : values.constFirst().value);
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::memoryReady, this,
            [this](const QString& address, const QString& dump) {
                outputPanel_->appendDebugOutput(
                    tr("--- memory at %1 ---").arg(address));
                outputPanel_->appendDebugOutput(dump);
                if (debugView_ != nullptr) {
                    debugView_->setMemory(address, dump);
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::disassemblyReady, this,
            [this](const QString& address, const QString& text) {
                outputPanel_->appendDebugOutput(
                    tr("--- disassembly of %1 ---").arg(address));
                outputPanel_->appendDebugOutput(text);
                if (debugView_ != nullptr) {
                    debugView_->setDisassembly(address, text);
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::failed, this,
            [this](const QString& request, const QString& message) {
                outputPanel_->appendDebugOutput(
                    tr("(%1: %2)").arg(request, message));
                if (debugView_ != nullptr) {
                    debugView_->setNotice(tr("%1: %2").arg(request, message));
                }
            });
    connect(inspector_, &LightCpp::App::DebugInspector::progress, this,
            [this](const QString& message) {
                outputPanel_->appendDebugOutput(message);
            });

    // --- the tables drive the questions -----------------------------------
    // Clicking a frame re-reads the locals of *that* frame; double-clicking a
    // variable or a watch row evaluates it. The view never talks to the
    // debugger itself: it names what the user wants and the inspector decides
    // how to ask (which is the plugin's dialect).
    // The strip is a second face of the menu actions, so it triggers the same
    // QAction rather than duplicating their guards here: one place decides
    // what "Pause" means.
    connect(debugView_, &LightCpp::App::DebugView::continueRequested, this,
            [this] {
                if (actDebugContinue_ != nullptr) {
                    actDebugContinue_->trigger();
                }
            });
    connect(debugView_, &LightCpp::App::DebugView::pauseRequested, this,
            [this] {
                if (actDebugPause_ != nullptr) {
                    actDebugPause_->trigger();
                }
            });
    connect(debugView_, &LightCpp::App::DebugView::memoryRequested, this,
            [this](const QString& address) {
                if (inspector_ == nullptr || !inspector_->hasDialect()) {
                    debugView_->setNotice(
                        tr("This debugger's plugin cannot read memory."));
                    return;
                }
                inspector_->requestMemory(address, 128);
            });
    connect(debugView_, &LightCpp::App::DebugView::disassemblyRequested, this,
            [this](const QString& address) {
                if (inspector_ == nullptr || !inspector_->hasDialect()) {
                    debugView_->setNotice(
                        tr("This debugger's plugin cannot disassemble."));
                    return;
                }
                inspector_->requestDisassembly(address);
            });
    connect(debugView_, &LightCpp::App::DebugView::attachRequested, this,
            &MainWindow::onAttachDebugging);
    connect(debugView_, &LightCpp::App::DebugView::logRequested, this,
            &MainWindow::showDebugLogWindow);

    connect(debugView_, &LightCpp::App::DebugView::frameActivated, this,
            [this](int level) {
                if (inspector_ == nullptr) {
                    return;
                }
                inspector_->setCurrentFrame(level);
                inspector_->requestLocals(level);
                if (debugView_ != nullptr) {
                    debugView_->setNotice(QString());
                }
            });
    connect(debugView_, &LightCpp::App::DebugView::watchRequested, this,
            [this](const QString& expression) {
                if (inspector_ == nullptr) {
                    return;
                }
                if (!inspector_->hasDialect()) {
                    debugView_->setWatchResult(
                        expression, tr("(no inspection dialect)"));
                    return;
                }
                inspector_->requestEvaluate(expression);
            });
    connect(debugView_, &LightCpp::App::DebugView::variableActivated, this,
            [this](const QString& name) {
                if (inspector_ != nullptr && inspector_->hasDialect()) {
                    inspector_->requestEvaluate(name);
                }
            });

    // --- test explorer <-> controller -------------------------------------
    // The panel asks, the controller runs, the panel shows. No signal here
    // reaches into the tree directly: everything the user needs to see comes
    // back through discovered()/finished()/logLine(), which is also what
    // makes the panel testable without a framework.
    connect(testExplorer_, &LightCpp::App::TestExplorer::discoverRequested,
            testController_, &LightCpp::App::TestController::discover);
    connect(testExplorer_, &LightCpp::App::TestExplorer::runAllRequested,
            testController_, &LightCpp::App::TestController::runAll);
    connect(testExplorer_, &LightCpp::App::TestExplorer::runCaseRequested,
            testController_, &LightCpp::App::TestController::runCase);
    connect(testExplorer_, &LightCpp::App::TestExplorer::rerunRequested,
            testController_, &LightCpp::App::TestController::rerun);
    connect(testExplorer_, &LightCpp::App::TestExplorer::rerunFailedRequested,
            testController_, &LightCpp::App::TestController::rerunFailed);
    connect(testExplorer_, &LightCpp::App::TestExplorer::stopRequested,
            testController_, &LightCpp::App::TestController::stop);
    connect(testExplorer_, &LightCpp::App::TestExplorer::runOptionsChanged, this,
            [this] { applyTestSetup(); });
    connect(testExplorer_, &LightCpp::App::TestExplorer::setupChanged, this,
            [this] {
                reloadTestPresets();
                applyTestSetup();
                QJsonObject setup;
                setup.insert(QStringLiteral("framework"),
                             testExplorer_->currentFramework());
                setup.insert(QStringLiteral("executable"),
                             testExplorer_->executable());
                setup.insert(QStringLiteral("timeoutMs"),
                             testExplorer_->timeoutMs());
                writeTestSetup(setup);
            });

    connect(testController_, &LightCpp::App::TestController::discoveryStarted,
            this, [this] {
                testExplorer_->clearLog();
                testExplorer_->appendLog(tr("(listing test cases…)"));
            });
    connect(testController_, &LightCpp::App::TestController::runStarted,
            this, [this](const QString& filter) {
                testExplorer_->clearLog();
                testExplorer_->clearOutcomes();
                testExplorer_->appendLog(
                    filter.isEmpty() ? tr("(running every case…)")
                                     : tr("(running %1)").arg(filter));
            });
    connect(testController_, &LightCpp::App::TestController::logLine,
            testExplorer_, &LightCpp::App::TestExplorer::appendLog);
    connect(testController_, &LightCpp::App::TestController::discovered,
            testExplorer_, &LightCpp::App::TestExplorer::setCases);
    connect(testController_, &LightCpp::App::TestController::finished, this,
            [this](const QList<LightCpp::Plugin::TestOutcome>& outcomes,
                   bool timedOut) {
                testExplorer_->setOutcomes(outcomes);
                if (timedOut) {
                    testExplorer_->appendLog(tr("(the run did not finish)"));
                }
            });
    connect(testController_, &LightCpp::App::TestController::modeChanged, this,
            [this](LightCpp::App::TestController::Mode mode) {
                const bool busy = mode != LightCpp::App::TestController::Mode::Idle;
                if (busy) {
                    showTestsPanel();
                }
                testExplorer_->setBusy(busy);
                if (actTestStop_ != nullptr) {
                    actTestStop_->setEnabled(busy);
                }
                if (actTestRunAll_ != nullptr) {
                    actTestRunAll_->setEnabled(!busy);
                }
                if (actTestRunSelected_ != nullptr) {
                    actTestRunSelected_->setEnabled(
                        !busy && !testExplorer_->selectedCase().isEmpty());
                }
            });
    connect(testController_, &LightCpp::App::TestController::error, this,
            [this](const QString& message) {
                testExplorer_->appendLog(QStringLiteral("(%1)").arg(message));
                outputPanel_->appendBuildOutput(message);
            });
    // Double-clicking a failure opens its source line. This is the "jump to
    // the failing test" half of test.failure.jump — the other half is the
    // tree keeping the file:line the adapter printed.
    connect(testExplorer_, &LightCpp::App::TestExplorer::caseActivated, this,
            [this](const QString& file, int line) {
                // gtest prints the path the *compiler* was given, which is
                // relative to the build directory for an out-of-tree build.
                // The run's working directory is where that path is valid;
                // the IDE's own directory is the last resort.
                QString base = testController_->workingDirectory();
                if (base.isEmpty()) {
                    base = QFileInfo(testController_->executable()).absolutePath();
                }
                if (base.isEmpty()) {
                    base = QDir::currentPath();
                }
                const QString path = QFileInfo(file).isAbsolute()
                                         ? file
                                         : QDir(base).filePath(file);
                if (!QFileInfo::exists(path)) {
                    outputPanel_->appendBuildOutput(
                        tr("The failure points at %1, which does not exist.")
                            .arg(QDir::toNativeSeparators(path)));
                    return;
                }
                if (CodeEditor* editor = openFileInTab(path)) {
                    Q_UNUSED(editor);
                    gotoLine(qMax(0, line - 1));
                }
            });


    // --- connections ---
    connect(tabWidget_, &QTabWidget::tabCloseRequested,
            this, &MainWindow::onCloseTab);
    connect(fileExplorer_, &FileExplorer::fileActivated,
            this, &MainWindow::onFileActivated);
    // The Project page's Open Project button and file tree.
    connect(projectManager_, &ProjectManager::openProjectRequested,
            this, &MainWindow::onOpenProject);
    connect(projectManager_, &ProjectManager::fileActivated,
            this, &MainWindow::onFileActivated);
    // The Project page created, renamed or deleted a file: re-collect the
    // project files and rebuild its tree from disk. A rename/delete from
    // this panel must move open tabs the same way the Explorer's do.
    connect(projectManager_, &ProjectManager::projectFilesChanged, this,
            &MainWindow::refreshProjectManager);
    connect(projectManager_, &ProjectManager::entryRenamed, this,
            &MainWindow::onExplorerEntryRenamed);
    connect(projectManager_, &ProjectManager::entryDeleted, this,
            &MainWindow::onExplorerFilesystemChanged);
    // Right-click "Format This Folder" in the Explorer.
    connect(fileExplorer_, &FileExplorer::formatFolderRequested,
            this, &MainWindow::formatFolder);
    // Entries created / renamed / deleted in the Explorer: open tabs and the
    // project page follow the filesystem so a rename never strands an editor
    // on a path that no longer exists.
    connect(fileExplorer_, &FileExplorer::filesystemChanged, this,
            &MainWindow::onExplorerFilesystemChanged);
    connect(fileExplorer_, &FileExplorer::entryRenamed, this,
            &MainWindow::onExplorerEntryRenamed);
    // Clicking a row in the Problems list jumps to the source location.
    connect(outputPanel_, &OutputPanel::problemActivated,
            this, &MainWindow::onProblemActivated);
    // A line typed into the Program Output channel goes to the running
    // program's stdin. The IDE's pipes do not echo typed input, so the line
    // is echoed into the transcript first — it reads like a terminal.
    connect(outputPanel_, &OutputPanel::programInputSubmitted,
            this, [this](const QString& text) {
        if (runner_ == nullptr || runner_->state() == QProcess::NotRunning) {
            outputPanel_->appendProgramOutput(
                tr("(no program is running — input was discarded)"));
            return;
        }
        outputPanel_->appendProgramOutput(text);
        // Console programs read their stdin in the local code page, which is
        // what a real terminal would have handed them.
        runner_->write(text.toLocal8Bit() + '\n');
    });
    // A line typed into the embedded terminal channel goes to the shell's
    // stdin as if typed at the keyboard (the shell itself echoes commands,
    // so the transcript needs no manual echo).
    connect(outputPanel_, &OutputPanel::terminalInputSubmitted,
            this, [this](const QString& text) {
        if (terminalRunner_ == nullptr
            || terminalRunner_->state() == QProcess::NotRunning) {
            outputPanel_->appendTerminalOutput(
                tr("(no terminal session is running — input was discarded)\n"));
            return;
        }
        terminalRunner_->write(text.toLocal8Bit() + QByteArray("\r\n"));
    });
    // A line typed into the Debugger channel goes straight to the debugger
    // process (GDB/MI, LLDB or cdb dialect — whatever the session speaks).
    connect(outputPanel_, &OutputPanel::debuggerInputSubmitted,
            this, [this](const QString& text) {
        if (debugger_ == nullptr || !debugger_->isRunning()) {
            outputPanel_->appendDebugOutput(
                tr("(no debug session is running — input was discarded)"));
            return;
        }
        outputPanel_->appendDebugOutput(text);
        debugger_->writeCommand(text);
    });
    connect(tabWidget_, &QTabWidget::currentChanged, this, [this](int) {
        // Whatever made this tab current — opening a file, switching or
        // closing tabs — the git pane must follow the active file, or a
        // non-repository directory keeps showing the previous repo's branch.
        syncGitWorkingDirectory();
        if (findBar_ != nullptr) {
            findBar_->setEditor(currentEditor());
        }
        if (auto* ed = currentEditor()) {
            updateFileTypeCombo(ed);
            statusFile_->setText(ed->filePath().isEmpty()
                                 ? QStringLiteral("Untitled") : ed->filePath());
            updateEncodingCombo(ed);
            updateEolCombo(ed);
            onCursorPositionChanged();
            requestOutline();  // outline follows the active tab
        } else {
            updateFileTypeCombo(nullptr);
            statusFile_->clear();
            statusCursor_->clear();
            updateEolCombo(nullptr);
        }
        // One server process serves the active file. Switching to a tab of a
        // different language therefore re-derives the launch (and restarts it
        // only when the engine or its flags actually changed).
        refreshLanguageServerForActiveEditor();
        updateEditActions();
        updateWindowTitle();
        // Plugins that follow the active file (a judge panel, a minimap)
        // need to know which tab the user is on; an untitled buffer reports
        // an empty path, which is what "no file" means everywhere else here.
        QString activePath;
        if (CodeEditor* activeEditor = currentEditor()) {
            activePath = activeEditor->filePath();
        } else if (QWidget* page = tabWidget_->currentWidget();
                   page != nullptr && pluginEditors_.contains(page)) {
            activePath = page->property("path").toString();
        }
        emitPluginEvent(QStringLiteral("editor.activeChanged"),
                        QJsonObject{{QStringLiteral("path"), activePath}});
    });

    resize(1280, 800);
    // The splitter's setSizes() call above runs before the window has a
    // geometry; when the layout is first computed Qt re-derives the panes from
    // their size hints, which stretched the sidebar past the intended width.
    // Applying the sizes once the layout exists keeps the default.
    QTimer::singleShot(0, this, [this] {
        const QList<int> mainSizes = storedSplitterSizes("mainSplitter");
        if (mainSizes.size() == mainSplitter_->count()
            && mainSizes.first() >= kSidePanelMinimumWidth) {
            mainSplitter_->setSizes(mainSizes);
        } else {
            mainSplitter_->setSizes(
                {kSidePanelDefaultWidth, width() - kSidePanelDefaultWidth});
        }
        const QList<int> outerSizes = storedSplitterSizes("outerSplitter");
        if (outerSizes.size() == outerSplitter_->count()) {
            outerSplitter_->setSizes(outerSizes);
        }
    });
    updateProjectActions();  // nothing is open yet, so most of Project is greyed out

    // Git runs on demand: nothing polls the working tree behind the user's
    // back, so a repository changing underneath the IDE costs nothing.
    git_ = new LightCpp::App::GitClient(this);
    connect(git_, &LightCpp::App::GitClient::statusReady, this,
            &MainWindow::onGitStatusReady);
    connect(git_, &LightCpp::App::GitClient::commandFinished, this,
            &MainWindow::onGitCommandFinished);
    // A refresh the watchdog gave up on: the empty summary has already been
    // delivered (the panel shows "not a repository" rather than its previous,
    // now meaningless contents), and this only puts the reason in the log.
    connect(git_, &LightCpp::App::GitClient::statusTimedOut, this,
            [this](const QString& text) {
                outputPanel_->showChannel(OutputPanel::ChannelGit);
                outputPanel_->appendGitOutput(
                    tr("--- git status (abandoned) ---"));
                outputPanel_->appendGitOutput(text);
            });
    connect(git_, &LightCpp::App::GitClient::statusFailed, this,
            [this](const QString& text) {
                outputPanel_->showChannel(OutputPanel::ChannelGit);
                outputPanel_->appendGitOutput(
                    tr("--- git status (failed to start) ---"));
                outputPanel_->appendGitOutput(text);
            });
    syncGitWorkingDirectory();

    // Locate MSVC in the background. cl.exe needs INCLUDE/LIB built by hand,
    // so the toolset and the Windows SDK are walked up front — but that walk
    // shells out to vswhere, whose worst case is tens of seconds, which used
    // to freeze the window before it was ever shown. onMsvcDetected() stores
    // the result and re-applies the clangd headers when it arrives; a build
    // that asks first waits for it (see the MSVC kit branch in the build
    // path) instead of reporting "no toolchain".
    msvcDetector_ = new LightCpp::App::Msvc::ToolchainDetector(this);
    connect(msvcDetector_, &LightCpp::App::Msvc::ToolchainDetector::detected,
            this, &MainWindow::onMsvcDetected);
    msvcDetector_->start();

    // Load the config (writing the starter files on first run) *before*
    // anything consumes it: fonts, gates and the Kit combo below all read
    // the loaded state, and applyPreferences() also points the language
    // server at the configured clangd.
    defaultAppFont_ = QApplication::font();  // before any preference touches it
    loadSettings();

    // Apply the loaded preferences (fonts, gates, paths, shortcuts) and fill
    // the Kit combo — all before the language server starts.
    applyPreferences();
    loadWatchExpressions();
    syncKitUi();
    applyToolchainHeaders();

    // Report where the settings live and anything the loader complained
    // about, so a typo in a config file is visible instead of silent.
    outputPanel_->appendBuildOutput(
        tr("Settings: %1")
            .arg(QDir::toNativeSeparators(
                LightCpp::Settings::SettingsStore::baseConfigDirectory())));
    for (const QString& error : settings_->lastErrors()) {
        outputPanel_->appendBuildOutput(tr("Settings: %1").arg(error));
    }

    // Load C++ plugins and Lua scripts once, before the window shows: they
    // may customize menus and they fill the
    // plugin management panel.
    loadPlugins();
    // Mount everything the plugins contribute to the shell (side panels,
    // menus). Must run before the start page: a startup-page provider is
    // asked for its page when the tab is opened.
    installPluginUiExtensions();

    // Syntax checking follows languageService.clangd.enabledByDefault; the
    // Tools menu entry stays checkable so it can still be switched off.
    //
    // Deliberately after loadPlugins(): checking the action starts the
    // language server, and which server to start is a plugin's answer. Doing
    // this first would start nothing (no engine loaded yet) and leave the
    // menu claiming syntax check was on.
    actSyntaxCheck_->setChecked(clangdEnabledByDefault_);

    // The start page takes the place of the auto-opened "Untitled" editor
    // tab; the old behaviour stays available behind the preference. With
    // session restore on and files recorded at last exit, those tabs come
    // back instead and the start page is skipped — there is something to
    // continue with.
    bool sessionRestored = false;
    if (settings_->preferences().restoreSession) {
        const QPair<QStringList, int> session = loadSessionState();
        int opened = 0;
        for (const QString& path : session.first) {
            if (openFileInTab(path) != nullptr) {
                ++opened;
            }
        }
        if (opened > 0) {
            sessionRestored = true;
            const int active = session.second;
            if (active >= 0 && active < tabWidget_->count()) {
                tabWidget_->setCurrentIndex(active);
            }
        }
    }
    if (!sessionRestored) {
        if (settings_->preferences().showStartupPage) {
            openStartupTab();
        } else {
            onNewFile();  // start with an empty editor
        }
    }
    updateProjectActions();

    // The start-up compiler check runs once the event loop is up: asking
    // from inside the constructor would open a dialog before the window is
    // visible.
    QTimer::singleShot(0, this, &MainWindow::checkStartupCompilers);
}

void MainWindow::checkStartupCompilers()
{
    const LightCpp::Settings::Preferences prefs = settings_->preferences();
    if (!prefs.checkCompilersAtStartup) {
        return;
    }
    // No usable default kit means nothing is configured yet — a first run
    // without any toolchain must not nag on every start.
    const std::optional<LightCpp::Settings::Kit> kit = settings_->defaultKit();
    if (!kit.has_value()) {
        return;
    }
    QStringList missing;
    for (const QString& path : {kit->cCompiler, kit->cppCompiler}) {
        if (!path.isEmpty() && !QFileInfo::exists(path)) {
            missing.append(QDir::toNativeSeparators(path));
        }
    }
    if (missing.isEmpty()) {
        return;
    }
    LightCpp::Plugin::Notification notification;
    notification.id = QStringLiteral("missing-compilers");
    notification.title = tr("Compiler not found");
    notification.message =
        tr("The default kit's compiler(s) cannot be found:\n%1\n\n"
           "Locate an installed toolchain in the settings, or download one.")
            .arg(missing.join(QLatin1Char('\n')));
    LightCpp::Plugin::NotificationAction settings;
    settings.label = tr("Open toolchain settings");
    settings.kind = LightCpp::Plugin::NotificationAction::Kind::Settings;
    // Stable plugin id, not a translated page title: the dialog resolves the
    // id to whatever title the current UI language shows.
    settings.payload = QStringLiteral("cpp-toolchain");
    notification.actions.append(settings);
    LightCpp::Plugin::NotificationAction download;
    download.label = tr("Download LLVM...");
    download.kind = LightCpp::Plugin::NotificationAction::Kind::Url;
    download.payload = QStringLiteral("https://releases.llvm.org/");
    download.confirmation =
        tr("Open the LLVM download page in your browser?");
    notification.actions.append(download);
    showNotification(QStringLiteral("IDE"), notification);
}

MainWindow::~MainWindow()
{
    // Plugins may hold state tied to the window (Lua states with callbacks,
    // cached widget pointers): shut them down while every widget is alive,
    // not from inside the QObject teardown.
    if (pluginManager_ != nullptr) {
        pluginManager_->shutdownPlugins();
    }
    if (terminalPty_ != nullptr) {
        terminalPty_->stop();
        terminalPty_.reset();
    }
    if (terminalProcess_ != nullptr
        && terminalProcess_->state() != QProcess::NotRunning) {
        terminalProcess_->terminate();
        if (!terminalProcess_->waitForFinished(500)) {
            terminalProcess_->kill();
        }
    }
    delete debugBreakpointModel_;
    debugBreakpointModel_ = nullptr;
}

// ---------------------------------------------------------------------------
// Plugins (LightCpp::Plugin::IdeServices)
// ---------------------------------------------------------------------------
LightCpp::Settings::Preferences MainWindow::pluginPrefsSnapshot() const
{
    return settings_ != nullptr ? settings_->preferences()
                                : LightCpp::Settings::Preferences{};
}

bool MainWindow::persistPluginLists(const QStringList& disabled,
                                    const QStringList& pendingDeletes,
                                    const QStringList& permissionGrants)
{
    const QString path =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("preferences.json"));
    // Surgical update: read the document, replace only the "plugins" key of
    // the preferences document, leave everything else exactly as it is.
    // The file may be a single document or an array of documents.
    const QJsonDocument doc = QJsonDocument::fromJson(readDocumentBytes(path));
    const auto apply = [](const QJsonObject& obj, const QStringList& dis,
                          const QStringList& pend, const QStringList& grants) {
        QJsonArray disabledArr;
        for (const QString& p : dis) {
            disabledArr.append(p);
        }
        QJsonArray pendingArr;
        for (const QString& p : pend) {
            pendingArr.append(p);
        }
        QJsonArray grantArr;
        for (const QString& g : grants) {
            grantArr.append(g);
        }
        QJsonObject plugins;
        plugins.insert(QStringLiteral("disabled"), disabledArr);
        plugins.insert(QStringLiteral("pendingDeletes"), pendingArr);
        plugins.insert(QStringLiteral("permissionGrants"), grantArr);
        QJsonObject out = obj;
        out.insert(QStringLiteral("plugins"), plugins);
        return out;
    };
    // Write the file and reload the store right away: the panel refresh and
    // the next enable/disable read their snapshot from settings_, so the
    // in-memory state must see the new lists, not the start-up copy.
    const auto save = [this, &path](const QJsonDocument& document) {
        const bool ok =
            LightCpp::Settings::SettingsStore::writeDocument(path, document);
        if (ok && settings_ != nullptr) {
            settings_->reload();
        }
        return ok;
    };
    if (doc.isArray()) {
        QJsonArray arr = doc.array();
        for (int i = 0; i < arr.size(); ++i) {
            const QJsonObject obj = arr.at(i).toObject();
            if (obj.value(QStringLiteral("type")).toString()
                == QLatin1String("preferences")) {
                arr[i] = apply(obj, disabled, pendingDeletes, permissionGrants);
            }
        }
        return save(QJsonDocument(arr));
    }
    if (doc.isObject()) {
        return save(QJsonDocument(apply(doc.object(), disabled,
                                        pendingDeletes, permissionGrants)));
    }
    // No usable document yet: create a minimal preferences document.
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("preferences"));
    return save(
        QJsonDocument(apply(obj, disabled, pendingDeletes, permissionGrants)));
}

// ---------------------------------------------------------------------------
// Start page / recent files
// ---------------------------------------------------------------------------
void MainWindow::openStartupTab()
{
    if (startupTab_ != nullptr
        && tabWidget_->indexOf(startupTab_) >= 0) {
        // Already up (e.g. a settings reload ran this again): focus it.
        tabWidget_->setCurrentIndex(tabWidget_->indexOf(startupTab_));
        return;
    }
    startupTab_ = nullptr;  // stale pointer to a page that is going away
    // A plugin start page replaces the built-in one entirely — the host does
    // not wrap it, so the plugin owns its buttons and layout.
    if (pluginManager_ != nullptr) {
        if (LightCpp::Plugin::StartupPageProvider* provider =
                pluginManager_->startupPageProvider()) {
            if (QWidget* custom = provider->createStartupPage(tabWidget_)) {
                startupTab_ = custom;
                tabWidget_->setCurrentIndex(
                    tabWidget_->addTab(custom, tr("Start Page")));
                return;
            }
        }
    }
    auto* page =
        new StartupPage(settings_->preferences().recentFiles, tabWidget_);
    startupTab_ = page;
    tabWidget_->setCurrentIndex(tabWidget_->addTab(page, tr("Start Page")));
    connect(page, &StartupPage::recentActivated, this,
            &MainWindow::openFromRecent);
    connect(page, &StartupPage::newFileRequested, this, [this] {
        closeStartupTab();
        onNewFile();
    });
    connect(page, &StartupPage::openFileRequested, this, [this] {
        closeStartupTab();
        onOpenFile();
    });
    connect(page, &StartupPage::openProjectRequested, this, [this] {
        closeStartupTab();
        onOpenProject();
    });
    connect(page, &StartupPage::openFolderRequested, this, [this] {
        closeStartupTab();
        onOpenFolder();
    });
    // The environment check (preferences.general.checkToolchainsAtStartup)
    // runs one row per event-loop turn on the page itself, so the progress
    // line advances visibly.
    if (settings_->preferences().checkToolchainsAtStartup) {
        page->runChecks(buildStartupChecks());
    }
}

void MainWindow::closeStartupTab()
{
    QWidget* page = startupTab_;
    startupTab_ = nullptr;
    if (page == nullptr) {
        return;
    }
    const int index = tabWidget_->indexOf(page);
    if (index >= 0) {
        tabWidget_->removeTab(index);
    }
    // removeTab does not delete: drop the stateless page right away.
    page->deleteLater();
}

// ---------------------------------------------------------------------------
// Session restore
// ---------------------------------------------------------------------------
void MainWindow::saveSessionState() const
{
    // Only real, still-existing files are restorable: untitled buffers have
    // no path to reopen, and a file deleted after the IDE opened it would
    // just log an error on every start.
    QStringList files;
    int active = -1;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            const QString path = ed->filePath();
            if (path.isEmpty() || !QFileInfo::exists(path)) {
                continue;
            }
            if (i == tabWidget_->currentIndex()) {
                active = files.size();
            }
            files.append(path);
        }
    }

    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("session"));
    QJsonArray filesArr;
    for (const QString& path : files) {
        filesArr.append(path);
    }
    obj.insert(QStringLiteral("files"), filesArr);
    obj.insert(QStringLiteral("active"), active);
    // Remember the pane proportions so a resized sidebar survives a restart.
    const auto storeSizes = [&obj](const char* key, const QSplitter* splitter) {
        if (splitter == nullptr) {
            return;
        }
        QJsonArray sizes;
        for (int size : splitter->sizes()) {
            sizes.append(size);
        }
        obj.insert(QLatin1String(key), sizes);
    };
    storeSizes("mainSplitter", mainSplitter_);
    storeSizes("outerSplitter", outerSplitter_);

    const QString sessionPath =
        LightCpp::Settings::SettingsStore::baseConfigDirectory()
        + QStringLiteral("/session.json");
    QDir().mkpath(
        LightCpp::Settings::SettingsStore::baseConfigDirectory());
    LightCpp::Settings::SettingsStore::writeDocument(
        sessionPath, QJsonDocument(obj));
    saveWatchExpressions();
}

void MainWindow::saveWatchExpressions() const
{
    if (debugView_ == nullptr) {
        return;
    }
    // The watch list is the user's, not the session's: it survives restarts
    // and outlives any one program. A separate file keeps it out of
    // session.json, which is rewritten whenever the open tabs change.
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("debug-watches"));
    QJsonArray arr;
    for (const QString& expression : debugView_->watchExpressions()) {
        arr.append(expression);
    }
    obj.insert(QStringLiteral("expressions"), arr);
    const QString path =
        LightCpp::Settings::SettingsStore::baseConfigDirectory()
        + QStringLiteral("/debug-watches.json");
    QDir().mkpath(LightCpp::Settings::SettingsStore::baseConfigDirectory());
    LightCpp::Settings::SettingsStore::writeDocument(path, QJsonDocument(obj));
}

void MainWindow::loadWatchExpressions()
{
    if (debugView_ == nullptr) {
        return;
    }
    const QString path =
        LightCpp::Settings::SettingsStore::baseConfigDirectory()
        + QStringLiteral("/debug-watches.json");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("type")).toString()
        != QLatin1String("debug-watches")) {
        return;
    }
    QStringList expressions;
    const QJsonArray arr = obj.value(QStringLiteral("expressions")).toArray();
    for (const QJsonValue& value : arr) {
        const QString expression = value.toString();
        if (!expression.isEmpty()) {
            expressions.append(expression);
        }
    }
    debugView_->setWatchExpressions(expressions);
}

QPair<QStringList, int> MainWindow::loadSessionState() const
{
    const QString sessionPath =
        LightCpp::Settings::SettingsStore::baseConfigDirectory()
        + QStringLiteral("/session.json");
    QFile file(sessionPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return {};
    }
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("type")).toString()
        != QLatin1String("session")) {
        return {};
    }
    QStringList files;
    const QJsonArray filesArr = obj.value(QStringLiteral("files")).toArray();
    for (const QJsonValue& value : filesArr) {
        const QString path = value.toString();
        if (!path.isEmpty()) {
            files.append(path);
        }
    }
    return {files, obj.value(QStringLiteral("active")).toInt(-1)};
}

QList<int> MainWindow::storedSplitterSizes(const char* key) const
{
    const QString sessionPath =
        LightCpp::Settings::SettingsStore::baseConfigDirectory()
        + QStringLiteral("/session.json");
    QFile file(sessionPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return {};
    }
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("type")).toString()
        != QLatin1String("session")) {
        return {};
    }
    QList<int> sizes;
    for (const QJsonValue& value : obj.value(QLatin1String(key)).toArray()) {
        const int size = value.toInt();
        if (size > 0) {
            sizes.append(size);
        }
    }
    return sizes;
}

QList<StartupPage::StartupCheckItem> MainWindow::buildStartupChecks() const
{
    using Item = StartupPage::StartupCheckItem;
    QList<Item> items;

    // One row per toolchain: the C++ compiler (g++/clang++/cl) is the one
    // that matters; any other compiler the toolchain carries names the
    // row when there is nothing else.
    for (const LightCpp::Settings::Toolchain& toolchain : settings_->toolchains()) {
        Item item;
        item.label = tr("Toolchain %1").arg(toolchain.name.isEmpty()
                                                ? toolchain.id
                                                : toolchain.name);
        QString detail = toolchain.compilers.value(QStringLiteral("g++"));
        if (detail.isEmpty()) {
            detail = toolchain.compilers.value(QStringLiteral("clang++"));
        }
        if (detail.isEmpty()) {
            detail = toolchain.compilers.value(QStringLiteral("cl"));
        }
        if (detail.isEmpty()) {
            detail = toolchain.compilers.value(QStringLiteral("gcc"));
        }
        if (detail.isEmpty()) {
            detail = toolchain.compilers.value(QStringLiteral("clang"));
        }
        item.detail = detail;
        item.requiresFile = true;
        if (item.detail.isEmpty()) {
            item.requiresFile = false;
            item.detail = tr("no compiler configured");
        }
        items.append(item);
    }

    // One row per enabled kit. kits() already resolved inheritToolchain,
    // so an unresolved toolchain reference shows up as empty compilers —
    // but naming the missing id is far more useful, so check it first.
    for (const LightCpp::Settings::Kit& kit : settings_->kits()) {
        if (!kit.enabled) {
            continue;
        }
        Item item;
        item.label = tr("Kit %1").arg(kit.name.isEmpty() ? kit.id : kit.name);
        if (kit.inheritToolchain && !kit.toolchainId.isEmpty()
            && !settings_->toolchain(kit.toolchainId).has_value()) {
            item.requiresFile = false;
            item.detail = tr("toolchain '%1' not found").arg(kit.toolchainId);
        } else if (kit.cppCompiler.isEmpty() && kit.cCompiler.isEmpty()) {
            item.requiresFile = false;
            item.detail = tr("no compiler configured");
        } else {
            item.detail = !kit.cppCompiler.isEmpty() ? kit.cppCompiler
                                                     : kit.cCompiler;
            item.requiresFile = true;
        }
        items.append(item);
    }
    return items;
}

void MainWindow::openFromRecent(const QString& path)
{
    closeStartupTab();
    if (isProjectDescriptorPath(path)) {
        openProjectFile(path, true);
    } else {
        onFileActivated(path);
    }
}

bool MainWindow::isProjectDescriptorPath(const QString& path) const
{
    const QFileInfo info(path);
    if (info.fileName().compare(QStringLiteral("CMakeLists.txt"),
                                Qt::CaseInsensitive) == 0) {
        return true;
    }
    // Every other format belongs to a plugin, so the plugins answer — the
    // same canOpenProject() that drives Open Project. The suffix list this
    // used to hard-code (.dev/.vcxproj/.vcproj/.dsw/.dsp) drifted from the
    // backends twice: it kept claiming .dsp/.dsw folders after the MSVC
    // backend was the only thing that could open them, and it would have
    // missed any format added later.
    return pluginManager_ != nullptr
           && pluginManager_->backendFor(path) != nullptr;
}

void MainWindow::noteRecentFile(const QString& path)
{
    const QFileInfo info(path);
    if (!info.isFile()) {
        return;  // untitled buffers and virtual lint paths never land here
    }
    const QString absolute = info.absoluteFilePath();
    const LightCpp::Settings::Preferences prefs = settings_->preferences();
    QStringList recent = prefs.recentFiles;
    recent.removeAll(absolute);
    recent.prepend(absolute);
    while (recent.size() > kMaxRecentFiles) {
        recent.removeLast();
    }
    persistGeneralPrefs(recent, prefs.showStartupPage);
}

bool MainWindow::persistGeneralPrefs(const QStringList& recentFiles,
                                     bool showStartupPage)
{
    const QString path =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("preferences.json"));
    // Surgical update: read the document, replace only the "general" key of
    // the preferences document, leave everything else exactly as it is.
    // The file may be a single document or an array of documents.
    const QJsonDocument doc = QJsonDocument::fromJson(readDocumentBytes(path));
    QJsonArray recentArray;
    for (const QString& entry : recentFiles) {
        recentArray.append(entry);
    }
    const auto apply = [&recentArray, showStartupPage](const QJsonObject& obj) {
        QJsonObject general = obj.value(QLatin1String("general")).toObject();
        // Keep the flag this helper does not manage exactly where it was.
        if (!general.contains(QLatin1String("checkCompilersAtStartup"))) {
            general.insert(QStringLiteral("checkCompilersAtStartup"), true);
        }
        general.insert(QStringLiteral("recentFiles"), recentArray);
        general.insert(QStringLiteral("showStartupPage"), showStartupPage);
        QJsonObject out = obj;
        out.insert(QStringLiteral("general"), general);
        return out;
    };
    const auto save = [this, &path](const QJsonDocument& document) {
        const bool ok =
            LightCpp::Settings::SettingsStore::writeDocument(path, document);
        if (ok && settings_ != nullptr) {
            settings_->reload();
        }
        return ok;
    };
    if (doc.isArray()) {
        QJsonArray arr = doc.array();
        for (int i = 0; i < arr.size(); ++i) {
            const QJsonObject obj = arr.at(i).toObject();
            if (obj.value(QStringLiteral("type")).toString()
                == QLatin1String("preferences")) {
                arr[i] = apply(obj);
            }
        }
        return save(QJsonDocument(arr));
    }
    if (doc.isObject()) {
        return save(QJsonDocument(apply(doc.object())));
    }
    // No usable document yet: create a minimal preferences document.
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("preferences"));
    return save(QJsonDocument(apply(obj)));
}

QList<MainWindow::PluginCandidate> MainWindow::pluginCandidates() const
{
    using LoadedKind = LightCpp::Plugin::PluginManager::Loaded::Kind;
    QList<PluginCandidate> candidates;
    const QString pluginDir = pluginDirectory();
    const auto loadedList =
        pluginManager_ != nullptr ? pluginManager_->loaded()
                                  : QList<LightCpp::Plugin::PluginManager::Loaded>{};
    const auto isLoaded = [&loadedList](const QString& absolute,
                                        LoadedKind kind) {
        for (const auto& entry : loadedList) {
            if (entry.kind == kind
                && QDir::fromNativeSeparators(entry.path)
                       == QDir::fromNativeSeparators(absolute)) {
                return true;
            }
        }
        return false;
    };
    const LightCpp::Settings::Preferences prefs = pluginPrefsSnapshot();

    QDir dir(pluginDir);
    for (const QFileInfo& info :
         dir.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase)) {
        if (!QLibrary::isLibrary(info.filePath())) {
            continue;
        }
        const QString file = info.fileName();
        PluginCandidate c;
        c.relPath = file;
        c.absolutePath = info.absoluteFilePath();
        c.fileName = file;
        c.lua = false;
        c.loaded = isLoaded(c.absolutePath, LoadedKind::Cpp);
        c.disabled = prefs.disabledPlugins.contains(c.relPath,
                                                    Qt::CaseInsensitive);
        candidates.append(c);
    }
    QDir luaDir(dir.filePath(QStringLiteral("lua")));
    for (const QString& file : luaDir.entryList({QStringLiteral("*.lua")},
                                                QDir::Files,
                                                QDir::Name | QDir::IgnoreCase)) {
        PluginCandidate c;
        c.relPath = QStringLiteral("lua/") + file;
        c.absolutePath = luaDir.filePath(file);
        c.fileName = file;
        c.lua = true;
        c.loaded = isLoaded(c.absolutePath, LoadedKind::Lua);
        c.disabled = prefs.disabledPlugins.contains(c.relPath,
                                                    Qt::CaseInsensitive);
        candidates.append(c);
    }
    return candidates;
}

QStringList MainWindow::reviewPluginPermissions(const QStringList& disabled)
{
    if (pluginManager_ == nullptr) {
        return disabled;
    }
    const LightCpp::Settings::Preferences prefs = pluginPrefsSnapshot();
    QStringList grants = prefs.approvedPluginPermissions;
    QStringList declined = disabled;
    bool changed = false;

    for (const PluginCandidate& candidate : pluginCandidates()) {
        if (declined.contains(candidate.relPath, Qt::CaseInsensitive)) {
            continue;
        }
        const LightCpp::Plugin::PluginManifest manifest =
            LightCpp::Plugin::readPluginManifest(candidate.absolutePath);
        const QStringList dangerous =
            LightCpp::Plugin::dangerousPluginPermissions(manifest.permissions);
        if (dangerous.isEmpty()) {
            continue;
        }
        // Approvals are tied to the version of the code that was approved.
        // A plugin without a version falls back to the file's timestamp, so
        // replacing the binary asks again instead of inheriting the grant.
        const QString version =
            manifest.version.isEmpty()
                ? QString::number(
                      QFileInfo(candidate.absolutePath).lastModified().toSecsSinceEpoch())
                : manifest.version;
        const QString grant = candidate.relPath + QLatin1Char('#') + version;
        if (grants.contains(grant, Qt::CaseInsensitive)) {
            continue;
        }

        QStringList details;
        for (const QString& permission : dangerous) {
            details.append(
                tr("<p><b>%1</b> <code>%2</code><br/>%3</p>")
                    .arg(LightCpp::Plugin::pluginPermissionTitle(permission),
                         permission,
                         LightCpp::Plugin::pluginPermissionDescription(
                             permission)));
        }
        const QString displayName = manifest.name.isEmpty()
                                        ? (manifest.id.isEmpty()
                                               ? candidate.fileName
                                               : manifest.id)
                                        : manifest.name;
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(tr("Plugin Requests External Access"));
        box.setTextFormat(Qt::RichText);
        box.setText(
            tr("<p><b>%1</b> %2 asks for permissions that let it reach "
               "outside the IDE:</p>%3"
               "<p>Only allow this if you trust where the plugin came from. "
               "You can change the decision later by removing the plugin.</p>")
                .arg(displayName.toHtmlEscaped(), manifest.version.toHtmlEscaped(),
                     details.join(QString())));
        QPushButton* allow = box.addButton(tr("Allow"), QMessageBox::AcceptRole);
        QPushButton* block =
            box.addButton(tr("Do Not Load"), QMessageBox::DestructiveRole);
        box.setDefaultButton(allow);
        box.exec();
        if (box.clickedButton() == block) {
            declined.append(candidate.relPath);
            changed = true;
            outputPanel_->appendPluginOutput(
                tr("Plugin blocked (external access not allowed): %1")
                    .arg(displayName));
        } else {
            grants.append(grant);
            changed = true;
            outputPanel_->appendPluginOutput(
                tr("Plugin access allowed: %1 (%2)")
                    .arg(displayName, dangerous.join(QStringLiteral(", "))));
        }
    }

    if (changed) {
        persistPluginLists(declined, prefs.pendingPluginDeletes, grants);
    }
    return declined;
}

void MainWindow::onPluginDisable(const QString& relPath)
{
    const LightCpp::Settings::Preferences prefs = pluginPrefsSnapshot();
    if (prefs.disabledPlugins.contains(relPath, Qt::CaseInsensitive)) {
        return;
    }
    QStringList disabled = prefs.disabledPlugins;
    disabled.append(relPath);

    const QString absolute = QDir(pluginDirectory()).filePath(relPath);
    // Lua plugins can leave right now; shared-library plugins keep running
    // until the restart (their dll stays mapped into this process).
    const QString normalized = QDir::fromNativeSeparators(absolute);
    if (pluginManager_ != nullptr
        && pluginManager_->unloadRegistered(normalized)) {
        // The script is gone, so its Plugins-menu entries must go with it:
        // a lingering action would call back into a closed Lua state.
        removePluginCommands(QFileInfo(normalized).completeBaseName());
        outputPanel_->appendPluginOutput(
            tr("Plugin disabled (unloaded): %1").arg(relPath));
    } else {
        outputPanel_->appendPluginOutput(
            tr("Plugin disabled — takes effect after a restart: %1")
                .arg(relPath));
    }
    // A C++ plugin just went back onto the disable list; whatever the
    // earlier "enable" promised, this disable is what the next start
    // applies (and a still-running one is covered by the loaded check in
    // refreshPluginPanel).
    cppReloadPending_ = false;
    persistPluginLists(disabled, prefs.pendingPluginDeletes,
                       prefs.approvedPluginPermissions);
    refreshPluginPanel();
}

void MainWindow::onPluginEnable(const QString& relPath)
{
    const LightCpp::Settings::Preferences prefs = pluginPrefsSnapshot();
    QStringList disabled;
    for (const QString& p : prefs.disabledPlugins) {
        if (p.compare(relPath, Qt::CaseInsensitive) != 0) {
            disabled.append(p);
        }
    }
    if (disabled.size() == prefs.disabledPlugins.size()) {
        return;  // not on the disable list
    }
    persistPluginLists(disabled, prefs.pendingPluginDeletes,
                       prefs.approvedPluginPermissions);

    // A Lua plugin comes back right away: load and register it now.
    if (relPath.startsWith(QLatin1String("lua/"), Qt::CaseInsensitive)
        && pluginManager_ != nullptr) {
        // Enabling is the same install decision as first start: the script may
        // ask for external access the user has not approved.
        if (reviewPluginPermissions(disabled)
                .contains(relPath, Qt::CaseInsensitive)) {
            refreshPluginPanel();
            return;
        }
        const QString absolute = QDir(pluginDirectory()).filePath(relPath);
        auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
            absolute, this);
        if (loaded.error.isEmpty()) {
            pluginManager_->registerPlugin(std::move(loaded.plugin), this,
                                           QDir::fromNativeSeparators(absolute));
            outputPanel_->appendPluginOutput(
                tr("Plugin enabled (loaded): %1").arg(relPath));
        } else {
            outputPanel_->appendPluginOutput(
                tr("Plugin %1 failed to load: %2").arg(relPath, loaded.error));
        }
    } else {
        // A C++ plugin that is not running only loads at the next start —
        // the plugin panel shows the restart banner for it. One that is
        // still loaded (it was disabled a moment ago and the dll cannot
        // leave) keeps running, so no restart is needed for it.
        const QString absolute = QDir(pluginDirectory()).filePath(relPath);
        const QString normalized = QDir::fromNativeSeparators(absolute);
        bool currentlyLoaded = false;
        if (pluginManager_ != nullptr) {
            for (const auto& entry : pluginManager_->loaded()) {
                if (QDir::fromNativeSeparators(entry.path) == normalized) {
                    currentlyLoaded = true;
                    break;
                }
            }
        }
        cppReloadPending_ = !currentlyLoaded;
        outputPanel_->appendPluginOutput(
            tr("Plugin enabled — takes effect after a restart: %1")
                .arg(relPath));
    }
    refreshPluginPanel();
}

void MainWindow::onPluginUninstall(const QString& relPath)
{
    const LightCpp::Settings::Preferences prefs = pluginPrefsSnapshot();
    const QString absolute = QDir(pluginDirectory()).filePath(relPath);
    const QString normalized = QDir::fromNativeSeparators(absolute);
    const bool wasLoaded =
        pluginManager_ != nullptr
        && pluginManager_->unloadRegistered(normalized);

    // Loaded C++ dlls are locked by the process and cannot be deleted (or
    // renamed) while the IDE runs — schedule the deletion for the next
    // start. Everything else (Lua scripts, never-loaded dlls) deletes now.
    QStringList pending = prefs.pendingPluginDeletes;
    if (!QFile::remove(absolute)) {
        if (!pending.contains(relPath, Qt::CaseInsensitive)) {
            pending.append(relPath);
        }
        persistPluginLists(prefs.disabledPlugins, pending,
                           prefs.approvedPluginPermissions);
        outputPanel_->appendPluginOutput(
            tr("Plugin file is locked — it will be deleted on the next "
               "start: %1")
                .arg(relPath));
    } else {
        persistPluginLists(prefs.disabledPlugins, pending,
                           prefs.approvedPluginPermissions);
        outputPanel_->appendPluginOutput(
            tr("Plugin uninstalled: %1").arg(relPath));
    }
    if (wasLoaded) {
        removePluginCommands(QFileInfo(normalized).completeBaseName());
        outputPanel_->appendPluginOutput(
            tr("Plugin unloaded: %1").arg(relPath));
    }
    refreshPluginPanel();
}

QString MainWindow::pluginDirectory() const
{
    if (!pluginDir_.isEmpty()) {
        return pluginDir_;
    }
    // loadPlugins() has not run yet — resolve it anyway so a caller can
    // never end up on a different directory than the one the plugins will
    // be loaded from.
    return LightCpp::Plugin::resolvePluginsDirectory(
        QCoreApplication::applicationDirPath());
}

void MainWindow::loadPlugins()
{
    pluginManager_ = new LightCpp::Plugin::PluginManager(this);
    // Resolve once, here, and hand the result to everyone else: the panel
    // list and the enable/disable/uninstall actions all read it back
    // through pluginDirectory() (R2-17 — they used to rebuild
    // <exeDir>/plugins, which is not where a build-tree exe finds them).
    const QString defaultDir = LightCpp::Plugin::defaultPluginsDirectory(
        QCoreApplication::applicationDirPath());
    pluginDir_ = LightCpp::Plugin::resolvePluginsDirectory(
        QCoreApplication::applicationDirPath());
    const QString pluginDir = pluginDir_;
    if (pluginDir != defaultDir) {
        // Build-tree layout: the raw exe sits deep inside the build
        // directory (.../src/LightCppApp) while the plugin dlls land in
        // <build>/plugins — see resolvePluginsDirectory().
        outputPanel_->appendPluginOutput(
            tr("No plugins directory next to the executable — using "
               "the build tree one: %1")
                .arg(QDir::toNativeSeparators(pluginDir)));
    }
    if (!QFileInfo::exists(pluginDir)) {
        outputPanel_->appendPluginOutput(
            tr("Plugin directory does not exist: %1 — shared-library and "
               "Lua plugins are unavailable.")
                .arg(QDir::toNativeSeparators(pluginDir)));
    }
    outputPanel_->appendPluginOutput(
        tr("Plugin directory: %1")
            .arg(QDir::toNativeSeparators(pluginDir)));

    const LightCpp::Settings::Preferences prefs = pluginPrefsSnapshot();

    // Finish uninstalling what had to be deferred last run: the locked dll
    // of a plugin that was uninstalled while the IDE was still using it.
    // Now, before anything is loaded, the file is free to delete.
    //
    // The survivors go into a second list instead of erasing from the one
    // being iterated: a range-for holds a const iterator, and removeAll()
    // invalidates it — undefined behaviour on a path that is only ever taken
    // after a plugin was uninstalled while in use, which is why it never
    // showed up in testing.
    QStringList pending = prefs.pendingPluginDeletes;
    QStringList stillPending;
    for (const QString& rel : std::as_const(pending)) {
        const QString absolute = QDir(pluginDir).filePath(rel);
        if (QFile::remove(absolute)) {
            outputPanel_->appendPluginOutput(
                tr("Deleted on start-up as requested earlier: %1")
                    .arg(rel));
        } else {
            stillPending.append(rel);
            outputPanel_->appendPluginOutput(
                tr("Still cannot delete (will retry next start): %1")
                    .arg(rel));
        }
    }
    if (stillPending.size() != prefs.pendingPluginDeletes.size()) {
        persistPluginLists(prefs.disabledPlugins, stillPending,
                           prefs.approvedPluginPermissions);
    }

    // External-access review comes before the loader sees a single file: a
    // plugin that asks for filesystem or process access runs only after the
    // user approved that list, and a declined plugin is added to the disable
    // list on the spot.
    const QStringList disabledAfterReview =
        reviewPluginPermissions(prefs.disabledPlugins);

    // Split the disable list by kind: shared plugins match by bare file
    // name, Lua scripts by their file name inside the lua/ subdirectory.
    QStringList disabledCpp;
    QStringList disabledLua;
    for (const QString& rel : disabledAfterReview) {
        if (rel.startsWith(QLatin1String("lua/"), Qt::CaseInsensitive)) {
            disabledLua.append(rel.mid(4));
        } else {
            disabledCpp.append(rel);
        }
    }

    // build-core, docs-core and git are implemented by the host itself, so
    // they satisfy a manifest dependency without a plugin file (I2).
    const QStringList coreProvided{QStringLiteral("build-core"),
                                   QStringLiteral("docs-core"),
                                   QStringLiteral("git")};
    for (const QString& error : pluginManager_->loadSharedPlugins(
             pluginDir, this, disabledCpp, coreProvided)) {
        outputPanel_->appendPluginOutput(tr("Plugin error: %1").arg(error));
    }
    // Lua scripts live one level deeper: plugins/lua/*.lua, each in its own
    // sandbox, registered with the same manager as the C++ plugins.
    for (const QString& error :
         LightCpp::Lua::LuaPluginHost::loadPluginsFromDirectory(
             pluginDir + QStringLiteral("/lua"), this, pluginManager_, {},
             disabledLua)) {
        outputPanel_->appendPluginOutput(tr("Plugin error: %1").arg(error));
    }
    for (const auto& loaded : pluginManager_->loaded()) {
        outputPanel_->appendPluginOutput(
            tr("Plugin loaded: %1 %2 (%3)")
                .arg(loaded.name, loaded.version,
                     QDir::toNativeSeparators(loaded.path)));
    }
    if (pluginManager_->loaded().isEmpty()) {
        outputPanel_->appendPluginOutput(tr("No plugins found."));
    }
    refreshPluginPanel();
    // The file-type picker and the new-file default can only be resolved
    // after the language plugins are loaded: the core itself contributes
    // plain text alone.
    rebuildFileTypeCatalog();

    // Now that the language plugins are known, ask the selected engine for
    // its launch configuration. This cannot happen in applyPreferences():
    // that runs before the plugins load, so it can record the preference but
    // has no engine to resolve it against.
    configureLanguageServer();
    // Same reason: the Tests panel lists the adapters that just loaded, and
    // restores the setup the user last used.
    configureTestExplorer();
    // Format Document is greyed out for a language with no formatter plugin,
    // so its state is only knowable now: the applyPreferences() during
    // construction ran before anything was registered.
    updateFormatActions();
}

QWidget* MainWindow::createGitPanel()
{
    gitPanel_ = new QWidget(this);
    gitPanel_->setObjectName(QStringLiteral("sideGitPanel"));
    auto* layout = new QVBoxLayout(gitPanel_);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    gitStack_ = new QStackedWidget(gitPanel_);
    layout->addWidget(gitStack_);

    // --- no folder open ---------------------------------------------------
    gitNoFolderPage_ = new QWidget(gitStack_);
    gitNoFolderPage_->setObjectName(QStringLiteral("gitNoFolderPage"));
    auto* noFolderLayout = new QVBoxLayout(gitNoFolderPage_);
    noFolderLayout->setContentsMargins(16, 24, 16, 16);
    noFolderLayout->setSpacing(10);
    auto* noFolderTitle =
        new QLabel(tr("No folder is open."), gitNoFolderPage_);
    noFolderTitle->setAlignment(Qt::AlignHCenter);
    noFolderTitle->setWordWrap(true);
    auto* noFolderHint =
        new QLabel(tr("Open a folder to see its Git repository here."),
                   gitNoFolderPage_);
    noFolderHint->setAlignment(Qt::AlignHCenter);
    noFolderHint->setWordWrap(true);
    noFolderHint->setObjectName(QStringLiteral("gitHintLabel"));
    auto* openFolderButton = new QPushButton(
        style()->standardIcon(QStyle::SP_DirOpenIcon), tr("Open Folder"),
        gitNoFolderPage_);
    openFolderButton->setObjectName(QStringLiteral("gitOpenFolderButton"));
    connect(openFolderButton, &QPushButton::clicked, this,
            &MainWindow::onOpenFolder);
    noFolderLayout->addStretch(1);
    noFolderLayout->addWidget(noFolderTitle);
    noFolderLayout->addWidget(noFolderHint);
    noFolderLayout->addWidget(openFolderButton, 0, Qt::AlignHCenter);
    noFolderLayout->addStretch(1);
    gitStack_->addWidget(gitNoFolderPage_);

    // --- folder open, but no repository ----------------------------------
    gitNoRepoPage_ = new QWidget(gitStack_);
    gitNoRepoPage_->setObjectName(QStringLiteral("gitNoRepoPage"));
    auto* noRepoLayout = new QVBoxLayout(gitNoRepoPage_);
    noRepoLayout->setContentsMargins(16, 24, 16, 16);
    noRepoLayout->setSpacing(10);
    gitNoRepoLabel_ = new QLabel(gitNoRepoPage_);
    gitNoRepoLabel_->setAlignment(Qt::AlignHCenter);
    gitNoRepoLabel_->setWordWrap(true);
    auto* noRepoHint =
        new QLabel(tr("Initialise a repository here, or clone one from a "
                      "remote."),
                   gitNoRepoPage_);
    noRepoHint->setAlignment(Qt::AlignHCenter);
    noRepoHint->setWordWrap(true);
    noRepoHint->setObjectName(QStringLiteral("gitHintLabel"));
    gitCreateRepositoryButton_ = new QPushButton(
        style()->standardIcon(QStyle::SP_FileDialogNewFolder),
        tr("Create Repository..."), gitNoRepoPage_);
    gitCreateRepositoryButton_->setObjectName(
        QStringLiteral("gitCreateRepositoryButton"));
    connect(gitCreateRepositoryButton_, &QPushButton::clicked, this,
            &MainWindow::onGitCreateRepository);
    noRepoLayout->addStretch(1);
    noRepoLayout->addWidget(gitNoRepoLabel_);
    noRepoLayout->addWidget(noRepoHint);
    noRepoLayout->addWidget(gitCreateRepositoryButton_, 0, Qt::AlignHCenter);
    noRepoLayout->addStretch(1);
    gitStack_->addWidget(gitNoRepoPage_);

    // --- repository view --------------------------------------------------
    gitRepoPage_ = new QWidget(gitStack_);
    gitRepoPage_->setObjectName(QStringLiteral("gitRepoPage"));
    auto* repoLayout = new QVBoxLayout(gitRepoPage_);
    repoLayout->setContentsMargins(8, 8, 8, 8);
    repoLayout->setSpacing(6);

    auto* branchRow = new QHBoxLayout;
    branchRow->setSpacing(4);
    auto* branchIcon = new QLabel(gitRepoPage_);
    branchIcon->setPixmap(style()
                              ->standardIcon(QStyle::SP_FileDialogDetailedView)
                              .pixmap(16, 16));
    gitBranchLabel_ = new QLabel(tr("No branch"), gitRepoPage_);
    gitBranchLabel_->setObjectName(QStringLiteral("gitBranchLabel"));
    {
        QFont branchFont = gitBranchLabel_->font();
        branchFont.setWeight(QFont::DemiBold);
        gitBranchLabel_->setFont(branchFont);
    }
    gitBranchLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    gitSyncButton_ = new QToolButton(gitRepoPage_);
    gitSyncButton_->setObjectName(QStringLiteral("gitSyncButton"));
    gitSyncButton_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    gitSyncButton_->setToolTip(tr("Sync Changes"));
    gitSyncButton_->setAutoRaise(true);
    auto* syncMenu = new QMenu(gitSyncButton_);
    auto* pullAction = syncMenu->addAction(tr("Pull"));
    connect(pullAction, &QAction::triggered, this, [this] {
        git_->run({QStringLiteral("pull"), QStringLiteral("--rebase")},
                  QStringLiteral("git pull --rebase"));
    });
    auto* pushAction = syncMenu->addAction(tr("Push"));
    connect(pushAction, &QAction::triggered, this, [this] {
        git_->run({QStringLiteral("push")}, QStringLiteral("git push"));
    });
    auto* fetchAction = syncMenu->addAction(tr("Fetch"));
    connect(fetchAction, &QAction::triggered, this, [this] {
        git_->run({QStringLiteral("fetch"), QStringLiteral("--all")},
                  QStringLiteral("git fetch --all"));
    });
    gitSyncButton_->setMenu(syncMenu);
    gitSyncButton_->setPopupMode(QToolButton::InstantPopup);

    gitMoreButton_ = new QToolButton(gitRepoPage_);
    gitMoreButton_->setObjectName(QStringLiteral("gitMoreButton"));
    gitMoreButton_->setText(QStringLiteral("..."));
    gitMoreButton_->setToolTip(tr("More Git Actions"));
    gitMoreButton_->setAutoRaise(true);
    auto* moreMenu = new QMenu(gitMoreButton_);
    auto* moreStage = moreMenu->addAction(tr("Stage All Changes"));
    connect(moreStage, &QAction::triggered, this, &MainWindow::onGitStageAll);
    auto* moreUnstage = moreMenu->addAction(tr("Unstage All Changes"));
    connect(moreUnstage, &QAction::triggered, this,
            &MainWindow::onGitUnstageAll);
    auto* moreRefresh = moreMenu->addAction(tr("Refresh"));
    connect(moreRefresh, &QAction::triggered, this, &MainWindow::onGitRefresh);
    moreMenu->addSeparator();
    auto* moreBranches = moreMenu->addAction(tr("Branches, Tags, Remotes, Stash..."));
    connect(moreBranches, &QAction::triggered, this, &MainWindow::onGitBranches);
    auto* moreHistory = moreMenu->addAction(tr("History..."));
    connect(moreHistory, &QAction::triggered, this, &MainWindow::onGitLog);
    gitMoreButton_->setMenu(moreMenu);
    gitMoreButton_->setPopupMode(QToolButton::InstantPopup);

    branchRow->addWidget(branchIcon);
    branchRow->addWidget(gitBranchLabel_, 1);
    branchRow->addWidget(gitSyncButton_);
    branchRow->addWidget(gitMoreButton_);
    repoLayout->addLayout(branchRow);

    gitCommitMessage_ = new QPlainTextEdit(gitRepoPage_);
    gitCommitMessage_->setObjectName(QStringLiteral("gitCommitMessage"));
    gitCommitMessage_->setPlaceholderText(
        tr("Message (Ctrl+Enter to commit)"));
    gitCommitMessage_->setFixedHeight(72);
    gitCommitMessage_->setTabChangesFocus(true);
    connect(gitCommitMessage_, &QPlainTextEdit::textChanged, this,
            &MainWindow::updateGitCommitButton);
    auto* commitShortcut =
        new QShortcut(QKeySequence(QStringLiteral("Ctrl+Return")),
                      gitCommitMessage_);
    commitShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(commitShortcut, &QShortcut::activated, this,
            &MainWindow::onGitCommitFromPanel);
    repoLayout->addWidget(gitCommitMessage_);

    // git commit -S. The key itself comes from git's configuration, which the
    // Signing & Auth tab shows; the checkbox only decides per commit, because
    // `commit.gpgsign=true` is a repository-wide choice the IDE should not
    // override silently.
    gitSignCommit_ = new QCheckBox(tr("Sign commit (GPG)"), gitRepoPage_);
    gitSignCommit_->setObjectName(QStringLiteral("gitSignCommit"));
    gitSignCommit_->setToolTip(
        tr("Pass -S to git commit; the signing key is user.signingkey"));
    repoLayout->addWidget(gitSignCommit_);

    gitCommitButton_ = new QPushButton(
        style()->standardIcon(QStyle::SP_DialogApplyButton), tr("Commit"),
        gitRepoPage_);
    gitCommitButton_->setObjectName(QStringLiteral("gitCommitButton"));
    connect(gitCommitButton_, &QPushButton::clicked, this,
            &MainWindow::onGitCommitFromPanel);
    repoLayout->addWidget(gitCommitButton_);

    auto* changesRow = new QHBoxLayout;
    changesRow->setSpacing(4);
    auto* changesLabel = new QLabel(tr("Changes"), gitRepoPage_);
    changesLabel->setObjectName(QStringLiteral("gitSectionLabel"));
    {
        QFont changesFont = changesLabel->font();
        changesFont.setWeight(QFont::DemiBold);
        changesLabel->setFont(changesFont);
    }
    gitStageAllButton_ = new QToolButton(gitRepoPage_);
    gitStageAllButton_->setObjectName(QStringLiteral("gitStageAllButton"));
    gitStageAllButton_->setIcon(
        style()->standardIcon(QStyle::SP_DialogApplyButton));
    gitStageAllButton_->setToolTip(tr("Stage All Changes"));
    gitStageAllButton_->setAutoRaise(true);
    connect(gitStageAllButton_, &QToolButton::clicked, this,
            &MainWindow::onGitStageAll);
    gitUnstageAllButton_ = new QToolButton(gitRepoPage_);
    gitUnstageAllButton_->setObjectName(QStringLiteral("gitUnstageAllButton"));
    gitUnstageAllButton_->setIcon(
        style()->standardIcon(QStyle::SP_DialogResetButton));
    gitUnstageAllButton_->setToolTip(tr("Unstage All Changes"));
    gitUnstageAllButton_->setAutoRaise(true);
    connect(gitUnstageAllButton_, &QToolButton::clicked, this,
            &MainWindow::onGitUnstageAll);
    gitRefreshButton_ = new QToolButton(gitRepoPage_);
    gitRefreshButton_->setObjectName(QStringLiteral("gitRefreshButton"));
    gitRefreshButton_->setIcon(
        style()->standardIcon(QStyle::SP_BrowserReload));
    gitRefreshButton_->setToolTip(tr("Refresh"));
    gitRefreshButton_->setAutoRaise(true);
    connect(gitRefreshButton_, &QToolButton::clicked, this,
            &MainWindow::onGitRefresh);
    changesRow->addWidget(changesLabel);
    changesRow->addStretch(1);
    changesRow->addWidget(gitStageAllButton_);
    changesRow->addWidget(gitUnstageAllButton_);
    changesRow->addWidget(gitRefreshButton_);
    repoLayout->addLayout(changesRow);

    gitChangesTree_ = new QTreeWidget(gitRepoPage_);
    gitChangesTree_->setObjectName(QStringLiteral("gitChangesTree"));
    gitChangesTree_->setHeaderHidden(true);
    gitChangesTree_->setColumnCount(3);
    gitChangesTree_->setRootIsDecorated(true);
    gitChangesTree_->setUniformRowHeights(false);
    gitChangesTree_->setSelectionMode(QAbstractItemView::SingleSelection);
    gitChangesTree_->setContextMenuPolicy(Qt::CustomContextMenu);
    gitChangesTree_->header()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    // The path is the column that carries the information, so it keeps a
    // usable width instead of being squeezed to the narrow default sidebar;
    // a long path scrolls horizontally (with the tooltip still carrying the
    // full absolute path) rather than being elided to "src/...".
    gitChangesTree_->header()->setSectionResizeMode(1, QHeaderView::Interactive);
    gitChangesTree_->header()->resizeSection(1, 260);
    gitChangesTree_->header()->setStretchLastSection(false);
    gitChangesTree_->header()->setSectionResizeMode(2, QHeaderView::Fixed);
    gitChangesTree_->header()->resizeSection(2, 28);
    gitChangesTree_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    connect(gitChangesTree_, &QTreeWidget::itemDoubleClicked, this,
            &MainWindow::onGitChangesItemActivated);
    connect(gitChangesTree_, &QTreeWidget::customContextMenuRequested, this,
            &MainWindow::onGitChangesContextMenu);
    repoLayout->addWidget(gitChangesTree_, 1);
    gitStack_->addWidget(gitRepoPage_);

    updateGitPanelState();
    updateGitCommitButton();
    return gitPanel_;
}

QWidget* MainWindow::createPluginPanel()
{
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("pluginPanel"));
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    // A disabled C++ plugin keeps running until the restart (its dll is
    // mapped into this process), so the panel offers the restart right
    // where the change was made. Hidden until refreshPluginPanel() finds
    // a plugin in that state.
    restartBanner_ = new QWidget(panel);
    restartBanner_->setObjectName(QStringLiteral("pluginRestartBanner"));
    auto* bannerLayout = new QHBoxLayout(restartBanner_);
    bannerLayout->setContentsMargins(10, 8, 10, 8);
    bannerLayout->setSpacing(6);
    auto* bannerLabel =
        new QLabel(tr("A plugin change takes effect after a restart."),
                   restartBanner_);
    bannerLabel->setWordWrap(true);
    restartButton_ = new QPushButton(tr("Restart IDE"), restartBanner_);
    restartButton_->setObjectName(QStringLiteral("pluginRestartButton"));
    restartButton_->setToolTip(
        tr("Close this window and start LightC++ again"));
    connect(restartButton_, &QPushButton::clicked, this,
            [this] { onRestartIde(); });
    bannerLayout->addWidget(bannerLabel, 1);
    bannerLayout->addWidget(restartButton_, 0);
    restartBanner_->hide();
    layout->addWidget(restartBanner_);
    pluginList_ = new QListWidget(panel);
    pluginList_->setObjectName(QStringLiteral("pluginList"));
    pluginList_->setSelectionMode(QAbstractItemView::NoSelection);
    pluginList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    // The activity bar is a fixed 260 px wide. Let the cards adapt to that
    // width instead of growing a horizontal scrollbar: labels wrap, buttons
    // keep their natural size, and the view re-lays the item widgets when it
    // is resized.
    pluginList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pluginList_->setWordWrap(true);
    pluginList_->setResizeMode(QListView::Adjust);
    pluginList_->setUniformItemSizes(false);
    pluginList_->setSpacing(2);
    pluginList_->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(pluginList_);
    return panel;
}

void MainWindow::refreshPluginPanel()
{
    if (pluginList_ == nullptr) {
        return;
    }
    pluginList_->clear();
    const QList<PluginCandidate> candidates = pluginCandidates();
    // Metadata (name / version / publisher) comes from the loaded set;
    // unloaded candidates show their file name instead.
    const auto loadedFor = [this](const PluginCandidate& c)
        -> std::optional<LightCpp::Plugin::PluginManager::Loaded> {
        if (pluginManager_ == nullptr) {
            return std::nullopt;
        }
        for (const auto& entry : pluginManager_->loaded()) {
            if (QDir::fromNativeSeparators(entry.path)
                == QDir::fromNativeSeparators(c.absolutePath)) {
                return entry;
            }
        }
        return std::nullopt;
    };
    // Set when a C++ plugin is disabled but still loaded, or was enabled
    // without being loadable until the next start: the banner then offers
    // the restart that applies the change.
    bool needsRestart = cppReloadPending_;
    for (const PluginCandidate& c : candidates) {
        auto* item = new QListWidgetItem(pluginList_);
        item->setData(Qt::UserRole, c.relPath);
        auto* row = new QWidget;
        auto* layout = new QVBoxLayout(row);
        // Compact vertical rhythm: the activity bar is narrow, so the card
        // gives its height to wrapped text rather than to padding.
        layout->setContentsMargins(8, 6, 8, 6);
        layout->setSpacing(4);
        const std::optional<LightCpp::Plugin::PluginManager::Loaded> entry =
            loadedFor(c);
        if (!c.lua && c.disabled && entry.has_value()) {
            needsRestart = true;
        }
        const QString accessibleName =
            entry.has_value() ? entry->name : c.fileName;
        // The card's text is a child widget, so the list item itself would be
        // unnamed to AT-SPI clients without this role.
        item->setData(Qt::AccessibleTextRole, accessibleName);
        auto* nameLabel = new QLabel(accessibleName, row);
        nameLabel->setObjectName(QStringLiteral("pluginCardTitle"));
        {
            QFont nameFont = nameLabel->font();
            nameFont.setBold(true);
            nameLabel->setFont(nameFont);
        }
        nameLabel->setWordWrap(true);
        nameLabel->setMinimumWidth(0);
        nameLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        if (c.disabled) {
            QFont italic = nameLabel->font();
            italic.setItalic(true);
            nameLabel->setFont(italic);
        }
        layout->addWidget(nameLabel);

        // The tag chips: publisher (when declared), version, the kind the
        // plugin's code came from, and the state for unloaded entries. A long
        // publisher name is elided rather than pushing the card wider than
        // the activity bar.
        auto* tags = new QHBoxLayout;
        tags->setSpacing(4);
        tags->setContentsMargins(0, 0, 0, 0);
        const auto addChip = [&tags, row](const QString& text,
                                          const QColor& background) {
            QString label = text;
            if (label.size() > 14) {
                label = label.left(13) + QStringLiteral("…");
            }
            auto* chip = new QLabel(label, row);
            chip->setToolTip(text);
            chip->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
            chip->setObjectName(QStringLiteral("pluginChipLabel"));
            chip->setAutoFillBackground(true);
            QPalette chipPal = chip->palette();
            chipPal.setColor(QPalette::Window, background);
            chipPal.setColor(QPalette::WindowText, Qt::white);
            chip->setPalette(chipPal);
            QFont chipFont = chip->font();
            chipFont.setPointSizeF(qMax(8.0, chipFont.pointSizeF() - 1.0));
            chip->setFont(chipFont);
            chip->setContentsMargins(6, 1, 6, 1);
            tags->addWidget(chip);
        };
        if (entry.has_value() && !entry->publisher.isEmpty()) {
            addChip(entry->publisher, QColor(107, 114, 128));   // gray
        }
        if (entry.has_value()) {
            addChip(entry->version, QColor(37, 99, 235));       // blue
        }
        addChip(c.lua ? QStringLiteral("Lua") : QStringLiteral("C++"),
                c.lua ? QColor(22, 163, 74)    // green
                      : QColor(217, 119, 6));  // amber
        if (c.disabled) {
            addChip(tr("Disabled"), QColor(100, 100, 100));
        } else if (!entry.has_value()) {
            addChip(tr("Not loaded"), QColor(140, 140, 140));
        }
        // External-access permissions are visible on the card, so the grant
        // shown at install can always be reviewed afterwards.
        const LightCpp::Plugin::PluginManifest manifest =
            LightCpp::Plugin::readPluginManifest(c.absolutePath);
        for (const QString& permission : manifest.permissions) {
            addChip(LightCpp::Plugin::pluginPermissionTitle(permission),
                    LightCpp::Plugin::pluginPermissionIsDangerous(permission)
                        ? QColor(185, 28, 28)    // red: external access
                        : QColor(107, 114, 128));  // gray: network
        }
        tags->addStretch(1);
        layout->addLayout(tags);

        // Actions. Disable is only offered for running plugins; Enable only
        // for disabled ones; Uninstall always. The two share one row with
        // their natural width — the stretch above keeps them right-aligned
        // without squeezing either label.
        auto* actions = new QHBoxLayout;
        actions->setSpacing(6);
        actions->setContentsMargins(0, 0, 0, 0);
        actions->addStretch(1);
        QPushButton* toggle = nullptr;
        if (c.disabled) {
            toggle = new QPushButton(tr("Enable"), row);
            connect(toggle, &QPushButton::clicked, this,
                    [this, relPath = c.relPath] { onPluginEnable(relPath); });
        } else if (entry.has_value()) {
            toggle = new QPushButton(tr("Disable"), row);
            connect(toggle, &QPushButton::clicked, this,
                    [this, relPath = c.relPath] { onPluginDisable(relPath); });
        }
        if (toggle != nullptr) {
            toggle->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
            actions->addWidget(toggle);
        }
        auto* uninstall = new QPushButton(tr("Uninstall"), row);
        uninstall->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        connect(uninstall, &QPushButton::clicked, this,
                [this, relPath = c.relPath] { onPluginUninstall(relPath); });
        actions->addWidget(uninstall);
        layout->addLayout(actions);

        pluginList_->setItemWidget(item, row);
        item->setSizeHint(row->sizeHint());
    }
    if (restartBanner_ != nullptr) {
        restartBanner_->setVisible(needsRestart);
    }
}

OutputPanel::Channel MainWindow::serverLogChannel() const
{
    // An active server's messages belong to the server that is actually
    // running, not to the C/C++ completion preference. Opening a Python file
    // while ccls/libclang is selected for C++ still starts pyright; its
    // diagnostics must land in the server channel titled "pyright Output".
    if (lsp_ != nullptr && !lsp_->launch().id.isEmpty()) {
        if (lsp_->launch().id.compare(QLatin1String("ccls"),
                                      Qt::CaseInsensitive) == 0) {
            return OutputPanel::ChannelCcls;
        }
        return OutputPanel::ChannelServer;
    }
    if (completionBackend_ == QLatin1String("ccls")) {
        return OutputPanel::ChannelCcls;
    }
    if (completionBackend_ == QLatin1String("libclang")) {
        return OutputPanel::ChannelLibClang;
    }
    return OutputPanel::ChannelServer;
}

OutputPanel::Channel MainWindow::serverProcessLogChannel() const
{
    // A message coming FROM the server process must be filed under the server
    // that produced it, not under whatever the completion backend currently
    // says. Routing by the setting sent a dead ccls.exe's parting line to the
    // Clangd Output pane the moment the user switched backends, which made an
    // unrelated crash look like the wrong server's failure.
    // The engine id comes from the plugin that named the server, so it is
    // right even when the executable is a wrapper or was renamed — and it
    // cannot be confused by a path containing "ccls" for another reason.
    if (lsp_->launch().id.compare(QLatin1String("ccls"),
                                  Qt::CaseInsensitive) == 0) {
        return OutputPanel::ChannelCcls;
    }
    return OutputPanel::ChannelServer;
}

void MainWindow::appendLanguageServerLog(const QString& text)
{
    switch (serverLogChannel()) {
    case OutputPanel::ChannelCcls:
        outputPanel_->appendCclsOutput(text);
        break;
    case OutputPanel::ChannelLibClang:
        outputPanel_->appendLibClangOutput(text);
        break;
    default:
        outputPanel_->appendServerLog(text);
        break;
    }
}

void MainWindow::appendServerProcessLog(const QString& text)
{
    switch (serverProcessLogChannel()) {
    case OutputPanel::ChannelCcls:
        outputPanel_->appendCclsOutput(text);
        break;
    default:
        outputPanel_->appendServerLog(text);
        break;
    }
}

void MainWindow::appendLibClangLog(const QString& text)
{
    outputPanel_->appendLibClangOutput(text);
}

QAction* MainWindow::findNamedAction(const QString& id) const
{
    for (QAction* action : findChildren<QAction*>()) {
        if (action->objectName() == id) {
            return action;
        }
    }
    return nullptr;
}

void MainWindow::log(const QString& message)
{
    outputPanel_->appendPluginOutput(message);
}

QString MainWindow::activeEditorPath() const
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        return current->property("path").toString();
    }
    const CodeEditor* editor = currentEditor();
    return editor == nullptr ? QString() : editor->languagePath();
}

QString MainWindow::editorText() const
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        return pluginEditors_.value(current)->text();
    }
    const CodeEditor* editor = currentEditor();
    return editor == nullptr ? QString() : editor->toPlainText();
}

void MainWindow::setEditorText(const QString& text)
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        pluginEditors_.value(current)->setText(text);
        return;
    }
    if (CodeEditor* editor = currentEditor()) {
        editor->setPlainText(text);
    }
}

void MainWindow::insertAtCursor(const QString& text)
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        pluginEditors_.value(current)->insertAtCursor(text);
        return;
    }
    if (CodeEditor* editor = currentEditor()) {
        editor->textCursor().insertText(text);
    }
}

void MainWindow::gotoLine(int line)
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        pluginEditors_.value(current)->gotoLine(line);
        return;
    }
    if (CodeEditor* editor = currentEditor()) {
        const QTextBlock block = editor->document()->findBlockByNumber(line);
        if (!block.isValid()) {
            return;
        }
        QTextCursor cursor = editor->textCursor();
        cursor.setPosition(block.position());
        editor->setTextCursor(cursor);
        editor->centerCursor();
    }
}

bool MainWindow::isActiveEditorModified() const
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        const LightCpp::Plugin::EditorHandle* handle =
            pluginEditors_.value(current);
        return handle != nullptr && handle->isModified();
    }
    const CodeEditor* editor = currentEditor();
    return editor != nullptr && editor->document()->isModified();
}

bool MainWindow::saveActiveEditor(QString* error)
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        LightCpp::Plugin::EditorHandle* handle = pluginEditors_.value(current);
        const QString path = current->property("path").toString();
        if (handle == nullptr || path.isEmpty()) {
            if (error != nullptr) {
                *error = tr("the active buffer has no file path yet");
            }
            return false;
        }
        QString writeError;
        if (!writeFile(path, handle->text().toUtf8(), &writeError)) {
            if (error != nullptr) {
                *error = writeError;
            }
            return false;
        }
        handle->setModified(false);
        emitPluginEvent(QStringLiteral("file.saved"),
                        QJsonObject{{QStringLiteral("path"), path}});
        return true;
    }

    CodeEditor* editor = currentEditor();
    if (editor == nullptr) {
        if (error != nullptr) {
            *error = tr("there is no active editor");
        }
        return false;
    }
    if (editor->filePath().isEmpty()) {
        if (error != nullptr) {
            *error = tr("the active buffer has no file path yet; save it with "
                        "Save As first");
        }
        return false;
    }
    if (!editor->document()->isModified()) {
        return true;
    }
    if (!saveEditorToDisk(editor)) {
        if (error != nullptr) {
            *error = tr("the file could not be written");
        }
        return false;
    }
    return true;
}

QStringList MainWindow::actionIds() const
{
    QStringList ids;
    for (const QAction* action : findChildren<QAction*>()) {
        const QString name = action->objectName();
        if (!name.isEmpty()) {
            ids.append(name);
        }
    }
    return ids;
}

QString MainWindow::actionText(const QString& id) const
{
    const QAction* action = findNamedAction(id);
    return action == nullptr ? QString() : action->text();
}

void MainWindow::setActionText(const QString& id, const QString& text)
{
    if (QAction* action = findNamedAction(id)) {
        action->setText(text);
        // Toolbar buttons in TextBesideIcon mode show the icon text; keep
        // both in step so menus and the toolbar change together.
        action->setIconText(text);
    } else {
        log(tr("Plugin: no action named %1").arg(id));
    }
}

QStringList MainWindow::menuIds() const
{
    QStringList ids;
    for (const QMenu* menu : findChildren<QMenu*>()) {
        const QString name = menu->objectName();
        if (!name.isEmpty()) {
            ids.append(name);
        }
    }
    return ids;
}

QString MainWindow::menuTitle(const QString& id) const
{
    for (const QMenu* menu : findChildren<QMenu*>()) {
        if (menu->objectName() == id) {
            return menu->title();
        }
    }
    return {};
}

void MainWindow::setMenuTitle(const QString& id, const QString& title)
{
    for (QMenu* menu : findChildren<QMenu*>()) {
        if (menu->objectName() == id) {
            menu->setTitle(title);
            return;
        }
    }
    log(tr("Plugin: no menu named %1").arg(id));
}

void MainWindow::registerCommand(const QString& pluginName, const QString& id,
                                 const QString& label, const QString& shortcut,
                                 std::function<void()> callback)
{
    if (pluginsMenu_ == nullptr) {
        pluginsMenu_ = new QMenu(tr("&Plugins"), this);
        pluginsMenu_->setObjectName(QStringLiteral("menuPlugins"));
        // Insert before Help, so plugin commands sit with the other tools.
        const QList<QAction*> menuActions = hostMenuBar_->actions();
        if (!menuActions.isEmpty()) {
            hostMenuBar_->insertMenu(menuActions.last(), pluginsMenu_);
        } else {
            hostMenuBar_->addMenu(pluginsMenu_);
        }
    }
    auto* action = new QAction(label, pluginsMenu_);
    action->setObjectName(QStringLiteral("pluginCommand.%1.%2")
                              .arg(pluginName, id));
    if (!shortcut.isEmpty()) {
        action->setShortcut(QKeySequence(shortcut));
        action->setToolTip(QStringLiteral("%1 (%2)").arg(label, shortcut));
    }
    connect(action, &QAction::triggered, this,
            [callback = std::move(callback)] { callback(); });
    pluginsMenu_->addAction(action);
}

void MainWindow::removePluginCommands(const QString& pluginName)
{
    if (pluginsMenu_ == nullptr || pluginName.isEmpty()) {
        return;
    }
    const QString prefix = QStringLiteral("pluginCommand.%1.").arg(pluginName);
    const QList<QAction*> actions = pluginsMenu_->actions();
    for (QAction* action : actions) {
        if (action->objectName().startsWith(prefix, Qt::CaseInsensitive)) {
            pluginsMenu_->removeAction(action);
            action->deleteLater();
        }
    }
    if (pluginsMenu_->actions().isEmpty()) {
        // No plugin registers a command any more: an empty submenu is worse
        // than none at all, so the Plugins menu itself goes away too.
        if (QAction* menuAction = pluginsMenu_->menuAction()) {
            hostMenuBar_->removeAction(menuAction);
        }
        pluginsMenu_->deleteLater();
        pluginsMenu_ = nullptr;
    }
}

void MainWindow::onRestartIde()
{
    // Deferred to an accepted close so the unsaved-file prompts still run
    // first: a cancelled close keeps this instance and drops the restart
    // with it (closeEvent clears the flag).
    restartPending_ = true;
    close();
}

// ---------------------------------------------------------------------------
// IdeServices: files, settings, window chrome and shell extensions
// ---------------------------------------------------------------------------
void MainWindow::openFile(const QString& path)
{
    if (!path.isEmpty()) {
        openFileInTab(path);
    }
}

void MainWindow::openProject(const QString& descriptorPath)
{
    if (!descriptorPath.isEmpty()) {
        openProjectFile(descriptorPath, true);
    }
}

bool MainWindow::writeFile(const QString& path, const QByteArray& contents,
                           QString* error)
{
    const QFileInfo info(path);
    if (!info.absolutePath().isEmpty()) {
        QDir().mkpath(info.absolutePath());
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    if (file.write(contents) != contents.size() || !file.commit()) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    return true;
}

bool MainWindow::createFile(const QString& path, const QString& text,
                            QString* error)
{
    return writeFile(path, text.toUtf8(), error);
}

bool MainWindow::readFile(const QString& path, QByteArray* contents,
                          QString* error)
{
    if (contents == nullptr) {
        if (error != nullptr) {
            *error = tr("no destination buffer was supplied");
        }
        return false;
    }
    contents->clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    *contents = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    return true;
}

void MainWindow::runProcess(
    const QString& pluginName, const LightCpp::Plugin::ProcessRequest& request,
    std::function<void(const LightCpp::Plugin::ProcessResult&)> done)
{
    LightCpp::Plugin::ProcessResult result;
    if (request.program.trimmed().isEmpty()) {
        result.error = tr("no program was named");
        if (done) {
            done(result);
        }
        return;
    }
    // The manifest is the contract: a plugin that never asked for
    // process.execute does not get to start programs through the host.
    if (pluginManager_ == nullptr
        || !pluginManager_->hasPermission(pluginName,
                                          QStringLiteral("process.execute"))) {
        result.error = tr("plugin \"%1\" did not declare the process.execute "
                          "permission")
                           .arg(pluginName);
        log(tr("Plugin %1: %2").arg(pluginName, result.error));
        if (done) {
            done(result);
        }
        return;
    }

    auto* process = new QProcess(this);
    process->setProgram(request.program);
    process->setArguments(request.arguments);
    if (!request.workingDirectory.isEmpty()) {
        process->setWorkingDirectory(request.workingDirectory);
    }
    if (request.clearEnvironment || !request.environment.isEmpty()) {
        QProcessEnvironment environment =
            request.clearEnvironment ? QProcessEnvironment()
                                     : QProcessEnvironment::systemEnvironment();
        for (const auto& entry : request.environment) {
            if (!entry.first.isEmpty()) {
                environment.insert(entry.first, entry.second);
            }
        }
        process->setProcessEnvironment(environment);
    }

    auto state = std::make_shared<LightCpp::Plugin::ProcessResult>();
    state->started = false;
    auto elapsed = std::make_shared<QElapsedTimer>();
    elapsed->start();
    auto finished = std::make_shared<bool>(false);
    const auto deliver = [process, state, elapsed, finished, done] {
        if (*finished) {
            return;
        }
        *finished = true;
        state->durationMs = elapsed->elapsed();
        process->deleteLater();
        if (done) {
            done(*state);
        }
    };

    const int timeoutMs = std::max(1, request.timeoutMs);
    auto* timer = new QTimer(process);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, process, [process, state] {
        state->timedOut = true;
        // kill() is asynchronous; the finished handler does the delivery, so
        // the callback never fires while the process object is still running.
        process->kill();
    });
    timer->start(timeoutMs);

    connect(process, &QProcess::started, this, [process, state, request] {
        state->started = true;
        if (!request.standardInput.isEmpty()) {
            process->write(request.standardInput);
        }
        process->closeWriteChannel();
    });
    connect(process, &QProcess::errorOccurred, this,
            [process, state, deliver](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    state->error = process->errorString();
                    state->started = false;
                    deliver();
                }
            });
    connect(process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [process, state, request, deliver](int exitCode,
                                               QProcess::ExitStatus status) {
                state->started = true;
                state->exitCode = exitCode;
                state->crashed = status == QProcess::CrashExit
                                 && !state->timedOut;
                state->standardOutput = process->readAllStandardOutput();
                state->standardError = process->readAllStandardError();
                // A program that prints without end is a plugin-visible
                // failure, not a way to exhaust the IDE's memory.
                const int limit = std::max(0, request.outputLimitBytes);
                if (state->standardOutput.size() > limit) {
                    state->standardOutput.truncate(limit);
                    state->standardError.append(
                        "\n[output truncated by the host]\n");
                }
                if (state->standardError.size() > limit) {
                    state->standardError.truncate(limit);
                }
                deliver();
            });

    process->start();
}

QString MainWindow::activeProjectPath() const
{
    return projectRootDirectory();
}

QStringList MainWindow::workspaceFolders() const
{
    const QString root = projectRootDirectory();
    if (root.isEmpty()) {
        return {};
    }
    return {QDir::cleanPath(root)};
}

QString MainWindow::pluginConfigRoot() const
{
    // The same root PluginStorage expects; a plugin appends its own id.
    return LightCpp::Settings::SettingsStore::baseConfigDirectory();
}

QStringList MainWindow::listDirectory(const QString& path) const
{
    const QDir dir(path);
    if (!dir.exists()) {
        return {};
    }
    return dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
                         QDir::Name | QDir::IgnoreCase);
}

void MainWindow::httpRequest(
    const QString& pluginName, const LightCpp::Plugin::HttpRequest& request,
    std::function<void(const LightCpp::Plugin::HttpResponse&)> done)
{
    const auto fail = [done](const QString& message) {
        LightCpp::Plugin::HttpResponse response;
        response.error = message;
        if (done) {
            done(response);
        }
    };

    // Network is a declared capability like process execution: a plugin that
    // never put it in its manifest does not get the host's HTTP stack.
    if (pluginManager_ == nullptr
        || !pluginManager_->hasPermission(pluginName,
                                          QStringLiteral("network"))) {
        const QString message =
            tr("plugin \"%1\" did not declare the network permission")
                .arg(pluginName);
        log(tr("Plugin %1: %2").arg(pluginName, message));
        fail(message);
        return;
    }

    const QUrl url(request.url);
    if (!url.isValid()
        || (url.scheme().compare(QLatin1String("http"), Qt::CaseInsensitive) != 0
            && url.scheme().compare(QLatin1String("https"),
                                    Qt::CaseInsensitive)
                   != 0)) {
        fail(tr("only http and https URLs are supported"));
        return;
    }

    if (network_ == nullptr) {
        network_ = new QNetworkAccessManager(this);
    }
    QNetworkRequest qrequest(url);
    qrequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                          QNetworkRequest::NoLessSafeRedirectPolicy);
    qrequest.setTransferTimeout(std::max(1, request.timeoutMs));
    for (const auto& header : request.headers) {
        if (!header.first.trimmed().isEmpty()) {
            qrequest.setRawHeader(header.first.toUtf8(), header.second.toUtf8());
        }
    }

    const QString method = request.method.trimmed().toUpper();
    QNetworkReply* reply = nullptr;
    if (method.isEmpty() || method == QLatin1String("GET")) {
        reply = network_->get(qrequest);
    } else if (method == QLatin1String("POST")) {
        reply = network_->post(qrequest, request.body);
    } else if (method == QLatin1String("PUT")) {
        reply = network_->put(qrequest, request.body);
    } else if (method == QLatin1String("DELETE")) {
        reply = network_->deleteResource(qrequest);
    } else {
        reply = network_->sendCustomRequest(qrequest, method.toUtf8(),
                                            request.body);
    }
    if (reply == nullptr) {
        fail(tr("the HTTP request could not be created"));
        return;
    }

    auto started = std::make_shared<QElapsedTimer>();
    started->start();
    const int limit = request.maxResponseBytes;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, started, limit, done = std::move(done)] {
                LightCpp::Plugin::HttpResponse response;
                response.durationMs = started->elapsed();
                response.status =
                    reply->attribute(QNetworkRequest::HttpStatusCodeAttribute)
                        .toInt();
                response.body = reply->readAll();
                if (limit > 0 && response.body.size() > limit) {
                    response.body.truncate(limit);
                }
                const QList<QPair<QByteArray, QByteArray>> rawHeaders =
                    reply->rawHeaderPairs();
                for (const auto& header : rawHeaders) {
                    response.headers.append(
                        {QString::fromUtf8(header.first),
                         QString::fromUtf8(header.second)});
                }
                // status == 0 means no HTTP answer at all (DNS, refusal,
                // timeout). A 4xx/5xx keeps its status and body for the
                // plugin to interpret.
                if (response.status == 0) {
                    response.error = reply->errorString();
                    log(tr("Plugin HTTP request failed: %1")
                            .arg(response.error));
                }
                reply->deleteLater();
                if (done) {
                    done(response);
                }
            });
}

// ---------------------------------------------------------------------------
// IdeServices: plugin output channels, tasks, events and side panels
// ---------------------------------------------------------------------------
void MainWindow::appendOutput(const QString& channel, const QString& text)
{
    if (outputPanel_ != nullptr && !channel.trimmed().isEmpty()) {
        outputPanel_->appendPluginChannel(channel, text);
    }
}

void MainWindow::clearOutput(const QString& channel)
{
    if (outputPanel_ != nullptr) {
        outputPanel_->clearPluginChannel(channel.trimmed());
    }
}

int MainWindow::beginTask(const QString& pluginName, const QString& title,
                          std::function<void()> onCancel)
{
    Q_UNUSED(pluginName);
    if (title.trimmed().isEmpty()) {
        return 0;
    }
    const int id = nextPluginTaskId_++;
    PluginTask task;
    task.title = title.trimmed();
    task.onCancel = std::move(onCancel);
    pluginTasks_.insert(id, task);
    currentPluginTaskId_ = id;
    updatePluginTaskUi();
    return id;
}

void MainWindow::reportTaskProgress(int taskId, int percent,
                                    const QString& message)
{
    auto it = pluginTasks_.find(taskId);
    if (it == pluginTasks_.end()) {
        return;
    }
    it->percent = percent < 0 ? -1 : std::min(100, percent);
    if (!message.isEmpty()) {
        it->message = message;
    }
    if (currentPluginTaskId_ == taskId) {
        updatePluginTaskUi();
    }
}

void MainWindow::finishTask(int taskId, bool success, const QString& message)
{
    if (pluginTasks_.remove(taskId) == 0) {
        return;
    }
    if (currentPluginTaskId_ == taskId) {
        currentPluginTaskId_ = pluginTasks_.isEmpty()
                                   ? 0
                                   : pluginTasks_.constBegin().key();
    }
    updatePluginTaskUi();
    if (!message.isEmpty() && statusBar() != nullptr) {
        // A finished task's line is the plugin's own report ("3/10 passed"),
        // so it belongs next to the IDE's other transient status messages
        // rather than in an output channel the user is not looking at.
        statusBar()->showMessage(success ? message
                                         : tr("%1: %2").arg(tr("Failed"), message),
                                 6000);
    }
}

bool MainWindow::isTaskCancelled(int taskId) const
{
    const auto it = pluginTasks_.constFind(taskId);
    return it != pluginTasks_.constEnd() && it->cancelled;
}

void MainWindow::updatePluginTaskUi()
{
    if (pluginTaskWidget_ == nullptr) {
        if (statusBar() == nullptr) {
            return;
        }
        pluginTaskWidget_ = new QWidget(this);
        pluginTaskWidget_->setObjectName(QStringLiteral("pluginTaskBar"));
        auto* layout = new QHBoxLayout(pluginTaskWidget_);
        layout->setContentsMargins(6, 0, 6, 0);
        layout->setSpacing(6);
        pluginTaskLabel_ = new QLabel(pluginTaskWidget_);
        pluginTaskProgress_ = new QProgressBar(pluginTaskWidget_);
        pluginTaskProgress_->setFixedWidth(120);
        pluginTaskProgress_->setTextVisible(false);
        pluginTaskProgress_->setRange(0, 0);
        pluginTaskCancel_ = new QToolButton(pluginTaskWidget_);
        pluginTaskCancel_->setText(tr("Cancel"));
        pluginTaskCancel_->setAutoRaise(true);
        pluginTaskCancel_->setToolTip(tr("Ask the plugin to stop this task"));
        connect(pluginTaskCancel_, &QToolButton::clicked, this, [this] {
            auto it = pluginTasks_.find(currentPluginTaskId_);
            if (it == pluginTasks_.end() || it->cancelled) {
                return;
            }
            it->cancelled = true;
            // The callback is the plugin's own code: it may stop a process or
            // just note the request, and a polling loop sees the flag.
            if (it->onCancel) {
                it->onCancel();
            }
            updatePluginTaskUi();
        });
        layout->addWidget(pluginTaskLabel_);
        layout->addWidget(pluginTaskProgress_);
        layout->addWidget(pluginTaskCancel_);
        statusBar()->addWidget(pluginTaskWidget_);
    }

    const auto current = pluginTasks_.constFind(currentPluginTaskId_);
    if (current == pluginTasks_.constEnd()) {
        pluginTaskWidget_->setVisible(false);
        return;
    }
    pluginTaskWidget_->setVisible(true);
    QString text = current->title;
    if (!current->message.isEmpty()) {
        text += QStringLiteral(" — ") + current->message;
    }
    if (current->percent >= 0) {
        text += QStringLiteral(" %1%").arg(current->percent);
        pluginTaskProgress_->setRange(0, 100);
        pluginTaskProgress_->setValue(current->percent);
    } else {
        pluginTaskProgress_->setRange(0, 0);  // busy indicator
    }
    pluginTaskLabel_->setText(text);
    pluginTaskCancel_->setEnabled(!current->cancelled);
    pluginTaskCancel_->setText(current->cancelled ? tr("Cancelling…")
                                                  : tr("Cancel"));
}

int MainWindow::subscribe(const QString& pluginName, const QString& event,
                          std::function<void(const QJsonObject&)> callback)
{
    // Only the events the host actually emits: subscribing to a typo would
    // otherwise look like "the event never happens".
    static const QStringList knownEvents{
        QStringLiteral("file.saved"),   QStringLiteral("file.opened"),
        QStringLiteral("file.closed"),  QStringLiteral("project.opened"),
        QStringLiteral("build.finished"), QStringLiteral("run.finished"),
        QStringLiteral("editor.activeChanged"),
        QStringLiteral("theme.changed"),
        QStringLiteral("surface.backgroundChanged")};
    if (!knownEvents.contains(event) || !callback) {
        return 0;
    }
    const int id = nextPluginSubscriptionId_++;
    pluginSubscriptions_.insert(id, PluginSubscription{pluginName, event,
                                                       std::move(callback)});
    return id;
}

void MainWindow::unsubscribe(int subscriptionId)
{
    pluginSubscriptions_.remove(subscriptionId);
}

void MainWindow::emitPluginEvent(const QString& event,
                                 const QJsonObject& payload)
{
    if (pluginSubscriptions_.isEmpty()) {
        return;
    }
    // Copy the ids: a callback may unsubscribe itself or another one while it
    // runs, which would invalidate an iterator over the hash.
    const QList<int> ids = pluginSubscriptions_.keys();
    for (int id : ids) {
        const auto it = pluginSubscriptions_.constFind(id);
        if (it == pluginSubscriptions_.constEnd() || it->event != event) {
            continue;
        }
        if (it->callback) {
            it->callback(payload);
        }
    }
}

void MainWindow::showPluginPanel(const QString& pluginName,
                                 const QString& panelId, const QString& title,
                                 const QString& html)
{
    if (pluginName.isEmpty() || panelId.isEmpty()) {
        return;
    }
    const QString key = pluginName + QLatin1Char('/') + panelId;
    QWidget* panel = pluginPanels_.value(key);
    if (panel == nullptr) {
        if (rightTabs_ == nullptr) {
            rightTabs_ = new QTabWidget(this);
            rightTabs_->setObjectName(QStringLiteral("rightTabs"));
            rightTabs_->setDocumentMode(true);
            rightTabs_->setMinimumWidth(160);
            if (mainSplitter_ != nullptr) {
                mainSplitter_->addWidget(rightTabs_);
            }
        }
        auto* browser = new QTextBrowser(rightTabs_);
        browser->setObjectName(
            QStringLiteral("pluginPanel.%1.%2").arg(pluginName, panelId));
        browser->setOpenExternalLinks(false);
        panel = browser;
        pluginPanels_.insert(key, panel);
        rightTabs_->addTab(panel, title.isEmpty() ? pluginName : title);
    } else if (!title.isEmpty()) {
        const int index = rightTabs_->indexOf(panel);
        if (index >= 0 && rightTabs_->tabText(index) != title) {
            rightTabs_->setTabText(index, title);
        }
    }
    if (auto* browser = qobject_cast<QTextBrowser*>(panel);
        browser != nullptr && !html.isEmpty()) {
        browser->setHtml(html);
    }
    rightTabs_->setCurrentWidget(panel);
}

double MainWindow::windowOpacity() const
{
    return hostWindowOpacity_;
}

void MainWindow::setWindowOpacity(double opacity)
{
    const double clamped = qBound(0.1, opacity, 1.0);
    hostWindowOpacity_ = clamped;
    QMainWindow::setWindowOpacity(clamped);
    if (surfaceCompositor_ != nullptr) {
        auto cfg = surfaceCompositor_->configuration();
        cfg.windowOpacity = clamped;
        surfaceCompositor_->setConfiguration(cfg);
    }
    notifyIdeUiExtensionsSurfaceChanged();
    emitPluginEvent(
        QStringLiteral("theme.changed"),
        QJsonObject{
            {QStringLiteral("themeId"),
             LightCpp::App::Theme::loadStore().currentId},
            {QStringLiteral("windowOpacity"), clamped},
            {QStringLiteral("renderMode"),
             LightCpp::Plugin::windowRenderModeToId(windowRenderMode_)},
        });
    update();
}

LightCpp::Plugin::SurfaceRoleStyle
MainWindow::surfaceStyle(LightCpp::Plugin::SurfaceRole role) const
{
    if (surfaceCompositor_ == nullptr) {
        return {};
    }
    return surfaceCompositor_->surfaceStyle(role);
}

void MainWindow::setSurfaceStyle(
    LightCpp::Plugin::SurfaceRole role,
    const LightCpp::Plugin::SurfaceRoleStyle& style)
{
    if (surfaceCompositor_ != nullptr) {
        surfaceCompositor_->setSurfaceStyle(role, style);
    }
    applySurfaceVisuals();
    notifyIdeUiExtensionsSurfaceChanged();
    emitPluginEvent(
        QStringLiteral("surface.backgroundChanged"),
        QJsonObject{
            {QStringLiteral("role"), LightCpp::Plugin::surfaceRoleToId(role)},
            {QStringLiteral("hasCustomBackground"), style.hasCustomVisuals()},
        });
}

QString MainWindow::themeToken(const QString& key) const
{
    const QJsonObject tokens = themeTokens();
    return tokens.value(key).toString();
}

QJsonObject MainWindow::themeTokens() const
{
    const auto store = LightCpp::App::Theme::loadStore();
    return LightCpp::App::Theme::tokenJson(
        LightCpp::App::Theme::tokensFor(store, store.currentId));
}

void MainWindow::repaintSurface(LightCpp::Plugin::SurfaceRole role)
{
    switch (role) {
    case LightCpp::Plugin::SurfaceRole::BottomPanel:
    case LightCpp::Plugin::SurfaceRole::OutputText:
        if (outputPanel_ != nullptr) {
            outputPanel_->update();
        }
        break;
    case LightCpp::Plugin::SurfaceRole::TitleBar:
        if (customTitleBar_ != nullptr) {
            customTitleBar_->update();
        }
        break;
    case LightCpp::Plugin::SurfaceRole::Editor:
    case LightCpp::Plugin::SurfaceRole::LineNumberGutter:
        if (CodeEditor* ed = currentEditor()) {
            ed->update();
        }
        break;
    case LightCpp::Plugin::SurfaceRole::StatusBar:
        if (statusBar() != nullptr) {
            statusBar()->update();
        }
        break;
    default:
        update();
        break;
    }
}

void MainWindow::applySurfaceVisuals()
{
    if (surfaceCompositor_ == nullptr) {
        return;
    }
    const auto store = LightCpp::App::Theme::loadStore();
    windowRenderMode_ = store.renderMode;
    auto cfg = surfaceCompositor_->configuration();
    cfg.renderMode = store.renderMode;
    cfg.windowOpacity = hostWindowOpacity_;
    cfg.enableOsBlur = store.enableOsBlur;
    for (auto it = store.surfaceStyles.constBegin();
         it != store.surfaceStyles.constEnd(); ++it) {
        if (!cfg.styles.contains(it.key())) {
            cfg.styles.insert(it.key(), it.value());
        }
    }
    surfaceCompositor_->setConfiguration(cfg);

    const bool backdropTranslucent =
        (store.renderMode
         == LightCpp::Plugin::WindowRenderMode::BackdropTranslucentContentOpaque);
    setAttribute(Qt::WA_TranslucentBackground, backdropTranslucent);

    if (store.enableOsBlur) {
        const QColor winColor = palette().color(QPalette::Window);
        const bool isDark =
            LightCpp::App::SurfaceCompositor::relativeLuminance(winColor) < 0.4;
        LightCpp::App::SurfaceCompositor::applyOsBlurHint(this, true, isDark);
    }

    if (outputPanel_ != nullptr) {
        const auto outStyle = surfaceCompositor_->effectiveStyle(
            LightCpp::Plugin::SurfaceRole::OutputText);
        outputPanel_->setSurfaceConfiguration(
            backdropTranslucent || outStyle.hasCustomVisuals(),
            LightCpp::App::SurfaceCompositor::parseColorOr(
                outStyle.tintColor, palette().color(QPalette::Base)),
            outStyle.backgroundImage, outStyle.clampedOpacity());
    }
    if (CodeEditor* ed = currentEditor()) {
        const auto gutterStyle = surfaceCompositor_->effectiveStyle(
            LightCpp::Plugin::SurfaceRole::LineNumberGutter);
        ed->setSurfaceConfiguration(
            backdropTranslucent || gutterStyle.hasCustomVisuals(),
            LightCpp::App::SurfaceCompositor::parseColorOr(
                gutterStyle.tintColor, palette().color(QPalette::Window)),
            gutterStyle.clampedOpacity(),
            backdropTranslucent || gutterStyle.hasCustomVisuals());
    }
    update();
}

void MainWindow::updateCustomTitleBarChrome(bool enableFrameless)
{
    if (enableFrameless == framelessModeActive_) {
        return;
    }
    framelessModeActive_ = enableFrameless;
    if (enableFrameless) {
        if (customTitleBar_ == nullptr) {
            customTitleBar_ = new LightCpp::App::CustomTitleBar(this);
            connect(customTitleBar_,
                    &LightCpp::App::CustomTitleBar::minimizeRequested,
                    this, &MainWindow::showMinimized);
            connect(customTitleBar_,
                    &LightCpp::App::CustomTitleBar::maximizeRestoreRequested,
                    this, [this] {
                        isMaximized() ? showNormal() : showMaximized();
                    });
            connect(customTitleBar_,
                    &LightCpp::App::CustomTitleBar::closeRequested,
                    this, &MainWindow::close);
        }
        // Always rebuild the chrome wrapper: after leaving frameless mode the
        // old wrapper is gone, and the title bar and menu bar must be moved
        // into the new one.
        auto* chrome = new QWidget(this);
        chrome->setObjectName(QStringLiteral("framelessChromeWidget"));
        auto* chromeLayout = new QVBoxLayout(chrome);
        chromeLayout->setContentsMargins(0, 0, 0, 0);
        chromeLayout->setSpacing(0);
        chromeLayout->addWidget(customTitleBar_);
        if (QMenuBar* mb = hostMenuBar_) {
            chromeLayout->addWidget(mb);
        }
        setMenuWidget(chrome);
        customTitleBar_->show();
        setWindowFlag(Qt::FramelessWindowHint, true);
        // Changing a window flag hides the window; show it again so enabling
        // the custom title bar does not make the main window disappear.
        show();
    } else {
        // Put the menu bar back where QMainWindow expects it and drop the
        // chrome wrapper; hide (not delete) the title bar, which is reused if
        // the option is enabled again.
        QMenuBar* mb = hostMenuBar_;
        if (mb != nullptr) {
            mb->setParent(this);
        }
        if (customTitleBar_ != nullptr) {
            customTitleBar_->setParent(this);
            customTitleBar_->hide();
        }
        const QPointer<QWidget> oldChrome = menuWidget();
        setMenuWidget(nullptr);
        if (mb != nullptr) {
            setMenuBar(mb);
            mb->setVisible(true);
        }
        if (oldChrome != nullptr && oldChrome != mb
            && oldChrome != customTitleBar_) {
            oldChrome->deleteLater();
        }
        setWindowFlag(Qt::FramelessWindowHint, false);
        show();
    }
}

void MainWindow::notifyIdeUiExtensionsSurfaceChanged()
{
    if (pluginManager_ == nullptr) {
        return;
    }
    const auto store = LightCpp::App::Theme::loadStore();
    LightCpp::Plugin::IdeUiExtension::SurfaceContext ctx;
    ctx.themeId = store.currentId;
    ctx.renderMode = windowRenderMode_;
    ctx.windowOpacity = hostWindowOpacity_;
    for (auto* ext : pluginManager_->ideUiExtensions()) {
        if (ext != nullptr) {
            ext->onSurfaceContextChanged(ctx);
        }
    }
}

void MainWindow::paintEvent(QPaintEvent* event)
{
    if (surfaceCompositor_ != nullptr
        && surfaceCompositor_->hasCustomVisuals(
            LightCpp::Plugin::SurfaceRole::Window)) {
        QPainter painter(this);
        surfaceCompositor_->paintSurface(
            painter, event->rect(), LightCpp::Plugin::SurfaceRole::Window,
            palette().color(QPalette::Window),
            palette().color(QPalette::WindowText));
        return;
    }
    QMainWindow::paintEvent(event);
}

void MainWindow::closePluginPanel(const QString& pluginName,
                                  const QString& panelId)
{
    const QString key = pluginName + QLatin1Char('/') + panelId;
    QWidget* panel = pluginPanels_.take(key);
    if (panel == nullptr || rightTabs_ == nullptr) {
        return;
    }
    const int index = rightTabs_->indexOf(panel);
    if (index >= 0) {
        rightTabs_->removeTab(index);
    }
    panel->deleteLater();
}

namespace {

using PluginEventFn =
    std::function<void(const QString&, const QJsonObject&)>;

QString pluginCellText(const QJsonValue& value)
{
    if (value.isString()) {
        return value.toString();
    }
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    if (value.isDouble()) {
        return QString::number(value.toDouble());
    }
    if (value.isObject()) {
        const QJsonObject object = value.toObject();
        return object.value(QStringLiteral("text")).toString();
    }
    if (value.isNull() || value.isUndefined()) {
        return {};
    }
    return value.toVariant().toString();
}

QJsonArray pluginNodeChildren(const QJsonObject& node)
{
    if (node.value(QStringLiteral("widgets")).isArray()) {
        return node.value(QStringLiteral("widgets")).toArray();
    }
    if (node.value(QStringLiteral("children")).isArray()) {
        return node.value(QStringLiteral("children")).toArray();
    }
    return {};
}

QWidget* createPluginNode(const QJsonObject& node, QWidget* parent,
                          const PluginEventFn& dispatch,
                          const QString& pluginName);

void addPluginChildren(QLayout* layout, QWidget* parent,
                       const QJsonArray& children, const PluginEventFn& dispatch,
                       const QString& pluginName)
{
    auto* box = qobject_cast<QBoxLayout*>(layout);
    auto* form = qobject_cast<QFormLayout*>(layout);
    for (const QJsonValue& value : children) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject child = value.toObject();
        const QString childType =
            child.value(QStringLiteral("type")).toString().toLower();
        if (childType == QLatin1String("spacer")
            || childType == QLatin1String("stretch")) {
            if (box != nullptr) {
                box->addStretch(child.value(QStringLiteral("factor"))
                                    .toInt(1));
            }
            continue;
        }
        QWidget* widget = createPluginNode(child, parent, dispatch, pluginName);
        if (widget == nullptr) {
            continue;
        }
        if (form != nullptr) {
            const QString label = child.value(QStringLiteral("label")).toString();
            if (label.isEmpty()) {
                form->addRow(widget);
            } else {
                form->addRow(label, widget);
            }
        } else if (box != nullptr) {
            box->addWidget(widget, child.value(QStringLiteral("stretch"))
                                       .toInt(0));
        }
    }
}

QWidget* createPluginNode(const QJsonObject& node, QWidget* parent,
                          const PluginEventFn& dispatch,
                          const QString& pluginName)
{
    const QString type =
        node.value(QStringLiteral("type")).toString().toLower();
    const QString id = node.value(QStringLiteral("id")).toString();
    const auto configure = [&](QWidget* widget) {
        if (widget == nullptr) {
            return;
        }
        if (!id.isEmpty()) {
            widget->setObjectName(id);
        }
        if (node.contains(QStringLiteral("enabled"))) {
            widget->setEnabled(
                node.value(QStringLiteral("enabled")).toBool(true));
        }
        if (node.contains(QStringLiteral("visible"))) {
            widget->setVisible(
                node.value(QStringLiteral("visible")).toBool(true));
        }
        if (node.contains(QStringLiteral("tooltip"))) {
            widget->setToolTip(
                node.value(QStringLiteral("tooltip")).toString());
        }
        if (node.contains(QStringLiteral("minimumWidth"))) {
            widget->setMinimumWidth(
                node.value(QStringLiteral("minimumWidth")).toInt());
        }
        if (!pluginName.isEmpty()) {
            widget->setProperty("pluginName", pluginName);
        }
    };
    const QJsonObject safeNode = node;
    const auto actionOf = [safeNode](const QString& fallback) {
        const QString action =
            safeNode.value(QStringLiteral("action")).toString();
        return action.isEmpty() ? fallback : action;
    };
    const auto basePayload = [id](const QString& specific) {
        QJsonObject payload;
        payload.insert(QStringLiteral("id"), id);
        payload.insert(QStringLiteral("type"), specific);
        return payload;
    };

    if (type == QLatin1String("row") || type == QLatin1String("hbox")
        || type == QLatin1String("horizontal")) {
        auto* container = new QWidget(parent);
        auto* layout = new QHBoxLayout(container);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        addPluginChildren(layout, container, pluginNodeChildren(node), dispatch,
                          pluginName);
        configure(container);
        return container;
    }
    if (type == QLatin1String("column") || type == QLatin1String("vbox")
        || type == QLatin1String("vertical")) {
        auto* container = new QWidget(parent);
        auto* layout = new QVBoxLayout(container);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        addPluginChildren(layout, container, pluginNodeChildren(node), dispatch,
                          pluginName);
        configure(container);
        return container;
    }
    if (type == QLatin1String("form")) {
        auto* container = new QWidget(parent);
        auto* layout = new QFormLayout(container);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        addPluginChildren(layout, container, pluginNodeChildren(node), dispatch,
                          pluginName);
        configure(container);
        return container;
    }
    if (type == QLatin1String("group")) {
        auto* group = new QGroupBox(
            node.value(QStringLiteral("title")).toString(), parent);
        auto* layout = new QVBoxLayout(group);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);
        addPluginChildren(layout, group, pluginNodeChildren(node), dispatch,
                          pluginName);
        configure(group);
        return group;
    }
    if (type == QLatin1String("button")) {
        auto* button = new QPushButton(
            node.value(QStringLiteral("text")).toString(), parent);
        configure(button);
        QObject::connect(button, &QPushButton::clicked, button,
                [dispatch, id, actionOf, basePayload] {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload = basePayload(QStringLiteral("button"));
                    payload.insert(QStringLiteral("value"), true);
                    dispatch(actionOf(QStringLiteral("click")), payload);
                });
        return button;
    }
    if (type == QLatin1String("input") || type == QLatin1String("lineedit")
        || type == QLatin1String("textinput")) {
        auto* edit = new QLineEdit(parent);
        edit->setText(node.value(QStringLiteral("text")).toString());
        if (edit->text().isEmpty()) {
            edit->setText(node.value(QStringLiteral("value")).toVariant()
                              .toString());
        }
        edit->setPlaceholderText(
            node.value(QStringLiteral("placeholder")).toString());
        if (node.value(QStringLiteral("password")).toBool(false)) {
            edit->setEchoMode(QLineEdit::Password);
        }
        configure(edit);
        QObject::connect(edit, &QLineEdit::textChanged, edit,
                [dispatch, id, actionOf, basePayload](const QString& text) {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload = basePayload(QStringLiteral("input"));
                    payload.insert(QStringLiteral("value"), text);
                    dispatch(actionOf(QStringLiteral("change")), payload);
                });
        return edit;
    }
    if (type == QLatin1String("textarea")
        || type == QLatin1String("textedit")
        || type == QLatin1String("multiline")) {
        auto* edit = new QPlainTextEdit(parent);
        edit->setPlainText(node.value(QStringLiteral("text")).toString());
        edit->setReadOnly(node.value(QStringLiteral("readOnly")).toBool(false));
        configure(edit);
        QObject::connect(edit, &QPlainTextEdit::textChanged, edit,
                [edit, dispatch, id, actionOf, basePayload] {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload =
                        basePayload(QStringLiteral("textarea"));
                    payload.insert(QStringLiteral("value"),
                                   edit->toPlainText());
                    dispatch(actionOf(QStringLiteral("change")), payload);
                });
        return edit;
    }
    if (type == QLatin1String("checkbox")) {
        auto* check =
            new QCheckBox(node.value(QStringLiteral("text")).toString(), parent);
        check->setChecked(node.value(QStringLiteral("checked")).toBool(false));
        configure(check);
        QObject::connect(check, &QCheckBox::toggled, check,
                [dispatch, id, actionOf, basePayload](bool checked) {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload =
                        basePayload(QStringLiteral("checkbox"));
                    payload.insert(QStringLiteral("value"), checked);
                    dispatch(actionOf(QStringLiteral("change")), payload);
                });
        return check;
    }
    if (type == QLatin1String("combo") || type == QLatin1String("select")
        || type == QLatin1String("combobox")) {
        auto* combo = new QComboBox(parent);
        const QJsonArray items = node.value(QStringLiteral("items")).toArray();
        for (const QJsonValue& itemValue : items) {
            if (itemValue.isObject()) {
                const QJsonObject item = itemValue.toObject();
                combo->addItem(
                    item.value(QStringLiteral("text")).toString(),
                    item.value(QStringLiteral("value")).toVariant());
            } else {
                combo->addItem(itemValue.toString());
            }
        }
        if (node.contains(QStringLiteral("selectedIndex"))) {
            combo->setCurrentIndex(
                node.value(QStringLiteral("selectedIndex")).toInt());
        } else if (node.contains(QStringLiteral("value"))) {
            const QJsonValue wanted = node.value(QStringLiteral("value"));
            int index = combo->findData(wanted.toVariant());
            if (index < 0) {
                index = combo->findText(wanted.toString());
            }
            if (index >= 0) {
                combo->setCurrentIndex(index);
            }
        }
        configure(combo);
        QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                combo, [combo, dispatch, id, actionOf, basePayload](int index) {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload =
                        basePayload(QStringLiteral("combo"));
                    payload.insert(QStringLiteral("index"), index);
                    payload.insert(
                        QStringLiteral("value"),
                        combo->currentData().isValid()
                            ? combo->currentData().toString()
                            : combo->currentText());
                    payload.insert(QStringLiteral("text"),
                                   combo->currentText());
                    dispatch(actionOf(QStringLiteral("change")), payload);
                });
        return combo;
    }
    if (type == QLatin1String("spin") || type == QLatin1String("number")
        || type == QLatin1String("integer")) {
        auto* spin = new QSpinBox(parent);
        spin->setRange(node.value(QStringLiteral("min")).toInt(0),
                       node.value(QStringLiteral("max")).toInt(999999));
        spin->setValue(node.value(QStringLiteral("value")).toInt());
        spin->setSingleStep(
            std::max(1, node.value(QStringLiteral("step")).toInt(1)));
        configure(spin);
        QObject::connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), spin,
                [dispatch, id, actionOf, basePayload](int value) {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload =
                        basePayload(QStringLiteral("spin"));
                    payload.insert(QStringLiteral("value"), value);
                    dispatch(actionOf(QStringLiteral("change")), payload);
                });
        return spin;
    }
    if (type == QLatin1String("double") || type == QLatin1String("float")) {
        auto* spin = new QDoubleSpinBox(parent);
        spin->setRange(node.value(QStringLiteral("min")).toDouble(0.0),
                       node.value(QStringLiteral("max")).toDouble(999999.0));
        spin->setValue(node.value(QStringLiteral("value")).toDouble());
        configure(spin);
        QObject::connect(spin,
                QOverload<double>::of(&QDoubleSpinBox::valueChanged), spin,
                [dispatch, id, actionOf, basePayload](double value) {
                    if (!dispatch) {
                        return;
                    }
                    QJsonObject payload =
                        basePayload(QStringLiteral("double"));
                    payload.insert(QStringLiteral("value"), value);
                    dispatch(actionOf(QStringLiteral("change")), payload);
                });
        return spin;
    }
    if (type == QLatin1String("table")) {
        const QJsonArray columns =
            node.value(QStringLiteral("columns")).toArray();
        const QJsonArray rows = node.value(QStringLiteral("rows")).toArray();
        int columnCount = static_cast<int>(columns.size());
        for (const QJsonValue& rowValue : rows) {
            columnCount = std::max(
                columnCount,
                static_cast<int>(rowValue.toArray().size()));
        }
        auto* table = new QTableWidget(static_cast<int>(rows.size()),
                                       columnCount, parent);
        QStringList headers;
        for (const QJsonValue& column : columns) {
            if (column.isObject()) {
                headers.append(column.toObject()
                                   .value(QStringLiteral("text"))
                                   .toString());
            } else {
                headers.append(column.toString());
            }
        }
        table->setHorizontalHeaderLabels(headers);
        for (int row = 0; row < rows.size(); ++row) {
            const QJsonArray values = rows.at(row).toArray();
            for (int column = 0; column < values.size(); ++column) {
                table->setItem(row, column,
                               new QTableWidgetItem(
                                   pluginCellText(values.at(column))));
            }
        }
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->horizontalHeader()->setStretchLastSection(true);
        configure(table);
        const auto rowPayload = [table, id, basePayload](int row, int column) {
            QJsonObject payload = basePayload(QStringLiteral("table"));
            payload.insert(QStringLiteral("row"), row);
            payload.insert(QStringLiteral("column"), column);
            QJsonArray values;
            for (int i = 0; i < table->columnCount(); ++i) {
                QTableWidgetItem* item = table->item(row, i);
                values.append(item != nullptr ? item->text() : QString());
            }
            payload.insert(QStringLiteral("values"), values);
            if (column >= 0 && column < table->columnCount()) {
                QTableWidgetItem* item = table->item(row, column);
                payload.insert(QStringLiteral("value"),
                               item != nullptr ? item->text() : QString());
            } else {
                payload.insert(QStringLiteral("value"), QString());
            }
            return payload;
        };
        QObject::connect(table, &QTableWidget::cellClicked, table,
                [dispatch, actionOf, rowPayload](int row, int column) {
                    if (dispatch) {
                        dispatch(actionOf(QStringLiteral("select")),
                             rowPayload(row, column));
                    }
                });
        QObject::connect(table, &QTableWidget::cellDoubleClicked, table,
                [dispatch, rowPayload](int row, int column) {
                    if (dispatch) {
                        dispatch(QStringLiteral("activate"),
                             rowPayload(row, column));
                    }
                });
        return table;
    }
    if (type == QLatin1String("tree")) {
        const QJsonArray columns =
            node.value(QStringLiteral("columns")).toArray();
        QStringList headers;
        for (const QJsonValue& column : columns) {
            if (column.isObject()) {
                headers.append(column.toObject()
                                   .value(QStringLiteral("text"))
                                   .toString());
            } else {
                headers.append(column.toString());
            }
        }
        const int columnCount = std::max(1, static_cast<int>(headers.size()));
        auto* tree = new QTreeWidget(parent);
        if (!headers.isEmpty()) {
            tree->setHeaderLabels(headers);
        }
        std::function<void(QTreeWidgetItem*, const QJsonArray&)> addItems =
            [&](QTreeWidgetItem* parentItem, const QJsonArray& nodes) {
                for (const QJsonValue& itemValue : nodes) {
                    if (!itemValue.isObject()) {
                        continue;
                    }
                    const QJsonObject itemObject = itemValue.toObject();
                    QJsonArray values =
                        itemObject.value(QStringLiteral("values")).toArray();
                    if (values.isEmpty()) {
                        values.append(
                            itemObject.value(QStringLiteral("text")));
                    }
                    QStringList texts;
                    for (int column = 0; column < columnCount; ++column) {
                        texts.append(column < values.size()
                                         ? pluginCellText(values.at(column))
                                         : QString());
                    }
                    auto* item = parentItem == nullptr
                                     ? new QTreeWidgetItem(tree, texts)
                                     : new QTreeWidgetItem(parentItem, texts);
                    item->setExpanded(
                        itemObject.value(QStringLiteral("expanded"))
                            .toBool(false));
                    addItems(item,
                             itemObject.value(QStringLiteral("children"))
                                 .toArray());
                }
            };
        addItems(nullptr,
                 node.value(QStringLiteral("roots")).isArray()
                     ? node.value(QStringLiteral("roots")).toArray()
                     : node.value(QStringLiteral("items")).toArray());
        tree->expandAll();
        configure(tree);
        const auto itemPayload = [tree, id, basePayload](
                                     QTreeWidgetItem* item, int column) {
            QJsonObject payload = basePayload(QStringLiteral("tree"));
            payload.insert(QStringLiteral("column"), column);
            payload.insert(QStringLiteral("value"),
                           item != nullptr ? item->text(column) : QString());
            payload.insert(QStringLiteral("text"),
                           item != nullptr ? item->text(0) : QString());
            QJsonArray values;
            if (item != nullptr) {
                for (int i = 0; i < tree->columnCount(); ++i) {
                    values.append(item->text(i));
                }
            }
            payload.insert(QStringLiteral("values"), values);
            return payload;
        };
        QObject::connect(tree, &QTreeWidget::itemClicked, tree,
                [dispatch, actionOf, itemPayload](QTreeWidgetItem* item,
                                              int column) {
                    if (dispatch) {
                        dispatch(actionOf(QStringLiteral("select")),
                             itemPayload(item, column));
                    }
                });
        QObject::connect(tree, &QTreeWidget::itemDoubleClicked, tree,
                [dispatch, itemPayload](QTreeWidgetItem* item, int column) {
                    if (dispatch) {
                        dispatch(QStringLiteral("activate"),
                             itemPayload(item, column));
                    }
                });
        return tree;
    }
    if (type == QLatin1String("html")
        || type == QLatin1String("browser")) {
        auto* browser = new QTextBrowser(parent);
        browser->setOpenExternalLinks(false);
        browser->setHtml(node.value(QStringLiteral("html")).toString(
            node.value(QStringLiteral("text")).toString()));
        configure(browser);
        return browser;
    }
    if (type == QLatin1String("separator")) {
        auto* line = new QFrame(parent);
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Sunken);
        configure(line);
        return line;
    }
    if (type == QLatin1String("progress")) {
        auto* progress = new QProgressBar(parent);
        progress->setRange(node.value(QStringLiteral("min")).toInt(0),
                           node.value(QStringLiteral("max")).toInt(100));
        progress->setValue(node.value(QStringLiteral("value")).toInt(0));
        configure(progress);
        return progress;
    }
    // Default: a label (also covers type="label" / "text").
    auto* label = new QLabel(parent);
    label->setText(node.value(QStringLiteral("text")).toString());
    label->setWordWrap(node.value(QStringLiteral("wrap")).toBool(true));
    if (node.value(QStringLiteral("selectable")).toBool(false)) {
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    }
    configure(label);
    return label;
}

class DeclarativeSettingsPageProvider final
    : public LightCpp::Plugin::SettingsPageProvider {
public:
    DeclarativeSettingsPageProvider(
        QString title, std::function<QWidget*()> factory)
        : title_(std::move(title)), factory_(std::move(factory))
    {
    }
    [[nodiscard]] QString title() const override { return title_; }
    QWidget* createSettingsPage(QWidget* parent) override
    {
        QWidget* page = factory_ ? factory_() : nullptr;
        if (page != nullptr && parent != nullptr) {
            page->setParent(parent);
        }
        return page;
    }

private:
    QString title_;
    std::function<QWidget*()> factory_;
};

}  // namespace

QWidget* MainWindow::buildPluginWidget(const QJsonObject& spec,
                                       const PluginUiEventCallback& onEvent)
{
    const PluginEventFn dispatch = onEvent;
    if (!spec.contains(QStringLiteral("type"))
        && !spec.contains(QStringLiteral("widgets"))
        && !spec.contains(QStringLiteral("children"))
        && spec.contains(QStringLiteral("html"))) {
        auto* browser = new QTextBrowser;
        browser->setOpenExternalLinks(false);
        browser->setHtml(spec.value(QStringLiteral("html")).toString());
        return browser;
    }
    if (spec.contains(QStringLiteral("type"))
        && !spec.contains(QStringLiteral("widgets"))
        && !spec.contains(QStringLiteral("children"))) {
        return createPluginNode(spec, nullptr, dispatch, QString());
    }
    auto* root = new QWidget;
    const bool horizontal =
        spec.value(QStringLiteral("orientation")).toString()
                == QLatin1String("horizontal")
        || spec.value(QStringLiteral("layout")).toString()
               == QLatin1String("row");
    QBoxLayout* layout = nullptr;
    if (horizontal) {
        layout = new QHBoxLayout(root);
    } else {
        layout = new QVBoxLayout(root);
    }
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);
    addPluginChildren(layout, root, pluginNodeChildren(spec), dispatch,
                      QString());
    if (spec.value(QStringLiteral("html")).isString()
        && pluginNodeChildren(spec).isEmpty()) {
        auto* browser = new QTextBrowser(root);
        browser->setOpenExternalLinks(false);
        browser->setHtml(spec.value(QStringLiteral("html")).toString());
        layout->addWidget(browser);
    }
    return root;
}

QString MainWindow::showPluginWidgetPanel(
    const QString& pluginName, const QString& panelId, const QString& title,
    const QJsonObject& spec, PluginUiEventCallback onEvent)
{
    if (pluginName.isEmpty() || panelId.isEmpty()) {
        return {};
    }
    const QString panelKey = pluginName + QLatin1Char('/') + panelId;
    const QString recordKey =
        pluginName + QStringLiteral("|panel|") + panelId;
    if (QWidget* existing = pluginPanels_.take(panelKey);
        existing != nullptr) {
        if (rightTabs_ != nullptr) {
            const int index = rightTabs_->indexOf(existing);
            if (index >= 0) {
                rightTabs_->removeTab(index);
            }
        }
        existing->deleteLater();
    }
    pluginWidgets_.remove(recordKey);
    if (rightTabs_ == nullptr) {
        rightTabs_ = new QTabWidget(this);
        rightTabs_->setObjectName(QStringLiteral("rightTabs"));
        rightTabs_->setDocumentMode(true);
        rightTabs_->setMinimumWidth(160);
        if (mainSplitter_ != nullptr) {
            mainSplitter_->addWidget(rightTabs_);
        }
    }
    auto* wrapper = new QWidget(rightTabs_);
    wrapper->setObjectName(
        QStringLiteral("pluginPanel.%1.%2").arg(pluginName, panelId));
    auto* layout = new QVBoxLayout(wrapper);
    layout->setContentsMargins(0, 0, 0, 0);
    QWidget* content = buildPluginWidget(spec, onEvent);
    if (spec.value(QStringLiteral("scroll")).toBool(false)) {
        auto* area = new QScrollArea(wrapper);
        area->setWidgetResizable(true);
        area->setWidget(content);
        layout->addWidget(area);
    } else if (content != nullptr) {
        layout->addWidget(content);
    }
    pluginPanels_.insert(panelKey, wrapper);
    rightTabs_->addTab(wrapper, title.isEmpty() ? pluginName : title);
    rightTabs_->setCurrentWidget(wrapper);
    PluginWidgetRecord record;
    record.pluginName = pluginName;
    record.kind = QStringLiteral("panel");
    record.title = title;
    record.widget = wrapper;
    record.spec = spec;
    record.onEvent = onEvent;
    pluginWidgets_.insert(recordKey, record);
    return QStringLiteral("pluginPanel.%1.%2").arg(pluginName, panelId);
}

QString MainWindow::registerPluginSidebarPanel(
    const QString& pluginName, const QString& id, const QString& title,
    const QString& area, const QJsonObject& spec,
    PluginUiEventCallback onEvent)
{
    if (pluginName.isEmpty() || id.isEmpty()) {
        return {};
    }
    QWidget* panel = buildPluginWidget(spec, onEvent);
    if (panel == nullptr) {
        return {};
    }
    panel->setObjectName(
        QStringLiteral("pluginSidebar.%1.%2").arg(pluginName, id));
    const QString placement = area.toLower();
    if (placement == QLatin1String("right")) {
        if (rightTabs_ == nullptr) {
            rightTabs_ = new QTabWidget(this);
            rightTabs_->setObjectName(QStringLiteral("rightTabs"));
            rightTabs_->setDocumentMode(true);
            rightTabs_->setMinimumWidth(160);
            if (mainSplitter_ != nullptr) {
                mainSplitter_->addWidget(rightTabs_);
            }
        }
        rightTabs_->addTab(panel, title.isEmpty() ? id : title);
        rightTabs_->setCurrentWidget(panel);
    } else if (placement == QLatin1String("bottom")) {
        if (bottomTabs_ == nullptr) {
            bottomTabs_ = new QTabWidget(this);
            bottomTabs_->setObjectName(QStringLiteral("bottomTabs"));
            bottomTabs_->setDocumentMode(true);
            bottomTabs_->setMinimumHeight(80);
            if (outerSplitter_ != nullptr) {
                outerSplitter_->addWidget(bottomTabs_);
            }
        }
        bottomTabs_->addTab(panel, title.isEmpty() ? id : title);
        bottomTabs_->setCurrentWidget(panel);
    } else if (sideTabs_ != nullptr) {
        sideTabs_->addPage(QIcon(), title.isEmpty() ? id : title, panel,
                           QStringLiteral("pluginSidebar.%1.%2")
                               .arg(pluginName, id));
        sideTabs_->setCurrentWidget(panel);
        sideTabs_->setPanelVisible(true);
    }
    PluginWidgetRecord record;
    record.pluginName = pluginName;
    record.kind = QStringLiteral("sidebar");
    record.title = title;
    record.widget = panel;
    record.spec = spec;
    record.onEvent = onEvent;
    pluginWidgets_.insert(
        pluginName + QStringLiteral("|sidebar|") + id, record);
    return QStringLiteral("pluginSidebar.%1.%2").arg(pluginName, id);
}

QString MainWindow::registerPluginSettingsPage(
    const QString& pluginName, const QString& id, const QString& title,
    const QJsonObject& spec, PluginUiEventCallback onEvent)
{
    if (pluginName.isEmpty() || id.isEmpty()) {
        return {};
    }
    PluginWidgetRecord record;
    record.pluginName = pluginName;
    record.kind = QStringLiteral("settings");
    record.title = title;
    record.spec = spec;
    record.onEvent = onEvent;
    pluginWidgets_.insert(
        pluginName + QStringLiteral("|settings|") + id, record);
    return QStringLiteral("pluginSettings.%1.%2").arg(pluginName, id);
}

QString MainWindow::registerPluginStatusBarWidget(
    const QString& pluginName, const QString& id, const QString& area,
    const QJsonObject& spec, PluginUiEventCallback onEvent)
{
    if (pluginName.isEmpty() || id.isEmpty() || statusBar() == nullptr) {
        return {};
    }
    QWidget* widget = buildPluginWidget(spec, onEvent);
    if (widget == nullptr) {
        return {};
    }
    widget->setObjectName(
        QStringLiteral("pluginStatusBar.%1.%2").arg(pluginName, id));
    if (area.compare(QLatin1String("left"), Qt::CaseInsensitive) == 0) {
        statusBar()->addWidget(widget);
    } else {
        statusBar()->addPermanentWidget(widget);
    }
    PluginWidgetRecord record;
    record.pluginName = pluginName;
    record.kind = QStringLiteral("status");
    record.title = id;
    record.widget = widget;
    record.spec = spec;
    record.onEvent = onEvent;
    pluginWidgets_.insert(
        pluginName + QStringLiteral("|status|") + id, record);
    return QStringLiteral("pluginStatusBar.%1.%2").arg(pluginName, id);
}

QString MainWindow::registerPluginEditorTopBar(
    const QString& pluginName, const QString& id, const QJsonObject& spec,
    PluginUiEventCallback onEvent)
{
    if (pluginName.isEmpty() || id.isEmpty() || editorTopBarArea_ == nullptr) {
        return {};
    }
    QWidget* widget = buildPluginWidget(spec, onEvent);
    if (widget == nullptr) {
        return {};
    }
    widget->setObjectName(
        QStringLiteral("pluginEditorTopBar.%1.%2").arg(pluginName, id));
    if (auto* layout =
            qobject_cast<QVBoxLayout*>(editorTopBarArea_->layout());
        layout != nullptr) {
        layout->addWidget(widget);
    }
    editorTopBarArea_->setVisible(true);
    PluginWidgetRecord record;
    record.pluginName = pluginName;
    record.kind = QStringLiteral("editorTopBar");
    record.title = id;
    record.widget = widget;
    record.spec = spec;
    record.onEvent = onEvent;
    pluginWidgets_.insert(
        pluginName + QStringLiteral("|editorTopBar|") + id, record);
    return QStringLiteral("pluginEditorTopBar.%1.%2").arg(pluginName, id);
}

QString MainWindow::registerPluginMenuBar(
    const QString& pluginName, const QString& id, const QString& title,
    const QString& beforeMenuId, const QJsonObject& spec,
    std::function<void(const QString&)> onAction)
{
    if (pluginName.isEmpty() || id.isEmpty()) {
        return {};
    }
    const QString objectName =
        QStringLiteral("pluginMenu.%1.%2").arg(pluginName, id);
    auto* menu = new QMenu(title.isEmpty() ? id : title, this);
    menu->setObjectName(objectName);
    const QJsonArray items = spec.value(QStringLiteral("items")).toArray();
    for (const QJsonValue& itemValue : items) {
        if (!itemValue.isObject()) {
            continue;
        }
        const QJsonObject item = itemValue.toObject();
        if (item.value(QStringLiteral("separator")).toBool(false)
            || item.value(QStringLiteral("type")).toString()
                   == QLatin1String("separator")) {
            menu->addSeparator();
            continue;
        }
        const QString itemId =
            item.value(QStringLiteral("id")).toString();
        auto* action = menu->addAction(
            item.value(QStringLiteral("label")).toString(
                item.value(QStringLiteral("text")).toString()));
        if (!itemId.isEmpty()) {
            action->setObjectName(
                QStringLiteral("pluginCommand.%1.%2").arg(pluginName, itemId));
        }
        const QString shortcut =
            item.value(QStringLiteral("shortcut")).toString();
        if (!shortcut.isEmpty()) {
            action->setShortcut(QKeySequence(shortcut));
        }
        action->setToolTip(item.value(QStringLiteral("tooltip")).toString());
        action->setCheckable(item.value(QStringLiteral("checkable")).toBool(false));
        action->setChecked(item.value(QStringLiteral("checked")).toBool(false));
        action->setEnabled(item.value(QStringLiteral("enabled")).toBool(true));
        if (onAction) {
            connect(action, &QAction::triggered, menu,
                    [onAction, itemId] { onAction(itemId); });
        }
    }
    QAction* before = nullptr;
    for (QAction* existing : hostMenuBar_->actions()) {
        if (!beforeMenuId.isEmpty()
            && existing->objectName() == beforeMenuId) {
            before = existing;
            break;
        }
    }
    if (before == nullptr && !beforeMenuId.isEmpty()) {
        for (QAction* existing : hostMenuBar_->actions()) {
            QMenu* candidate = existing->menu();
            if (candidate != nullptr
                && candidate->objectName() == beforeMenuId) {
                before = existing;
                break;
            }
        }
    }
    if (before == nullptr) {
        for (QAction* existing : hostMenuBar_->actions()) {
            QMenu* candidate = existing->menu();
            if (candidate != nullptr
                && candidate->objectName() == QLatin1String("menuHelp")) {
                before = existing;
                break;
            }
        }
    }
    if (before != nullptr) {
        hostMenuBar_->insertMenu(before, menu);
    } else {
        hostMenuBar_->addMenu(menu);
    }
    PluginWidgetRecord record;
    record.pluginName = pluginName;
    record.kind = QStringLiteral("menubar");
    record.title = title;
    record.widget = menu;
    record.spec = spec;
    pluginWidgets_.insert(
        pluginName + QStringLiteral("|menubar|") + id, record);
    return objectName;
}

void MainWindow::registerPluginSettingsSchema(const QString& pluginName,
                                              const QJsonObject& schema)
{
    if (pluginName.isEmpty() || schema.isEmpty()) {
        return;
    }
    pluginSettingsSchemasJson_.insert(pluginName, schema);
}

void MainWindow::removePluginUi(const QString& pluginName)
{
    if (pluginName.isEmpty()) {
        return;
    }
    const QList<QString> keys = pluginWidgets_.keys();
    for (const QString& key : keys) {
        const PluginWidgetRecord record = pluginWidgets_.value(key);
        if (record.pluginName != pluginName) {
            continue;
        }
        QWidget* widget = record.widget;
        if (record.kind == QLatin1String("panel")) {
            if (rightTabs_ != nullptr && widget != nullptr) {
                const int index = rightTabs_->indexOf(widget);
                if (index >= 0) {
                    rightTabs_->removeTab(index);
                }
            }
            const QString panelKey =
                pluginName + QLatin1Char('/')
                + key.mid(key.lastIndexOf(QLatin1Char('|')) + 1);
            if (pluginPanels_.value(panelKey) == widget) {
                pluginPanels_.remove(panelKey);
            }
            if (widget != nullptr) {
                widget->deleteLater();
            }
        } else if (record.kind == QLatin1String("sidebar")) {
            bool removedTab = false;
            if (rightTabs_ != nullptr && widget != nullptr) {
                const int index = rightTabs_->indexOf(widget);
                if (index >= 0) {
                    rightTabs_->removeTab(index);
                    removedTab = true;
                }
            }
            if (!removedTab && bottomTabs_ != nullptr && widget != nullptr) {
                const int index = bottomTabs_->indexOf(widget);
                if (index >= 0) {
                    bottomTabs_->removeTab(index);
                    removedTab = true;
                }
            }
            if (!removedTab && sideTabs_ != nullptr && widget != nullptr) {
                const int index = sideTabs_->indexOf(widget);
                if (index >= 0) {
                    if (QToolButton* button = sideTabs_->button(index)) {
                        button->hide();
                    }
                    widget->hide();
                }
            }
            if (removedTab && widget != nullptr) {
                widget->deleteLater();
            }
        } else if (record.kind == QLatin1String("status")) {
            if (statusBar() != nullptr && widget != nullptr) {
                statusBar()->removeWidget(widget);
                widget->deleteLater();
            }
        } else if (record.kind == QLatin1String("editorTopBar")) {
            if (widget != nullptr) {
                if (editorTopBarArea_ != nullptr
                    && editorTopBarArea_->layout() != nullptr) {
                    editorTopBarArea_->layout()->removeWidget(widget);
                }
                widget->deleteLater();
            }
        } else if (record.kind == QLatin1String("menubar")) {
            if (auto* menu = qobject_cast<QMenu*>(widget); menu != nullptr) {
                hostMenuBar_->removeAction(menu->menuAction());
                menu->deleteLater();
            }
        }
        pluginWidgets_.remove(key);
    }
    // Any plain HTML panels opened by the plugin.
    const QString prefix = pluginName + QLatin1Char('/');
    const QList<QString> panelKeys = pluginPanels_.keys();
    for (const QString& key : panelKeys) {
        if (!key.startsWith(prefix)) {
            continue;
        }
        QWidget* panel = pluginPanels_.take(key);
        if (panel == nullptr) {
            continue;
        }
        if (rightTabs_ != nullptr) {
            const int index = rightTabs_->indexOf(panel);
            if (index >= 0) {
                rightTabs_->removeTab(index);
            }
        }
        panel->deleteLater();
    }
    if (editorTopBarArea_ != nullptr
        && editorTopBarArea_->layout() != nullptr
        && editorTopBarArea_->layout()->count() == 0) {
        editorTopBarArea_->setVisible(false);
    }
    pluginSettingsSchemasJson_.remove(pluginName);
}

void MainWindow::downloadFile(const QString& url, const QString& targetPath,
                              std::function<void(bool, const QString&)> done)
{
    if (network_ == nullptr) {
        network_ = new QNetworkAccessManager(this);
    }
    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = network_->get(request);
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, targetPath, done = std::move(done)] {
                const QByteArray payload = reply->readAll();
                QString error;
                bool ok = reply->error() == QNetworkReply::NoError;
                if (!ok) {
                    error = reply->errorString();
                } else if (!writeFile(targetPath, payload, &error)) {
                    ok = false;
                }
                if (ok) {
                    log(tr("Downloaded %1 to %2")
                            .arg(reply->url().toString(),
                                 QDir::toNativeSeparators(targetPath)));
                } else {
                    log(tr("Download failed: %1").arg(error));
                }
                reply->deleteLater();
                if (done) {
                    done(ok, error);
                }
            });
}

QString MainWindow::toolsDirectory() const
{
    const QString dir =
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("tools"));
    QDir().mkpath(dir);
    return dir;
}

void MainWindow::ensureNotificationCenter()
{
    if (notificationCenter_ != nullptr) {
        return;
    }
    notificationCenter_ = new LightCpp::App::NotificationCenter(this, this);
    connect(notificationCenter_, &LightCpp::App::NotificationCenter::actionRequested,
            this, &MainWindow::runNotificationAction);
    connect(notificationCenter_,
            &LightCpp::App::NotificationCenter::activeCountChanged, this,
            [this] {
                if (statusNotifications_ == nullptr) {
                    return;
                }
                const int active = notificationCenter_->activeCount();
                statusNotifications_->setText(
                    active > 0 ? tr("Notifications (%1)").arg(active)
                               : tr("Notifications"));
            });
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    return QMainWindow::eventFilter(watched, event);
}

namespace {

/// The files a drag carries that the IDE can open: local files (not
/// folders) from a URL list. A URL the desktop cannot map to a local path
/// (an http link, say) is not a file to open.
QStringList droppedFiles(const QMimeData* mime)
{
    QStringList files;
    if (mime == nullptr || !mime->hasUrls()) {
        return files;
    }
    for (const QUrl& url : mime->urls()) {
        if (!url.isLocalFile()) {
            continue;
        }
        const QString path = url.toLocalFile();
        if (!path.isEmpty() && QFileInfo(path).isFile()) {
            files.append(path);
        }
    }
    return files;
}

}  // namespace

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (event != nullptr && !droppedFiles(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        return;
    }
    if (event != nullptr) {
        event->ignore();
    }
}

void MainWindow::dragMoveEvent(QDragMoveEvent* event)
{
    if (event != nullptr && !droppedFiles(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        return;
    }
    if (event != nullptr) {
        event->ignore();
    }
}

void MainWindow::dropEvent(QDropEvent* event)
{
    if (event == nullptr) {
        return;
    }
    const QStringList files = droppedFiles(event->mimeData());
    if (files.isEmpty()) {
        event->ignore();
        return;
    }
    event->acceptProposedAction();
    // Each dropped file opens in its own tab; the last one ends up in front.
    for (const QString& path : files) {
        openFileInTab(QDir::cleanPath(path));
    }
    activateWindow();
}

void MainWindow::showNotification(
    const QString& pluginName, const LightCpp::Plugin::Notification& notification)
{
    ensureNotificationCenter();
    notificationCenter_->post(pluginName, notification);
}

void MainWindow::runNotificationAction(
    const QString& pluginName,
    const LightCpp::Plugin::NotificationAction& action)
{
    using Kind = LightCpp::Plugin::NotificationAction::Kind;
    switch (action.kind) {
    case Kind::Command: {
        const QString id =
            QStringLiteral("pluginCommand.%1.%2").arg(pluginName, action.payload);
        for (QAction* candidate : findChildren<QAction*>()) {
            if (candidate->objectName() == id) {
                candidate->trigger();
                return;
            }
        }
        log(tr("Plugin: no command named %1").arg(action.payload));
        return;
    }
    case Kind::Settings:
        openSettingsPage(action.payload);
        return;
    case Kind::Html:
        openPluginPage(pluginName, action.label, action.payload);
        return;
    case Kind::Url: {
        const QString text = action.confirmation.isEmpty()
            ? tr("Open this link in your browser?\n\n%1").arg(action.payload)
            : action.confirmation;
        if (QMessageBox::question(this, tr("Open external link"), text,
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No)
            == QMessageBox::Yes) {
            QDesktopServices::openUrl(QUrl(action.payload));
        }
        return;
    }
    case Kind::Download:
        // downloadTool() asks for the location; the prompt below is the
        // "do you want to download anything at all" confirmation.
        if (QMessageBox::question(
                this, tr("Download tool"),
                action.confirmation.isEmpty()
                    ? tr("Download %1?").arg(action.payload)
                    : action.confirmation,
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            == QMessageBox::Yes) {
            downloadTool(action.payload, action.suggestedFileName, nullptr);
        }
        return;
    case Kind::RunInstaller: {
        const QString text = action.confirmation.isEmpty()
            ? tr("Run this program?\n\n%1").arg(action.payload)
            : action.confirmation;
        if (QMessageBox::question(this, tr("Run external program"), text,
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No)
            != QMessageBox::Yes) {
            return;
        }
        if (!QProcess::startDetached(action.payload, {})) {
            QMessageBox::warning(this, tr("Run external program"),
                                 tr("Could not start %1").arg(action.payload));
        }
        return;
    }
    }
}

void MainWindow::openPluginPage(const QString& pluginName, const QString& title,
                                const QString& html)
{
    QDialog dialog(this);
    dialog.setWindowTitle(title.isEmpty() ? pluginName : title);
    dialog.resize(680, 520);
    auto* layout = new QVBoxLayout(&dialog);
    auto* browser = new QTextBrowser(&dialog);
    browser->setOpenExternalLinks(false);
    browser->setHtml(html);
    connect(browser, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
        if (QMessageBox::question(this, tr("Open external link"),
                                  tr("Open this link in your browser?\n\n%1")
                                      .arg(url.toString()),
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No)
            == QMessageBox::Yes) {
            QDesktopServices::openUrl(url);
        }
    });
    layout->addWidget(browser);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::openExternalUrl(const QString& url)
{
    if (url.isEmpty()) {
        return;
    }
    if (QMessageBox::question(this, tr("Open external link"),
                              tr("Open this link in your browser?\n\n%1").arg(url),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No)
        == QMessageBox::Yes) {
        QDesktopServices::openUrl(QUrl(url));
    }
}

void MainWindow::downloadTool(
    const QString& url, const QString& suggestedFileName,
    std::function<void(bool, const QString&)> done)
{
    QString fileName = suggestedFileName;
    if (fileName.isEmpty()) {
        fileName = QFileInfo(QUrl(url).path()).fileName();
    }
    if (fileName.isEmpty()) {
        fileName = QStringLiteral("tool");
    }
    const QString suggested =
        QDir(toolsDirectory()).filePath(fileName);
    const QString target = QFileDialog::getSaveFileName(
        this, tr("Save downloaded tool"), suggested,
        tr("All files (*)"));
    if (target.isEmpty()) {
        if (done) {
            done(false, tr("Cancelled"));
        }
        return;
    }
    downloadFile(url, target, std::move(done));
}

QJsonObject MainWindow::settingsDocument(const QString& type) const
{
    if (settings_ == nullptr) {
        return {};
    }
    if (type == QLatin1String("preferences")) {
        return LightCpp::Settings::toJson(settings_->preferences());
    }
    if (type == QLatin1String("defaults")) {
        return LightCpp::Settings::toJson(settings_->defaults());
    }
    if (type == QLatin1String("kits")) {
        QJsonArray documents;
        for (const auto& kit : settings_->kits()) {
            documents.append(LightCpp::Settings::toJson(kit));
        }
        return QJsonObject{{QStringLiteral("type"), type},
                           {QStringLiteral("documents"), documents}};
    }
    if (type == QLatin1String("toolchains")) {
        QJsonArray documents;
        for (const auto& toolchain : settings_->toolchains()) {
            documents.append(LightCpp::Settings::toJson(toolchain));
        }
        return QJsonObject{{QStringLiteral("type"), type},
                           {QStringLiteral("documents"), documents}};
    }
    return {};
}

bool MainWindow::updateSettingsDocument(const QString& type, const QString& id,
                                        const QJsonObject& patch,
                                        QString* error)
{
    const QString path = QDir(LightCpp::Settings::SettingsStore::
                                  baseConfigDirectory())
                             .filePath(type + QStringLiteral(".json"));
    const QJsonDocument existing =
        QJsonDocument::fromJson(readDocumentBytes(path));
    const bool multiDocument =
        type == QLatin1String("kits") || type == QLatin1String("toolchains");

    QJsonDocument document;
    if (multiDocument) {
        QJsonArray documents = existing.isArray() ? existing.array()
                                                  : QJsonArray();
        bool replaced = false;
        for (int i = 0; i < documents.size(); ++i) {
            QJsonObject entry = documents.at(i).toObject();
            if (!id.isEmpty() && entry.value(QStringLiteral("id")).toString() == id) {
                for (auto it = patch.begin(); it != patch.end(); ++it) {
                    entry.insert(it.key(), it.value());
                }
                documents.replace(i, entry);
                replaced = true;
                break;
            }
        }
        if (!replaced && !id.isEmpty()) {
            QJsonObject entry = patch;
            entry.insert(QStringLiteral("id"), id);
            if (!entry.contains(QStringLiteral("type"))) {
                entry.insert(QStringLiteral("type"), type);
            }
            documents.append(entry);
        }
        document = QJsonDocument(documents);
    } else {
        QJsonObject object = existing.isObject() ? existing.object() : QJsonObject();
        for (auto it = patch.begin(); it != patch.end(); ++it) {
            object.insert(it.key(), it.value());
        }
        if (!object.contains(QStringLiteral("type"))) {
            object.insert(QStringLiteral("type"), type);
        }
        document = QJsonDocument(object);
    }

    if (!LightCpp::Settings::SettingsStore::writeDocument(path, document)) {
        if (error != nullptr) {
            *error = tr("cannot write %1").arg(QDir::toNativeSeparators(path));
        }
        return false;
    }
    if (settings_ != nullptr) {
        settings_->reload();
        applyPreferences();
        // The theme repaints at once. The translator is left alone: removing
        // it here would leave the open window half-translated, because Qt
        // cannot retranslate widgets that are already built. A new language
        // is installed by main() on the next start.
        LightCpp::App::Theme::applyStored(qobject_cast<QApplication*>(
            QApplication::instance()));
        if (type == QLatin1String("preferences")) {
            reportPendingLanguageChange();
        }
    }
    updateWindowTitle();
    return true;
}

namespace {

QString rawPreferencesPath()
{
    return QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
        .filePath(QStringLiteral("preferences.json"));
}

QJsonObject readRawPreferences()
{
    QFile file(rawPreferencesPath());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (document.isArray()) {
        for (const QJsonValue& value : document.array()) {
            const QJsonObject object = value.toObject();
            if (object.value(QStringLiteral("type")).toString()
                == QLatin1String("preferences")) {
                return object;
            }
        }
        return {};
    }
    return document.isObject() ? document.object() : QJsonObject{};
}

bool writeRawPreferences(const QJsonObject& object)
{
    QJsonObject document = object;
    if (!document.contains(QStringLiteral("type"))) {
        document.insert(QStringLiteral("type"), QStringLiteral("preferences"));
    }
    QDir().mkpath(QFileInfo(rawPreferencesPath()).absolutePath());
    return LightCpp::Settings::SettingsStore::writeDocument(
        rawPreferencesPath(), QJsonDocument(document));
}

}  // namespace

QStringList MainWindow::settingKeys() const
{
    QStringList keys;
    LightCpp::Plugin::detail::collectSettingKeys(
        settingsDocument(QStringLiteral("preferences")), QString(), keys);
    LightCpp::Plugin::detail::collectSettingKeys(readRawPreferences(),
                                                 QString(), keys);
    keys.removeDuplicates();
    keys.sort();
    return keys;
}

QString MainWindow::settingValue(const QString& key) const
{
    QJsonValue value = LightCpp::Plugin::detail::valueAtSettingPath(
        settingsDocument(QStringLiteral("preferences")), key);
    if (value.isUndefined()) {
        value = LightCpp::Plugin::detail::valueAtSettingPath(
            readRawPreferences(), key);
    }
    return value.isUndefined()
               ? QString()
               : LightCpp::Plugin::detail::compactPluginJson(value);
}

bool MainWindow::settingIsSet(const QString& key) const
{
    return !LightCpp::Plugin::detail::valueAtSettingPath(
                readRawPreferences(), key)
                .isUndefined();
}

bool MainWindow::setSettingValue(const QString& key, const QString& jsonValue)
{
    QJsonValue value;
    if (!LightCpp::Plugin::detail::parsePluginJsonValue(jsonValue, &value)
        || !LightCpp::Plugin::detail::isWritableSettingPath(key)) {
        log(tr("Plugin: refused to write setting %1").arg(key));
        return false;
    }
    QJsonObject document = readRawPreferences();
    if (!LightCpp::Plugin::detail::setAtSettingPath(document, key, value)) {
        return false;
    }
    if (!writeRawPreferences(document)) {
        log(tr("Plugin: cannot write preferences for setting %1").arg(key));
        return false;
    }
    if (settings_ != nullptr) {
        settings_->reload();
        applyPreferences();
    }
    return true;
}

bool MainWindow::clearSettingValue(const QString& key)
{
    if (!LightCpp::Plugin::detail::isWritableSettingPath(key)) {
        log(tr("Plugin: refused to clear setting %1").arg(key));
        return false;
    }
    QJsonObject document = readRawPreferences();
    LightCpp::Plugin::detail::removeAtSettingPath(document, key);
    if (!writeRawPreferences(document)) {
        log(tr("Plugin: cannot write preferences for setting %1").arg(key));
        return false;
    }
    if (settings_ != nullptr) {
        settings_->reload();
        applyPreferences();
    }
    return true;
}

void MainWindow::setWindowTitleSuffix(const QString& suffix)
{
    // The plugin interface promises that a suffix reaches the title bar
    // (separated by " — "); an empty string clears it. Compare before
    // re-composing so setting the same suffix twice does not churn the
    // window manager.
    if (windowTitleSuffix_ == suffix) {
        return;
    }
    windowTitleSuffix_ = suffix;
    updateWindowTitle();
}

void MainWindow::setMenuVisible(const QString& id, bool visible)
{
    for (QMenu* menu : findChildren<QMenu*>()) {
        if (menu->objectName() != id) {
            continue;
        }
        menu->menuAction()->setVisible(visible);
        return;
    }
    log(tr("Plugin: no menu named %1").arg(id));
}

QStringList MainWindow::chooseOpenFiles(const QString& title,
                                        const QString& filter)
{
    if (pluginManager_ != nullptr) {
        if (auto* provider = pluginManager_->fileDialogProvider()) {
            return provider->openFiles(this, title, filter);
        }
    }
    return QFileDialog::getOpenFileNames(this, title, QString(), filter);
}

QString MainWindow::chooseSaveFile(const QString& title,
                                   const QString& suggestedPath,
                                   const QString& filter)
{
    if (pluginManager_ != nullptr) {
        if (auto* provider = pluginManager_->fileDialogProvider()) {
            return provider->saveFile(this, title, suggestedPath, filter);
        }
    }
    return QFileDialog::getSaveFileName(this, title, suggestedPath, filter);
}

QString MainWindow::chooseDirectory(const QString& title,
                                    const QString& startDirectory)
{
    if (pluginManager_ != nullptr) {
        if (auto* provider = pluginManager_->fileDialogProvider()) {
            return provider->openDirectory(this, title, startDirectory);
        }
    }
    return QFileDialog::getExistingDirectory(this, title, startDirectory);
}

void MainWindow::updateWindowTitle()
{
    // The rules live in LightCpp::App::WindowTitle::compose():
    //   <file> - <project> - LightC++ IDE   (a file of the open project)
    //   <file> - LightC++ IDE              (a file outside any project,
    //                                       or an Untitled buffer)
    //   LightC++ IDE                       (the start page)
    // The project name only appears for a saved file inside the project: an
    // unsaved Untitled buffer or the start page never shows it.
    const QString project = projectKind_ != ProjectKind::None
                                ? projectDisplayName()
                                : QString();
    const QString root = project.isEmpty() ? QString() : projectRootDirectory();
    QString fileName;
    QString filePath;
    if (const CodeEditor* editor = currentEditor()) {
        filePath = editor->filePath();
        if (!filePath.isEmpty()) {
            fileName = QFileInfo(filePath).fileName();
        } else if (const int index = tabWidget_->indexOf(editor); index >= 0) {
            fileName = tabWidget_->tabText(index);
            if (fileName.endsWith(QChar(0x25CF))) {
                fileName = fileName.left(fileName.length() - 2).trimmed();
            }
        }
    } else if (QWidget* page = tabWidget_->currentWidget();
               page != nullptr && !pluginEditors_.contains(page)
               && page != startupTab_) {
        // A plugin-owned editor showing a saved file.
        filePath = page->property("path").toString();
        if (!filePath.isEmpty()) {
            fileName = QFileInfo(filePath).fileName();
        }
    }
    const bool isSavedFile = !filePath.isEmpty();
    const bool belongs = isSavedFile && !root.isEmpty()
                         && LightCpp::App::WindowTitle::isInsideProject(
                             filePath, root);
    QString appName = tr("LightC++ IDE");
    QString titleSubtitle;
    if (pluginManager_ != nullptr) {
        if (auto* titleProvider = pluginManager_->titleBarContent()) {
            const QString pluginTitle = titleProvider->title();
            if (!pluginTitle.isEmpty()) {
                appName = pluginTitle;
            }
            titleSubtitle = titleProvider->currentSubtitle();
        }
    }
    const QString fullSuffix = !windowTitleSuffix_.isEmpty()
                                   ? windowTitleSuffix_
                                   : titleSubtitle;
    const QString composed = LightCpp::App::WindowTitle::compose(
        fileName, project, belongs, isSavedFile, appName, fullSuffix);
    setWindowTitle(composed);
    if (customTitleBar_ != nullptr) {
        customTitleBar_->setTitleText(appName, titleSubtitle);
    }
}

void MainWindow::installPluginUiExtensions()
{
    if (uiExtensionsInstalled_ || pluginManager_ == nullptr) {
        return;
    }
    uiExtensionsInstalled_ = true;

    // --- editor-top bar ----------------------------------------------------
    // Directly above the tab bar, in the editor column: this is the strip a
    // judging plugin uses for its own menus, buttons and progress line.
    bool hasEditorTopBar = false;
    // priority() is an ordering hint: lower goes first, ties keep load order.
    QList<LightCpp::Plugin::EditorTopBarProvider*> topBars =
        pluginManager_->editorTopBarProviders();
    std::stable_sort(topBars.begin(), topBars.end(),
                     [](const auto* a, const auto* b) {
                         return (a == nullptr ? 0 : a->priority())
                                < (b == nullptr ? 0 : b->priority());
                     });
    for (LightCpp::Plugin::EditorTopBarProvider* provider : topBars) {
        if (provider == nullptr || editorTopBarArea_ == nullptr) {
            continue;
        }
        QWidget* bar = provider->createEditorTopBar(editorTopBarArea_);
        if (bar == nullptr) {
            continue;
        }
        bar->setObjectName(
            QStringLiteral("pluginEditorTopBar.%1").arg(provider->id()));
        editorTopBarArea_->layout()->addWidget(bar);
        hasEditorTopBar = true;
    }
    if (editorTopBarArea_ != nullptr) {
        editorTopBarArea_->setVisible(hasEditorTopBar);
    }

    // --- side panels ------------------------------------------------------
    for (LightCpp::Plugin::SidebarPanelProvider* provider :
         pluginManager_->sidebarPanelProviders()) {
        if (provider == nullptr) {
            continue;
        }
        QWidget* panel = provider->createPanel(this);
        if (panel == nullptr) {
            continue;
        }
        switch (provider->area()) {
        case LightCpp::Plugin::SidebarArea::Left:
            sideTabs_->addPage(QIcon(), provider->title(), panel);
            break;
        case LightCpp::Plugin::SidebarArea::Right:
            if (rightTabs_ == nullptr) {
                rightTabs_ = new QTabWidget(this);
                rightTabs_->setObjectName(QStringLiteral("rightTabs"));
                rightTabs_->setDocumentMode(true);
                rightTabs_->setMinimumWidth(160);
                if (mainSplitter_ != nullptr) {
                    mainSplitter_->addWidget(rightTabs_);
                }
            }
            rightTabs_->addTab(panel, provider->title());
            break;
        case LightCpp::Plugin::SidebarArea::Bottom:
            if (bottomTabs_ == nullptr) {
                bottomTabs_ = new QTabWidget(this);
                bottomTabs_->setObjectName(QStringLiteral("bottomTabs"));
                bottomTabs_->setDocumentMode(true);
                bottomTabs_->setMinimumHeight(80);
                if (outerSplitter_ != nullptr) {
                    outerSplitter_->addWidget(bottomTabs_);
                }
            }
            bottomTabs_->addTab(panel, provider->title());
            break;
        }
    }

    // --- menus ------------------------------------------------------------
    for (LightCpp::Plugin::MenuBarProvider* provider :
         pluginManager_->menuBarProviders()) {
        if (provider == nullptr || provider->menuId().isEmpty()) {
            continue;
        }
        auto* menu = new QMenu(provider->title(), this);
        menu->setObjectName(provider->menuId());
        const QList<QAction*> existing = hostMenuBar_->actions();
        QAction* before = nullptr;
        if (!provider->beforeMenuId().isEmpty()) {
            for (QAction* action : existing) {
                if (action->objectName() == provider->beforeMenuId()) {
                    before = action;
                    break;
                }
            }
        }
        if (before == nullptr && !existing.isEmpty()) {
            before = existing.last();  // before Help
        }
        if (before != nullptr) {
            hostMenuBar_->insertMenu(before, menu);
        } else {
            hostMenuBar_->addMenu(menu);
        }
        provider->populateMenu(menu, this);
    }

    // --- menu-bar buttons -------------------------------------------------
    // A plain clickable item next to the menus (no dropdown): the "Submit"
    // button a judging plugin needs. Inserted before Help like plugin menus.
    const auto insertBeforeHelp = [this](QAction* action) {
        for (QAction* existing : hostMenuBar_->actions()) {
            if (existing->objectName() == QLatin1String("menuHelp")) {
                hostMenuBar_->insertAction(existing, action);
                return;
            }
        }
        hostMenuBar_->addAction(action);
    };
    for (LightCpp::Plugin::MenuBarActionProvider* provider :
         pluginManager_->menuBarActionProviders()) {
        if (provider == nullptr) {
            continue;
        }
        for (const LightCpp::Plugin::MenuBarAction& spec :
             provider->menuBarActions()) {
            if (spec.id.isEmpty() || spec.text.isEmpty()) {
                continue;
            }
            auto* action = new QAction(spec.text, this);
            action->setObjectName(
                QStringLiteral("pluginMenuBarAction.%1").arg(spec.id));
            action->setToolTip(spec.tooltip);
            action->setCheckable(spec.checkable);
            action->setChecked(spec.checkable && spec.checked);
            connect(action, &QAction::triggered, this,
                    [provider, id = spec.id] {
                        provider->triggerMenuBarAction(id);
                    });
            insertBeforeHelp(action);
        }
    }

    // --- status bar -------------------------------------------------------
    // A plugin widget joins the IDE's own status bar: left for messages that
    // belong to the active editor, right (permanent) for plugin-global state.
    QList<LightCpp::Plugin::StatusBarProvider*> statusProviders =
        pluginManager_->statusBarProviders();
    std::stable_sort(statusProviders.begin(), statusProviders.end(),
                     [](const auto* a, const auto* b) {
                         return (a == nullptr ? 0 : a->priority())
                                < (b == nullptr ? 0 : b->priority());
                     });
    for (LightCpp::Plugin::StatusBarProvider* provider : statusProviders) {
        if (provider == nullptr || statusBar() == nullptr) {
            continue;
        }
        QWidget* widget = provider->createStatusBarWidget(statusBar());
        if (widget == nullptr) {
            continue;
        }
        widget->setObjectName(
            QStringLiteral("pluginStatusBar.%1").arg(provider->id()));
        if (provider->area() == LightCpp::Plugin::StatusBarArea::Left) {
            statusBar()->addWidget(widget);
        } else {
            statusBar()->addPermanentWidget(widget);
        }
    }

    // --- unified IdeUiExtension contributions (API-04 / UI-06) ------------
    const auto themeStore = LightCpp::App::Theme::loadStore();
    bool wantsFrameless = themeStore.useCustomTitleBar;
    if (auto* titleProvider = pluginManager_->titleBarContent()) {
        if (titleProvider->prefersFramelessTitleBar()) {
            wantsFrameless = true;
        }
    }
    updateCustomTitleBarChrome(wantsFrameless);
    if (customTitleBar_ != nullptr) {
        customTitleBar_->clearExtensionWidgets();
        if (auto* titleProvider = pluginManager_->titleBarContent()) {
            customTitleBar_->setAccessoryWidget(
                titleProvider->createAccessoryWidget(customTitleBar_));
        }
    }
    LightCpp::Plugin::IdeUiExtension::SurfaceContext surfaceCtx;
    surfaceCtx.themeId = themeStore.currentId;
    surfaceCtx.renderMode = windowRenderMode_;
    surfaceCtx.windowOpacity = hostWindowOpacity_;
    for (auto* ext : pluginManager_->ideUiExtensions()) {
        if (ext == nullptr) {
            continue;
        }
        switch (ext->area()) {
        case LightCpp::Plugin::IdeUiExtension::Area::TitleBar:
            if (customTitleBar_ != nullptr) {
                surfaceCtx.role = LightCpp::Plugin::SurfaceRole::TitleBar;
                surfaceCtx.surfaceStyle = surfaceStyle(surfaceCtx.role);
                if (QWidget* w = ext->createWidgetForSurface(customTitleBar_,
                                                             surfaceCtx)) {
                    customTitleBar_->addExtensionWidget(w);
                }
            }
            break;
        case LightCpp::Plugin::IdeUiExtension::Area::BottomBar:
            if (bottomTabs_ == nullptr) {
                bottomTabs_ = new QTabWidget(this);
                bottomTabs_->setObjectName(QStringLiteral("bottomTabs"));
                bottomTabs_->setDocumentMode(true);
                if (outerSplitter_ != nullptr) {
                    outerSplitter_->addWidget(bottomTabs_);
                }
            }
            surfaceCtx.role = LightCpp::Plugin::SurfaceRole::BottomPanel;
            surfaceCtx.surfaceStyle = surfaceStyle(surfaceCtx.role);
            if (QWidget* w = ext->createWidgetForSurface(bottomTabs_,
                                                         surfaceCtx)) {
                bottomTabs_->addTab(w, ext->label());
            }
            break;
        case LightCpp::Plugin::IdeUiExtension::Area::StatusBar:
            if (statusBar() != nullptr) {
                surfaceCtx.role = LightCpp::Plugin::SurfaceRole::StatusBar;
                surfaceCtx.surfaceStyle = surfaceStyle(surfaceCtx.role);
                if (QWidget* w = ext->createWidgetForSurface(statusBar(),
                                                             surfaceCtx)) {
                    statusBar()->addPermanentWidget(w);
                }
            }
            break;
        default:
            break;
        }
    }
    applySurfaceVisuals();
}

void MainWindow::onNewProject()
{
    struct Choice {
        enum class Kind { Creator, Template };
        Kind kind = Kind::Creator;
        LightCpp::Plugin::ProjectCreator* creator = nullptr;
        LightCpp::Plugin::ProjectTemplate creatorTemplate;
        LightCpp::Plugin::ProjectTemplateDefinition definition;
        QString name;
        QString description;
        QString defaultName;
        QString language;
        QStringList platforms;
        QStringList tags;
        QString icon;
        QStringList files;
        bool requiresQt = false;
        bool classWizard = false;
        QStringList baseClasses;
        bool needsKit = false;
    };

    const auto normalizedLanguage = [](QString id) {
        id = id.trimmed().toLower();
        if (id.startsWith(QLatin1String("lang-"))) {
            id.remove(0, 5);
        }
        return id;
    };
    const auto displayLanguage = [&normalizedLanguage](QString id) {
        id = normalizedLanguage(id);
        if (!id.isEmpty()) {
            id[0] = id.at(0).toUpper();
        }
        return id;
    };

    QList<Choice> choices;
    QSet<QString> templatedLanguages;
    if (pluginManager_ != nullptr) {
        // Declarative templates first: the plugin names its languages, so a
        // legacy ProjectCreator for the same language is skipped below and
        // the user sees one entry, not two.
        for (LightCpp::Plugin::ProjectTemplateProvider* provider :
             pluginManager_->projectTemplateProviders()) {
            if (provider == nullptr) {
                continue;
            }
            QString providerLanguage;
            for (const QString& language : provider->languages()) {
                templatedLanguages.insert(normalizedLanguage(language));
                if (providerLanguage.isEmpty()) {
                    providerLanguage = displayLanguage(language);
                }
            }
            for (const LightCpp::Plugin::ProjectTemplateDefinition& definition :
                 provider->templates()) {
                Choice choice;
                choice.kind = Choice::Kind::Template;
                choice.definition = definition;
                choice.name = definition.name;
                choice.description = definition.description;
                choice.defaultName = definition.suggestedDirectory;
                choice.language = definition.language.isEmpty()
                                      ? providerLanguage
                                      : definition.language;
                choice.platforms = definition.platforms;
                choice.tags = definition.tags;
                choice.icon = definition.icon;
                choice.requiresQt = definition.requiresQt;
                choice.classWizard = definition.classWizard;
                choice.baseClasses = definition.baseClasses;
                choice.needsKit = definition.needsKit;
                for (const auto& file : definition.files) {
                    choice.files.append(file.relativePath);
                }
                choices.append(choice);
            }
        }
        for (LightCpp::Plugin::ProjectCreator* creator :
             pluginManager_->projectCreators()) {
            if (creator == nullptr
                || templatedLanguages.contains(
                    normalizedLanguage(creator->languageId()))) {
                continue;
            }
            for (const LightCpp::Plugin::ProjectTemplate& item :
                 creator->templates()) {
                Choice choice;
                choice.kind = Choice::Kind::Creator;
                choice.creator = creator;
                choice.creatorTemplate = item;
                choice.name = item.name;
                choice.description = item.description;
                choice.defaultName = item.defaultProjectName;
                choice.language = displayLanguage(creator->languageId());
                choices.append(choice);
            }
        }
    }
    if (choices.isEmpty()) {
        QMessageBox::information(
            this, tr("Create Project"),
            tr("No loaded plugin can create a project. Enable a language "
               "plugin (C++, Rust, Go, Zig, …) in the Plugins panel."));
        return;
    }

    QVector<LightCpp::App::ProjectWizardTemplate> templates;
    templates.reserve(choices.size());
    for (const Choice& choice : choices) {
        LightCpp::App::ProjectWizardTemplate item;
        item.name = choice.name;
        item.description = choice.description;
        item.language = choice.language;
        item.platforms = choice.platforms;
        item.tags = choice.tags;
        item.icon = choice.icon;
        item.defaultName = choice.defaultName;
        item.files = choice.files;
        item.requiresQt = choice.requiresQt;
        item.classWizard = choice.classWizard;
        item.baseClasses = choice.baseClasses;
        item.needsKit = choice.needsKit;
        templates.append(item);
    }

    QVector<LightCpp::App::ProjectWizardKit> wizardKits;
    if (settings_ != nullptr) {
        for (const LightCpp::Settings::Kit& kit : settings_->kits()) {
            if (!kit.enabled) {
                continue;
            }
            LightCpp::App::ProjectWizardKit item;
            item.id = kit.id;
            item.name = kit.name.isEmpty() ? kit.id : kit.name;
            item.suitable = kit.isValid();
            item.detail = !kit.cppCompiler.isEmpty()
                              ? nativePath(kit.cppCompiler)
                              : (!kit.cCompiler.isEmpty()
                                     ? nativePath(kit.cCompiler)
                                     : tr("no compiler configured"));
            item.configurations = settings_->buildConfigurationNames(kit);
            wizardKits.append(item);
        }
    }

    QString defaultLocation =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (defaultLocation.isEmpty()) {
        defaultLocation = QDir::homePath();
    }

    LightCpp::App::ProjectWizard wizard(templates, wizardKits, defaultLocation,
                                        projectRootDirectory(), this);
    if (wizard.exec() != QDialog::Accepted) {
        return;
    }
    const LightCpp::App::ProjectWizardResult result = wizard.projectResult();
    if (result.templateIndex < 0 || result.templateIndex >= choices.size()) {
        return;
    }
    const QString name = result.projectName.trimmed();
    const QString root = result.projectDirectory.isEmpty()
                             ? QDir(result.location).filePath(name)
                             : result.projectDirectory;
    if (name.isEmpty() || root.isEmpty()) {
        QMessageBox::warning(this, tr("Create Project"),
                             tr("A name and a location are required."));
        return;
    }
    const bool rootExisted = QFileInfo::exists(root);
    if (!QDir().mkpath(root)) {
        QMessageBox::warning(this, tr("Create Project"),
                             tr("Cannot create %1.").arg(nativePath(root)));
        return;
    }

    const Choice& selected = choices.at(result.templateIndex);
    QString error;
    QString descriptor;
    if (selected.kind == Choice::Kind::Creator) {
        descriptor = selected.creator->createProject(
            root, selected.creatorTemplate.id, name, &error);
    } else {
        descriptor = LightCpp::App::writeProjectTemplate(
            root, selected.definition, name, &error);
        if (!descriptor.isEmpty() && selected.definition.classWizard
            && result.classWizard) {
            QString classError;
            if (!LightCpp::App::writeGeneratedQtClass(root, result,
                                                      &classError)) {
                QMessageBox::warning(
                    this, tr("Create Project"),
                    tr("The project was created, but the class files could not "
                       "be generated:\n%1")
                        .arg(classError));
            }
        }
    }
    if (descriptor.isEmpty()) {
        if (!rootExisted && QDir().rmpath(root) && outputPanel_ != nullptr) {
            outputPanel_->appendBuildOutput(
                tr("Removed empty directory %1 after project creation failed.")
                    .arg(nativePath(root)));
        }
        QMessageBox::warning(this, tr("Create Project"),
                             error.isEmpty() ? tr("The plugin could not create "
                                                  "the project.")
                                             : error);
        return;
    }

    // "Add as a subproject" registers the new directory in the open project's
    // descriptor. Registering before opening the new project keeps the parent
    // file consistent even if opening fails; an unsupported parent format is
    // reported instead of leaving the choice as dead decoration.
    if (!result.subprojectRoot.isEmpty()) {
        QString subprojectError;
        if (LightCpp::App::addSubproject(result.subprojectRoot, root,
                                         &subprojectError)) {
            outputPanel_->appendBuildOutput(
                tr("Registered as a subproject of %1.")
                    .arg(nativePath(result.subprojectRoot)));
        } else {
            QMessageBox::warning(
                this, tr("Create Project"),
                tr("The project was created, but it could not be added as a "
                   "subproject:\n%1")
                    .arg(subprojectError));
        }
    }

    // The wizard now creates exactly one project with one kit and one
    // configuration (KitPage keeps the selection single); apply both to the
    // toolbar so the build that follows uses what the user picked.
    if (kitCombo_ != nullptr && !result.kitId.isEmpty()) {
        const int index = kitCombo_->findData(result.kitId);
        if (index >= 0) {
            kitCombo_->setCurrentIndex(index);
        }
    }
    if (configCombo_ != nullptr && !result.configurations.isEmpty()) {
        const int index = configCombo_->findData(result.configurations.first());
        if (index >= 0) {
            configCombo_->setCurrentIndex(index);
        }
    }

    if (selected.kind == Choice::Kind::Template
        && selected.definition.projectDescriptor.isEmpty()) {
        openFolder(root);
    } else {
        openProjectFile(descriptor, true);
    }
    if (result.initGit && git_ != nullptr) {
        // Run `git init` asynchronously through GitClient so a slow or missing
        // git binary never freezes the UI thread during project creation.
        if (settings_ != nullptr && !settings_->gitPath().isEmpty()) {
            git_->setToolPath(settings_->gitPath());
        }
        git_->setWorkingDirectory(root);
        git_->run({QStringLiteral("init")}, tr("git init"));
    }
    if (selected.kind == Choice::Kind::Template
        && !selected.definition.openAfterCreate.isEmpty()) {
        const QString openPath =
            QDir(root).filePath(selected.definition.openAfterCreate);
        if (QFileInfo::exists(openPath)) {
            openFile(openPath);
        }
    }
}

QList<MainWindow::ProjectStep> MainWindow::toProjectSteps(
    const QList<LightCpp::Plugin::BuildStep>& steps) const
{
    QList<ProjectStep> converted;
    converted.reserve(steps.size());
    for (const LightCpp::Plugin::BuildStep& step : steps) {
        converted.append(ProjectStep{step.program, step.arguments,
                                     step.workingDirectory, step.label,
                                     step.environment});
    }
    return converted;
}

LightCpp::Plugin::BuildRequest MainWindow::makeBuildRequest() const
{
    LightCpp::Plugin::BuildRequest request;
    request.configuration = currentBuildConfigurationName();

    // Defaults straight from the MSYS2 toolchain, then the kit's overrides —
    // the same resolution the built-in paths used before .dev support moved
    // into a plugin.
    const QString buildBin = ToolchainPaths::mingwBin();
    const auto findTool = [&buildBin](const QStringList& names,
                                      const QString& fallback) {
        for (const QString& name : names) {
            const QString local = buildBin.isEmpty()
                ? QString() : QDir(buildBin).filePath(name);
            const QFileInfo localInfo(local);
            if (!local.isEmpty() && localInfo.isFile()
                && localInfo.isExecutable()) {
                return local;
            }
            const QString onPath = QStandardPaths::findExecutable(name);
            if (!onPath.isEmpty()) {
                return onPath;
            }
        }
        return fallback;
    };
    QString make = findTool({QStringLiteral("mingw32-make.exe"),
                             QStringLiteral("gmake"), QStringLiteral("make"),
                             QStringLiteral("make.exe")},
                            QStringLiteral("make"));
    QString gxx = findTool({QStringLiteral("g++"), QStringLiteral("g++.exe")},
                            QStringLiteral("g++"));
    if (const auto kit = activeKit(); kit.has_value()) {
        const QString kitMake =
            kit->buildTools.value(QStringLiteral("gnuMake")).trimmed();
        if (!kitMake.isEmpty()) {
            const QString resolvedMake =
                resolveBuildTool(QStringLiteral("gnuMake"), make);
            if (!resolvedMake.isEmpty()) {
                make = resolvedMake;
            }
        }
        if (!kit->cppCompiler.isEmpty() && !isMsvcKit(*kit)) {
            gxx = kit->cppCompiler;
        }
        request.cmakeGenerator = kit->cmakeGenerator.trimmed();
        if (settings_ != nullptr) {
            const auto effective = settings_->effectiveBuildConfig(
                *kit, currentBuildConfigurationName());
            request.extraCmakeArgs =
                effective.buildToolArgs.value(QStringLiteral("cmake"));
            request.extraNinjaArgs =
                effective.buildToolArgs.value(QStringLiteral("ninja"));
            request.extraMakeArgs =
                effective.buildToolArgs.value(QStringLiteral("gnuMake"));
            request.extraMsbuildArgs =
                effective.buildToolArgs.value(QStringLiteral("msbuild"));
        }
    }
    request.make = make;
    request.compiler = gxx;
    request.cmake = resolveBuildTool(QStringLiteral("cmake"),
                                     QStringLiteral("cmake"));
    request.ninja = resolveBuildTool(QStringLiteral("ninja"),
                                     QStringLiteral("ninja"));
    request.target = projectTarget_;
    applyBuildServiceSettings(&request);
    return request;
}

void MainWindow::applyBuildServiceSettings(
    LightCpp::Plugin::BuildRequest* request) const
{
    if (request == nullptr || settings_ == nullptr) {
        return;
    }
    const LightCpp::Settings::BuildService build = settings_->preferences().build;

    // Compiler options are cache variables, so they belong to the configure
    // step: that is the only place they can change what the compiler is told,
    // and every backend that has no configure step (make, MSBuild, a plain
    // descriptor) correctly ignores them.
    const auto kit = activeKit();
    request->configureArgs += compileOptionsFrom(build).toCMakeArguments(
        kit.has_value() && isMsvcKit(*kit));

    // A cross build exists only when CMake is handed the toolchain file at
    // configure time. A path that does not exist is not passed: CMake would
    // stop with "Could not find toolchain file", which says nothing about the
    // page the user has to fix. reportBuildServiceSetup() names it instead.
    const QString toolchainFile = build.cross.toolchainFile.trimmed();
    if (build.cross.enabled && !toolchainFile.isEmpty()
        && QFileInfo::exists(toolchainFile)) {
        request->configureArgs
            << QStringLiteral("-DCMAKE_TOOLCHAIN_FILE=%1").arg(toolchainFile);
    }

    if (build.launcherEnabled) {
        QString launcher = build.launcherPath.trimmed();
        if (launcher.isEmpty()) {
            const QList<LightCpp::Workbench::Build::CompilerLauncher> launchers =
                LightCpp::Workbench::Build::detectLaunchers({});
            for (const LightCpp::Workbench::Build::CompilerLauncher& candidate :
                 launchers) {
                if (candidate.isValid()) {
                    launcher = candidate.path;
                    break;
                }
            }
        }
        if (!launcher.isEmpty()) {
            request->configureArgs
                << QStringLiteral("-DCMAKE_C_COMPILER_LAUNCHER=%1").arg(launcher)
                << QStringLiteral("-DCMAKE_CXX_COMPILER_LAUNCHER=%1").arg(launcher);
        }
    }

    if (build.parallelBuild) {
        const int jobs = build.parallelJobs > 0 ? build.parallelJobs
                                               : QThread::idealThreadCount();
        if (jobs > 0) {
            request->parallelJobs = jobs;
        }
    }
}

void MainWindow::reportBuildServiceSetup()
{
    if (settings_ == nullptr || outputPanel_ == nullptr) {
        return;
    }
    const LightCpp::Settings::BuildService build = settings_->preferences().build;
    // A host build says nothing: the tool's own output is complete, and a line
    // per build would be noise.
    if (build.cross.enabled) {
        const QString toolchainFile = build.cross.toolchainFile.trimmed();
        if (toolchainFile.isEmpty()) {
            outputPanel_->appendBuildOutput(
                tr("Cross build is enabled but no toolchain file was generated "
                   "yet: configuring a host build. Press Generate on the Build "
                   "page (Settings > Build)."));
        } else if (!QFileInfo::exists(toolchainFile)) {
            outputPanel_->appendBuildOutput(
                tr("Cross toolchain file %1 does not exist: configuring a host "
                   "build. Press Generate on the Build page to rewrite it.")
                    .arg(QDir::toNativeSeparators(toolchainFile)));
        } else {
            outputPanel_->appendBuildOutput(
                tr("Cross build: -DCMAKE_TOOLCHAIN_FILE=%1")
                    .arg(QDir::toNativeSeparators(toolchainFile)));
        }
    }

    const auto kit = activeKit();
    const QStringList optionArgs = compileOptionsFrom(build).toCMakeArguments(
        kit.has_value() && isMsvcKit(*kit));
    if (!optionArgs.isEmpty()) {
        outputPanel_->appendBuildOutput(
            tr("Compiler options from the Build page: %1")
                .arg(optionArgs.join(QLatin1Char(' '))));
    }
    const LightCpp::Plugin::BuildRequest request = makeBuildRequest();
    if (build.parallelBuild && request.parallelJobs > 0) {
        outputPanel_->appendBuildOutput(
            tr("Building with %1 parallel jobs").arg(request.parallelJobs));
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // Prompt to save modified files. Both the built-in code editors and the
    // plugin-provided editors in pluginEditors_ can hold unsaved changes;
    // checking only CodeEditor silently discarded a plugin editor's buffer on
    // exit even though single-tab close and Save/Save As handled it.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        QWidget* page = tabWidget_->widget(i);
        bool modified = false;
        if (auto* ed = qobject_cast<CodeEditor*>(page)) {
            modified = ed->isModified();
        } else if (LightCpp::Plugin::EditorHandle* handle =
                       pluginEditors_.value(page, nullptr)) {
            modified = handle->isModified();
        }
        if (!modified) {
            continue;
        }
        tabWidget_->setCurrentIndex(i);
        const auto reply = QMessageBox::warning(
            this, tr("Unsaved Changes"),
            tr("File \"%1\" has unsaved changes. Save?")
                .arg(tabWidget_->tabText(i)),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
        if (reply == QMessageBox::Yes) {
            onSaveFile();
            // Saving a plugin editor without a path opens the Save dialog;
            // if that is cancelled (or the write fails) the buffer is still
            // dirty, so keep the window open instead of losing the edits.
            if (LightCpp::Plugin::EditorHandle* handle =
                    pluginEditors_.value(page, nullptr)) {
                if (handle->isModified()) {
                    restartPending_ = false;
                    event->ignore();
                    return;
                }
            }
        } else if (reply == QMessageBox::Cancel) {
            // No restart either: the user asked to stay here.
            restartPending_ = false;
            event->ignore();
            return;
        }
    }
    // The close is going ahead, so nothing the user is about to lose may be
    // touched before this point — the prompts above can still cancel it.
    //
    // That is where the child processes go: all four of them, in one sweep,
    // with every kill issued before the first wait (see App::stopProcesses).
    //
    // Note what this is *not* for. The processes are not leaked without it:
    // QProcess' destructor does kill a child that is still running (measured:
    // the child is gone 12 ms after the destructor starts, with Qt printing
    // "Destroyed while process ... is still running"). The problem is *when*
    // that happens — during the QObject teardown, which runs after the save
    // prompts and after the language server's own shutdown, and which
    // previously covered only two of the four processes. A project build
    // (cmake/make/msbuild) and the embedded terminal's shell were therefore
    // still alive and still holding their file locks right up to the end,
    // while the window sat unresponsive on the sequential waits.
    const LightCpp::App::ProcessShutdownReport stopped = stopChildProcesses();
    // The routine outcome needs no message: the close stops them, and closing
    // is what the user asked for. A process that survives its kill is a
    // different matter — it is still running after the window is gone — so
    // that one gets a line in the Build channel, where build-tool trouble
    // already lands.
    if (stopped.stuck > 0) {
        outputPanel_->appendBuildOutput(
            tr("--- Closing: %1 of %2 running process(es) would not stop; "
               "they may still be running ---")
                .arg(stopped.stuck)
                .arg(stopped.running));
    }

    // Record the session for the next launch — after the save prompts, so
    // buffers the user chose to discard are not recorded as open tabs with
    // paths that then reopen dirty-free but stale.
    saveSessionState();
    event->accept();
    if (restartPending_) {
        restartPending_ = false;
        // Start the replacement before this process goes away: same command
        // line (minus argv[0]) and working directory. The new instance
        // re-reads the plugin lists, so a disabled C++ plugin is gone.
        QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                QCoreApplication::arguments().mid(1),
                                QDir::currentPath());
    }
}

LightCpp::App::ProcessShutdownReport MainWindow::stopChildProcesses()
{
    // The four children the window starts itself. Each is turned into the
    // three callables the shutdown policy works with; a null pointer ends up
    // as an entry with nothing to call, which the policy skips. (The
    // debugger is not one of them: DebuggerController owns that process.)
    const auto handle = [](QProcess* process) {
        return LightCpp::App::StoppableProcess{
            [process] {
                return process != nullptr
                       && process->state() != QProcess::NotRunning;
            },
            [process] {
                if (process != nullptr) {
                    process->kill();
                }
            },
            [process](int timeoutMs) {
                if (process != nullptr) {
                    process->waitForFinished(timeoutMs);
                }
            }};
    };
    // ... and what those children started, before the sweep below runs. A
    // program terminated on its own leaves whatever it spawned behind, and a
    // shell does that to the program it was told to run; either way the
    // survivor keeps the .exe locked after the IDE is gone (R2-19). Failures
    // are not reported here: the window is closing, so there is nobody left
    // to read them.
    const std::vector<LightCpp::App::ProcessEntry> processes =
        LightCpp::App::snapshotProcesses();
    for (QProcess* process : {runner_, terminalRunner_}) {
        if (process != nullptr && process->state() != QProcess::NotRunning) {
            (void)LightCpp::App::stopProcessTree(
                processes, static_cast<unsigned long>(process->processId()));
        }
    }
    return LightCpp::App::stopProcesses(
        {handle(compiler_), handle(runner_), handle(projectProcess_),
         handle(terminalRunner_)},
        kChildProcessShutdownMs);
}

// ---------------------------------------------------------------------------
// UI setup
// ---------------------------------------------------------------------------
void MainWindow::createActions()
{
    actNew_ = new QAction(QIcon::fromTheme(QStringLiteral("document-new")), tr("&New"), this);
    actNew_->setShortcut(QKeySequence::New);
    connect(actNew_, &QAction::triggered, this, &MainWindow::onNewFile);

    actOpenFolder_ = new QAction(QIcon::fromTheme(QStringLiteral("folder-open")), tr("Open &Folder..."), this);
    actOpenFolder_->setShortcut(QKeySequence(QStringLiteral("Ctrl+K")));
    actOpenFolder_->setStatusTip(
        tr("Show a folder in the Explorer; open it as a project if it holds one"));
    connect(actOpenFolder_, &QAction::triggered, this, &MainWindow::onOpenFolder);

    actOpen_ = new QAction(QIcon::fromTheme(QStringLiteral("document-open")), tr("&Open..."), this);
    actOpen_->setShortcut(QKeySequence::Open);
    connect(actOpen_, &QAction::triggered, this, &MainWindow::onOpenFile);

    actSave_ = new QAction(QIcon::fromTheme(QStringLiteral("document-save")), tr("&Save"), this);
    actSave_->setShortcut(QKeySequence::Save);
    connect(actSave_, &QAction::triggered, this, &MainWindow::onSaveFile);

    actSaveAs_ = new QAction(tr("Save &As..."), this);
    actSaveAs_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+S")));
    connect(actSaveAs_, &QAction::triggered, this, &MainWindow::onSaveAs);

    actSaveAll_ = new QAction(QIcon::fromTheme(QStringLiteral("document-save-all")), tr("Save A&ll"), this);
    actSaveAll_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    connect(actSaveAll_, &QAction::triggered, this, &MainWindow::onSaveAll);

    actExit_ = new QAction(tr("E&xit"), this);
    actExit_->setShortcut(QKeySequence::Quit);
    connect(actExit_, &QAction::triggered, this, &QWidget::close);

    // Panel visibility. The panels are part of the window layout, so these
    // simply show/hide them — no docking, no floating windows.
    actToggleOutput_ = new QAction(tr("&Output Panel"), this);
    actToggleOutput_->setCheckable(true);
    actToggleOutput_->setChecked(true);
    actToggleOutput_->setShortcut(QKeySequence(QStringLiteral("Ctrl+J")));
    connect(actToggleOutput_, &QAction::toggled,
            outputPanel_, &QWidget::setVisible);

    // Every activity-bar page (Explorer, Project, Git, Debug, Tests, Outline,
    // Plugins) is reachable from the View menu too (F4) and toggles the same
    // way: picking a row switches the rail to that page and re-shows the pane
    // if it was collapsed; picking the already-checked row again collapses
    // the pane without hiding the rail, so the other pages stay reachable.
    // Each entry is checkable and checked while that page is the visible one;
    // syncSidePanelToggles() keeps the ticks in step with the rail.
    const auto makePanelToggle = [this](QAction*& action, const QString& text,
                                        QWidget* page, const QString& shortcut) {
        action = new QAction(text, this);
        action->setCheckable(true);
        if (!shortcut.isEmpty()) {
            action->setShortcut(QKeySequence(shortcut));
        }
        connect(action, &QAction::toggled, this, [this, page](bool checked) {
            if (sideTabs_ == nullptr || page == nullptr) {
                return;
            }
            if (checked) {
                sideTabs_->setCurrentWidget(page);
                sideTabs_->setPanelVisible(true);
            } else if (sideTabs_->currentWidget() == page) {
                sideTabs_->setPanelVisible(false);
            }
            syncSidePanelToggles();
        });
        return action;
    };
    makePanelToggle(actToggleExplorer_, tr("&Explorer Panel"), fileExplorer_,
                    QStringLiteral("Ctrl+B"));
    makePanelToggle(actToggleProjectPanel_, tr("&Project Panel"),
                    projectManager_, QString());
    makePanelToggle(actToggleGitPanel_, tr("&Git Panel"), gitPanel_, QString());
    makePanelToggle(actToggleDebugPanel_, tr("&Debug Panel"),
                    debugView_ != nullptr ? static_cast<QWidget*>(debugView_)
                                          : nullptr,
                    QString());
    makePanelToggle(actToggleTestsPanel_, tr("Te&sts Panel"),
                    testExplorer_ != nullptr
                        ? static_cast<QWidget*>(testExplorer_)
                        : nullptr,
                    QString());
    // Mnemonics: Explorer E, Output O, Project P, Git G, Debug D, Tests S,
    // Outline U, Plugins L — none of the eight collides (an "&Outline" /
    // "&Plugins" spelling would answer Alt+O / Alt+P, which are Output and
    // Project).
    makePanelToggle(actToggleOutlinePanel_, tr("O&utline Panel"),
                    outlinePanel_, QString());
    makePanelToggle(actTogglePluginsPanel_, tr("P&lugins Panel"),
                    pluginPanel_, QString());

    // Keep the View menu ticks in step with the rail: page switches come
    // from the rail buttons as well, and collapsing the pane clears every
    // tick.
    if (sideTabs_ != nullptr) {
        connect(sideTabs_, &IconRail::currentChanged, this,
                [this](int) { syncSidePanelToggles(); });
        connect(sideTabs_, &IconRail::panelVisibilityToggled, this,
                [this](bool) { syncSidePanelToggles(); });
        syncSidePanelToggles();
    }

    actSyntaxCheck_ = new QAction(tr("&Syntax Check"), this);
    actSyntaxCheck_->setCheckable(true);
    actSyntaxCheck_->setStatusTip(tr("Run the language server in the background and underline "
                                      "errors and warnings as you type"));
    connect(actSyntaxCheck_, &QAction::toggled,
            this, &MainWindow::onSyntaxCheckToggled);

    // --- single-file compile -------------------------------------------
    actCompile_ = new QAction(tr("Compil&e Current File"), this);
    actCompile_->setShortcut(QKeySequence(Qt::Key_F7));
    actCompile_->setStatusTip(tr("Single file: compile the active file with "
                                  "the selected toolchain "
                                  "(gcc / g++ / clang / clang++ / cl.exe)"));
    actCompile_->setToolTip(
        tr("Single file: compile with the kit's toolchain (F7)"));
    connect(actCompile_, &QAction::triggered,
            this, &MainWindow::onCompileCurrentFile);

    // --- compile & run / run -------------------------------------------
    actCompileRun_ = new QAction(QIcon::fromTheme(QStringLiteral("run-build")),
                                 tr("Compile && &Run"), this);
    // Ctrl+F5 (not F5): on the mainstream layouts Ctrl+F5 is the
    // build-then-run gesture while F5 is plain Run; this IDE's debugger is F4,
    // so the two single-file actions follow that convention. F5 was bound to
    // the build-and-run action here, which had it the other way round.
    actCompileRun_->setShortcut(QKeySequence(QStringLiteral("Ctrl+F5")));
    actCompileRun_->setStatusTip(
        tr("Single file: compile the active file, then run it"));
    actCompileRun_->setToolTip(
        tr("Single file: compile, then run its program (Ctrl+F5)"));
    connect(actCompileRun_, &QAction::triggered,
            this, &MainWindow::onCompileAndRun);

    actRun_ = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-start")),
                          tr("&Run"), this);
    actRun_->setShortcut(QKeySequence(Qt::Key_F5));
    actRun_->setStatusTip(
        tr("Single file: run the last build without rebuilding"));
    actRun_->setToolTip(
        tr("Single file: run the program from the last build (F5)"));
    connect(actRun_, &QAction::triggered,
            this, &MainWindow::onRunCurrentFile);

    actStopRun_ = new QAction(QIcon::fromTheme(QStringLiteral("process-stop")),
                              tr("&Stop Program"), this);
    actStopRun_->setShortcut(QKeySequence(QStringLiteral("Shift+F5")));
    actStopRun_->setStatusTip(tr("Kill the program started by Run"));
    actStopRun_->setEnabled(false);
    connect(actStopRun_, &QAction::triggered,
            this, &MainWindow::onStopProgram);

    // --- debugging --------------------------------------------------------
    actToggleBreakpoint_ = new QAction(tr("Toggle &Breakpoint"), this);
    actToggleBreakpoint_->setShortcut(QKeySequence(Qt::Key_F9));
    actToggleBreakpoint_->setStatusTip(
        tr("Set or clear a breakpoint on the current line (F9)"));
    connect(actToggleBreakpoint_, &QAction::triggered,
            this, &MainWindow::onToggleBreakpoint);

    actDebugStart_ = new QAction(tr("Start &Debugging"), this);
    actDebugStart_->setShortcut(QKeySequence(Qt::Key_F4));
    actDebugStart_->setStatusTip(
        tr("Run the last build under the kit's debugger (GDB, LLDB or cdb)"));
    connect(actDebugStart_, &QAction::triggered,
            this, &MainWindow::onStartDebugging);

    actDebugSelectTarget_ = new QAction(tr("Select Debug &Target..."), this);
    actDebugSelectTarget_->setStatusTip(
        tr("Pick the executable Start Debugging runs instead of the last build"));
    connect(actDebugSelectTarget_, &QAction::triggered, this, [this] {
        const QString startDir = !debugTargetOverride_.isEmpty()
                                     ? QFileInfo(debugTargetOverride_).absolutePath()
                                     : (projectRootDirectory().isEmpty()
                                            ? QDir::currentPath()
                                            : projectRootDirectory());
        const QString chosen = QFileDialog::getOpenFileName(
            this, tr("Select Debug Target"), startDir,
            tr("Executables (*.exe *.out *.app);;All files (*)"));
        if (chosen.isEmpty()) {
            return;
        }
        debugTargetOverride_ = QDir::fromNativeSeparators(chosen);
        statusBar()->showMessage(
            tr("Debug target: %1").arg(QDir::toNativeSeparators(chosen)), 5000);
    });

    actDebugStop_ = new QAction(tr("Stop &Debugging"), this);
    actDebugStop_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F5")));
    actDebugStop_->setStatusTip(tr("End the debug session"));
    actDebugStop_->setEnabled(false);
    connect(actDebugStop_, &QAction::triggered,
            this, &MainWindow::onStopDebugging);

    actDebugContinue_ = new QAction(tr("&Continue"), this);
    actDebugContinue_->setStatusTip(
        tr("Resume execution (while debugging, F5 continues as well)"));
    actDebugContinue_->setEnabled(false);
    connect(actDebugContinue_, &QAction::triggered, this, [this] {
        if (debugger_ != nullptr) {
            debugger_->cont();
        }
    });

    actDebugLogWindow_ = new QAction(tr("Debug &Console"), this);
    actDebugLogWindow_->setStatusTip(
        tr("Open the debugger's raw output in its own window"));
    connect(actDebugLogWindow_, &QAction::triggered,
            this, &MainWindow::showDebugLogWindow);

    actDebugAttach_ = new QAction(tr("&Attach to Process or Core..."), this);
    actDebugAttach_->setStatusTip(
        tr("Debug something that is already running, a core file, or a "
           "remote stub"));
    connect(actDebugAttach_, &QAction::triggered,
            this, &MainWindow::onAttachDebugging);

    actDebugPause_ = new QAction(tr("&Pause"), this);
    actDebugPause_->setShortcut(QKeySequence(QStringLiteral("F6")));
    actDebugPause_->setStatusTip(
        tr("Interrupt the running program and stop at its current line"));
    actDebugPause_->setEnabled(false);
    connect(actDebugPause_, &QAction::triggered, this, [this] {
        if (debugger_ == nullptr || !debugger_->isRunning()) {
            return;
        }
        // Which command interrupts is the plugin's answer: gdb needs
        // -exec-interrupt (and mi-async, set at session start), lldb says
        // "process interrupt", cdb says "Break". A DAP session has no console
        // spelling — the controller sends the protocol's `pause` request — so
        // an empty command is expected there.
        const QString command =
            inspector_ != nullptr && inspector_->hasDialect()
                ? pluginManager_->debuggerInterruptCommand(
                      pluginManager_->identifyDebugger(debugger_->debuggerPath()))
                : QString();
        if (command.isEmpty() && !debugger_->isDapSession()) {
            outputPanel_->appendDebugOutput(
                tr("(This debugger's plugin cannot pause a running target.)"));
            return;
        }
        debugger_->interrupt(command);
    });

    actDebugStepOver_ = new QAction(tr("Step &Over"), this);
    actDebugStepOver_->setShortcut(QKeySequence(QStringLiteral("F10")));
    actDebugStepOver_->setEnabled(false);
    connect(actDebugStepOver_, &QAction::triggered, this, [this] {
        if (debugger_ != nullptr) {
            debugger_->stepOver();
        }
    });

    actDebugStepInto_ = new QAction(tr("Step &Into"), this);
    actDebugStepInto_->setShortcut(QKeySequence(QStringLiteral("F11")));
    actDebugStepInto_->setEnabled(false);
    connect(actDebugStepInto_, &QAction::triggered, this, [this] {
        if (debugger_ != nullptr) {
            debugger_->stepInto();
        }
    });

    actDebugStepOut_ = new QAction(tr("Step O&ut"), this);
    actDebugStepOut_->setShortcut(QKeySequence(QStringLiteral("Shift+F11")));
    actDebugStepOut_->setEnabled(false);
    connect(actDebugStepOut_, &QAction::triggered, this, [this] {
        if (debugger_ != nullptr) {
            debugger_->stepOut();
        }
    });

    // --- tests -------------------------------------------------------------
    // No keyboard shortcuts: every conventional combination here (F5, Ctrl+F5,
    // Shift+F5, Ctrl+Shift+F5) already belongs to build/run/debug, and
    // guessing at a new one would be worse than the menu.
    actTestRefresh_ = new QAction(tr("&Refresh Test List"), this);
    actTestRefresh_->setStatusTip(
        tr("Ask the test binary for its list of cases"));
    connect(actTestRefresh_, &QAction::triggered, testExplorer_,
            &LightCpp::App::TestExplorer::discoverRequested);

    actTestRunAll_ = new QAction(tr("Run &All Tests"), this);
    actTestRunAll_->setStatusTip(tr("Run every case of the configured binary"));
    connect(actTestRunAll_, &QAction::triggered, testExplorer_,
            &LightCpp::App::TestExplorer::runAllRequested);

    actTestRunSelected_ = new QAction(tr("Run &Selected Test"), this);
    actTestRunSelected_->setStatusTip(tr("Run the case selected in the tree"));
    actTestRunSelected_->setEnabled(false);
    connect(actTestRunSelected_, &QAction::triggered, this, [this] {
        const QString name = testExplorer_->selectedCase();
        if (!name.isEmpty()) {
            showTestsPanel();
            testController_->runCase(name);
        }
    });
    connect(testExplorer_, &LightCpp::App::TestExplorer::caseSelectionChanged, this,
            [this](bool hasCase) {
                actTestRunSelected_->setEnabled(hasCase && !testController_->isBusy());
            });

    actTestRerun_ = new QAction(tr("Re&run Last"), this);
    actTestRerun_->setStatusTip(
        tr("Repeat the last run, filter and all"));
    connect(actTestRerun_, &QAction::triggered, testExplorer_,
            &LightCpp::App::TestExplorer::rerunRequested);

    actTestRerunFailed_ = new QAction(tr("Rerun &Failed"), this);
    actTestRerunFailed_->setStatusTip(
        tr("Run only the cases that failed in the last run"));
    connect(actTestRerunFailed_, &QAction::triggered, testExplorer_,
            &LightCpp::App::TestExplorer::rerunFailedRequested);

    actTestStop_ = new QAction(tr("S&top Tests"), this);
    actTestStop_->setStatusTip(tr("Kill the running test process"));
    actTestStop_->setEnabled(false);
    connect(actTestStop_, &QAction::triggered, testExplorer_,
            &LightCpp::App::TestExplorer::stopRequested);

    actTestCoverage_ = new QAction(tr("Load &Coverage Report..."), this);
    actTestCoverage_->setStatusTip(
        tr("Read a gcov .gcov file or an lcov .info report"));
    connect(actTestCoverage_, &QAction::triggered, this, [this] {
        showTestsPanel();
        loadCoverageReport();
    });


    // The build environment (compilers, debugger, clangd, ...) comes from the
    // settings' kits in config/*.json — there is no hard-coded GCC/Clang/MSVC
    // menu any more. These three actions manage the configuration files instead.
    actSettings_ = new QAction(tr("&Settings..."), this);
    // QKeySequence::Preferences is empty on some Linux themes, so Ctrl+, is
    // the explicit fallback (Qt maps Ctrl to Cmd on macOS for display).
    const QKeySequence preferencesShortcut = QKeySequence::Preferences;
    actSettings_->setShortcut(preferencesShortcut.isEmpty()
                                  ? QKeySequence(QStringLiteral("Ctrl+,"))
                                  : preferencesShortcut);
    actSettings_->setStatusTip(
        tr("Edit toolchains, kits, defaults and preferences (config/*.json)"));
    connect(actSettings_, &QAction::triggered,
            this, &MainWindow::onSettings);

    actReloadSettings_ = new QAction(tr("&Reload Settings"), this);
    actReloadSettings_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+R")));
    actReloadSettings_->setStatusTip(
        tr("Re-read every config/*.json and re-apply kits, fonts and limits"));
    connect(actReloadSettings_, &QAction::triggered,
            this, &MainWindow::onReloadSettings);

    actOpenConfigDir_ = new QAction(tr("Open &Config Folder"), this);
    actOpenConfigDir_->setStatusTip(
        tr("Open the base configuration directory next to the executable"));
    connect(actOpenConfigDir_, &QAction::triggered, this, [this] {
        const QString dir = settings_->baseConfigDirectory();
        QDir().mkpath(dir);
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    });

    actCommandPalette_ = new QAction(tr("Command &Palette..."), this);
    actCommandPalette_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+P")));
    actCommandPalette_->setStatusTip(tr("Search and run any IDE command"));
    connect(actCommandPalette_, &QAction::triggered,
            this, &MainWindow::showCommandPalette);

    actMarkdownPreview_ = new QAction(tr("&Markdown Preview..."), this);
    actMarkdownPreview_->setStatusTip(
        tr("Open a rendered preview of the current Markdown document"));
    connect(actMarkdownPreview_, &QAction::triggered,
            this, &MainWindow::showMarkdownPreview);

    actNotificationCenter_ = new QAction(tr("&Notifications..."), this);
    actNotificationCenter_->setStatusTip(
        tr("Open the notification history and re-run a notification's actions"));
    connect(actNotificationCenter_, &QAction::triggered, this, [this] {
        ensureNotificationCenter();
        notificationCenter_->showHistory();
    });

    actOpenAnalysisPanel_ = new QAction(tr("Static &Analysis..."), this);
    actOpenAnalysisPanel_->setStatusTip(
        tr("Run cppcheck, clang-tidy, scan-build and complexity analysis"));
    connect(actOpenAnalysisPanel_, &QAction::triggered,
            this, &MainWindow::showAnalysisPanel);

    actOpenTerminalPanel_ = new QAction(tr("Embedded &Terminal..."), this);
    actOpenTerminalPanel_->setStatusTip(
        tr("Open the built-in interactive terminal emulator"));
    connect(actOpenTerminalPanel_, &QAction::triggered,
            this, &MainWindow::showTerminalPanel);

    actOpenTestRunnerPanel_ = new QAction(tr("Test Runner && Co&verage..."), this);
    actOpenTestRunnerPanel_->setStatusTip(
        tr("Open the standalone test runner and coverage explorer panel"));
    connect(actOpenTestRunnerPanel_, &QAction::triggered,
            this, &MainWindow::showTestRunnerPanel);

    actOpenDebugViewsPanel_ = new QAction(tr("Inspection &Views..."), this);
    actOpenDebugViewsPanel_->setStatusTip(
        tr("Open locals, watches, stack, threads, registers, memory and disassembly"));
    connect(actOpenDebugViewsPanel_, &QAction::triggered,
            this, &MainWindow::showDebugViewsPanel);

    actAbout_ = new QAction(tr("&About LightC++..."), this);
    connect(actAbout_, &QAction::triggered, this, &MainWindow::onAbout);

    // --- code folding ---------------------------------------------------
    // The gutter carries a +/- box per foldable line, which is the way most
    // people fold; these exist for the keyboard and for the menu.
    actFold_ = new QAction(tr("&Fold"), this);
    actFold_->setShortcuts({QKeySequence(QStringLiteral("Alt+Shift+Left")),
                            QKeySequence(QStringLiteral("Ctrl+Shift+["))});
    actFold_->setStatusTip(tr("Collapse the innermost block on the current line"));
    connect(actFold_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->foldAtCaret();
        }
    });

    actUnfold_ = new QAction(tr("&Unfold"), this);
    actUnfold_->setShortcuts({QKeySequence(QStringLiteral("Alt+Shift+Right")),
                              QKeySequence(QStringLiteral("Ctrl+Shift+]"))});
    actUnfold_->setStatusTip(tr("Expand the collapsed block around the cursor"));
    connect(actUnfold_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->unfoldAtCaret();
        }
    });

    actFoldAll_ = new QAction(tr("Fold &All"), this);
    actFoldAll_->setStatusTip(tr("Collapse every foldable block in the file"));
    connect(actFoldAll_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->foldAll();
        }
    });

    actUnfoldAll_ = new QAction(tr("Unfold A&ll"), this);
    actUnfoldAll_->setStatusTip(tr("Expand every collapsed block in the file"));
    connect(actUnfoldAll_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->unfoldAll();
        }
    });

    // --- find / replace ---------------------------------------------------
    actFind_ = new QAction(tr("&Find..."), this);
    actFind_->setShortcut(QKeySequence::Find);
    actFind_->setStatusTip(tr("Search in the current file (regular expressions supported)"));
    connect(actFind_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            findBar_->openFor(ed, false);
        }
    });

    actFindNext_ = new QAction(tr("Find &Next"), this);
    actFindNext_->setShortcut(QKeySequence::FindNext);  // F3
    connect(actFindNext_, &QAction::triggered, this, [this] {
        findBar_->findNext();
    });

    actFindPrev_ = new QAction(tr("Find &Previous"), this);
    actFindPrev_->setShortcut(QKeySequence::FindPrevious);  // Shift+F3
    connect(actFindPrev_, &QAction::triggered, this, [this] {
        findBar_->findPrev();
    });

    actReplace_ = new QAction(tr("&Replace..."), this);
    actReplace_->setShortcut(QKeySequence(QStringLiteral("Ctrl+H")));
    actReplace_->setStatusTip(tr("Search and replace in the current file"));
    connect(actReplace_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            findBar_->openFor(ed, true);
        }
    });

    // --- clipboard / undo / redo -----------------------------------------
    // Menu entries for what the editor's context menu already does. The
    // shortcuts use the WidgetWithChildren context scoped to the tab widget,
    // so they only fire while an editor tab owns the keyboard — a QLineEdit
    // elsewhere in the window (the find bar, the terminal input rows) keeps
    // its own native Ctrl+C/V/X/Z handling instead of being starved by the
    // menu action.
    actUndo_ = new QAction(tr("&Undo"), this);
    actUndo_->setShortcut(QKeySequence::Undo);
    actUndo_->setStatusTip(tr("Undo the last editing change"));
    connect(actUndo_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->undo();
        } else {
            dispatchPluginEdit("undo");
        }
    });

    actRedo_ = new QAction(tr("&Redo"), this);
    actRedo_->setShortcuts({QKeySequence::Redo,
                            QKeySequence(QStringLiteral("Ctrl+Shift+Z"))});
    actRedo_->setStatusTip(tr("Redo the last undone change"));
    connect(actRedo_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->redo();
        } else {
            dispatchPluginEdit("redo");
        }
    });

    actCut_ = new QAction(tr("Cu&t"), this);
    actCut_->setShortcut(QKeySequence::Cut);
    actCut_->setStatusTip(tr("Cut the selection to the clipboard"));
    connect(actCut_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->cut();
        } else {
            dispatchPluginEdit("cut");
        }
    });

    actCopy_ = new QAction(tr("&Copy"), this);
    actCopy_->setShortcut(QKeySequence::Copy);
    actCopy_->setStatusTip(tr("Copy the selection to the clipboard"));
    connect(actCopy_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->copy();
        } else {
            dispatchPluginEdit("copy");
        }
    });

    actPaste_ = new QAction(tr("&Paste"), this);
    actPaste_->setShortcut(QKeySequence::Paste);
    actPaste_->setStatusTip(tr("Paste the clipboard at the cursor"));
    connect(actPaste_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->paste();
        } else {
            dispatchPluginEdit("paste");
        }
    });

    for (QAction* clipboardAction :
         {actUndo_, actRedo_, actCut_, actCopy_, actPaste_}) {
        clipboardAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        tabWidget_->addAction(clipboardAction);
    }

    // --- search in project ------------------------------------------------
    actSearchInProject_ = new QAction(tr("Search in &Project..."), this);
    actSearchInProject_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F")));
    actSearchInProject_->setStatusTip(
        tr("Search every text file under the Explorer root (background "
           "thread; double-click a hit to open it at that line)"));
    connect(actSearchInProject_, &QAction::triggered,
            this, &MainWindow::onSearchInProject);

    // --- switch header / source -------------------------------------------
    actSwitchHeaderSource_ = new QAction(tr("Switch &Header/Source"), this);
    actSwitchHeaderSource_->setShortcut(QKeySequence(QStringLiteral("Alt+O")));
    actSwitchHeaderSource_->setStatusTip(
        tr("Open the header or source that pairs with the active file "
           "(same basename, .cpp/.cc/.cxx/.c <-> .h/.hh/.hpp/.hxx, next to "
           "the file first)"));
    connect(actSwitchHeaderSource_, &QAction::triggered,
            this, &MainWindow::onSwitchHeaderSource);

    // --- navigation: declaration / implementation / references ------------
    actGotoDeclaration_ = new QAction(tr("Go to &Declaration"), this);
    actGotoDeclaration_->setShortcut(QKeySequence(QStringLiteral("Ctrl+F12")));
    actGotoDeclaration_->setStatusTip(
        tr("Jump to the declaration of the symbol at the cursor (language server)"));
    connect(actGotoDeclaration_, &QAction::triggered, this,
            [this] { requestNavigation(0); });

    actGotoImplementation_ = new QAction(tr("Go to &Implementation"), this);
    actGotoImplementation_->setShortcut(
        QKeySequence(QStringLiteral("Ctrl+F11")));
    actGotoImplementation_->setStatusTip(
        tr("Jump to the implementation of the symbol at the cursor (language server)"));
    connect(actGotoImplementation_, &QAction::triggered, this,
            [this] { requestNavigation(1); });

    actFindReferences_ = new QAction(tr("Find &References"), this);
    actFindReferences_->setShortcut(QKeySequence(QStringLiteral("Shift+F12")));
    actFindReferences_->setStatusTip(
        tr("List every usage of the symbol at the cursor (language server)"));
    connect(actFindReferences_, &QAction::triggered, this,
            [this] { requestNavigation(2); });

    actGoToSymbol_ = new QAction(tr("Go to &Symbol in File"), this);
    actGoToSymbol_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    actGoToSymbol_->setStatusTip(
        tr("Filter the symbols of the current document (language server)"));
    connect(actGoToSymbol_, &QAction::triggered, this,
            [this] { showSymbolSearch(); });

    actRenameSymbol_ = new QAction(tr("Rename S&ymbol..."), this);
    actRenameSymbol_->setShortcut(
        QKeySequence(QStringLiteral("Ctrl+Shift+R")));
    actRenameSymbol_->setStatusTip(
        tr("Rename the symbol at the cursor across the project (language server)"));
    connect(actRenameSymbol_, &QAction::triggered, this,
            [this] { renameSymbolAtCursor(); });

    actQuickFix_ = new QAction(tr("&Quick Fix..."), this);
    actQuickFix_->setShortcut(QKeySequence(QStringLiteral("Ctrl+.")));
    actQuickFix_->setStatusTip(
        tr("Show code actions for the diagnostics on the caret line (language server)"));
    connect(actQuickFix_, &QAction::triggered, this,
            [this] { requestQuickFix(); });

    // --- bookmarks ----------------------------------------------------------
    actToggleBookmark_ = new QAction(tr("&Toggle Bookmark"), this);
    actToggleBookmark_->setShortcut(QKeySequence(QStringLiteral("Ctrl+F2")));
    actToggleBookmark_->setStatusTip(
        tr("Mark or unmark the current line (blue square in the gutter)"));
    connect(actToggleBookmark_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->toggleBookmark();
        }
    });

    actNextBookmark_ = new QAction(tr("&Next Bookmark"), this);
    actNextBookmark_->setShortcut(QKeySequence(Qt::Key_F2));
    actNextBookmark_->setStatusTip(tr("Jump to the next bookmark (wraps)"));
    connect(actNextBookmark_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->nextBookmark();
        }
    });

    actPrevBookmark_ = new QAction(tr("&Previous Bookmark"), this);
    actPrevBookmark_->setShortcut(QKeySequence(QStringLiteral("Shift+F2")));
    actPrevBookmark_->setStatusTip(
        tr("Jump to the previous bookmark (wraps)"));
    connect(actPrevBookmark_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->prevBookmark();
        }
    });

    // Greyed out until an editor tab becomes current; the tab switch below
    // and the clipboard changes re-evaluate it.
    updateEditActions();
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged,
            this, &MainWindow::updateEditActions);

    // --- code formatting ------------------------------------------------
    actFormat_ = new QAction(tr("&Format Document"), this);
    actFormat_->setShortcuts({QKeySequence(QStringLiteral("Shift+Alt+F")),
                              QKeySequence(QStringLiteral("Ctrl+Shift+I"))});
    actFormat_->setStatusTip(
        tr("Reindent and rebrace the whole file with the C/C++ formatter.\n"
           "A .clang-format in the project wins."));
    connect(actFormat_, &QAction::triggered, this, &MainWindow::onFormatDocument);

    // --- batch formatting -----------------------------------------------
    actFormatFolder_ = new QAction(tr("Format Fol&der..."), this);
    actFormatFolder_->setStatusTip(
        tr("Reindent every C/C++ file under a folder with the C/C++ "
           "formatter. A .clang-format in the tree wins. At/above %1 files "
           "you are asked to confirm first.")
            .arg(LightCpp::App::BatchFormatter::kWarnThreshold));
    connect(actFormatFolder_, &QAction::triggered,
            this, &MainWindow::onFormatFolder);

    actFormatProject_ = new QAction(tr("Format Pro&ject Files"), this);
    actFormatProject_->setStatusTip(
        tr("Reindent every C/C++ file in the open project with clang-format."));
    connect(actFormatProject_, &QAction::triggered,
            this, &MainWindow::onFormatProject);

    // --- project actions -------------------------------------------------
    actOpenProject_ = new QAction(tr("Open Pro&ject..."), this);
    // Ctrl+Alt+O, not Ctrl+Shift+O: that one belongs to Go to Symbol in File
    // (the VSCode convention), and two actions sharing a shortcut is an
    // ambiguous-trigger lottery.
    actOpenProject_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+O")));
    actOpenProject_->setStatusTip(
        tr("Open a CMakeLists.txt, or a project a plugin supports"));
    connect(actOpenProject_, &QAction::triggered, this, &MainWindow::onOpenProject);

    actNewProject_ = new QAction(tr("New Pro&ject..."), this);
    actNewProject_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+N")));
    actNewProject_->setStatusTip(
        tr("Create a project from a template a language plugin provides"));
    connect(actNewProject_, &QAction::triggered, this, &MainWindow::onNewProject);

    actConfigureProject_ = new QAction(tr("&Configure Project"), this);
    actConfigureProject_->setStatusTip(
        tr("Project: create or refresh the build tree for the selected "
           "configuration"));
    actConfigureProject_->setToolTip(
        tr("Project: create or refresh its build tree"));
    connect(actConfigureProject_, &QAction::triggered, this,
            &MainWindow::onConfigureProject);

    actBuildProject_ = new QAction(QIcon::fromTheme(QStringLiteral("run-build")),
                                   tr("&Build Project"), this);
    actBuildProject_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+B")));
    actBuildProject_->setStatusTip(
        tr("Project: configure if needed, then build every file"));
    actBuildProject_->setToolTip(
        tr("Project: build every file with the project backend "
           "(Ctrl+Shift+B)"));
    connect(actBuildProject_, &QAction::triggered, this, &MainWindow::onBuildProject);

    actBuildRunProject_ = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-start")),
                                      tr("Build and &Run Project"), this);
    actBuildRunProject_->setShortcut(QKeySequence(QStringLiteral("Shift+F6")));
    actBuildRunProject_->setStatusTip(
        tr("Project: build, then start it as soon as the build succeeds"));
    actBuildRunProject_->setToolTip(
        tr("Project: build, then run it (Shift+F6)"));
    connect(actBuildRunProject_, &QAction::triggered,
            this, &MainWindow::onBuildAndRunProject);

    actRunProject_ = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-start")),
                                 tr("Run Pro&ject"), this);
    // Ctrl+F6, not F6: F6 belongs to Debug > Pause, and both actions can be
    // enabled at once while debugging — sharing the key made which one fired
    // depend on Qt's action order. Ctrl+Shift+F5 is Stop Debugging; Ctrl+F5
    // is Run Current File, so the project variant takes Ctrl+F6.
    actRunProject_->setShortcut(QKeySequence(QStringLiteral("Ctrl+F6")));
    actRunProject_->setStatusTip(
        tr("Project: run the last build without rebuilding"));
    actRunProject_->setToolTip(
        tr("Project: run the executable from the last build (Ctrl+F6)"));
    connect(actRunProject_, &QAction::triggered, this, &MainWindow::onRunProject);

    actCleanProject_ = new QAction(QIcon::fromTheme(QStringLiteral("edit-clear-all")),
                                   tr("&Clean Project"), this);
    actCleanProject_->setStatusTip(
        tr("Project: remove the build products of the selected configuration"));
    connect(actCleanProject_, &QAction::triggered, this, &MainWindow::onCleanProject);

    actRebuildProject_ = new QAction(tr("Re&build Project"), this);
    actRebuildProject_->setStatusTip(tr("Project: clean, then build"));
    connect(actRebuildProject_, &QAction::triggered, this,
            &MainWindow::onRebuildProject);

    actInstallProject_ = new QAction(tr("&Install Project"), this);
    actInstallProject_->setStatusTip(
        tr("Project: install the build output to its install prefix"));
    connect(actInstallProject_, &QAction::triggered, this,
            &MainWindow::onInstallProject);

    actDeployProject_ = new QAction(tr("&Deploy Project"), this);
    actDeployProject_->setStatusTip(
        tr("Project: package the build output for distribution"));
    connect(actDeployProject_, &QAction::triggered, this,
            &MainWindow::onDeployProject);

    actShowCompileCommand_ =
        new QAction(tr("Show &Compile Command"), this);
    actShowCompileCommand_->setStatusTip(
        tr("Project: the command compile_commands.json records for the "
           "current file"));
    connect(actShowCompileCommand_, &QAction::triggered, this,
            &MainWindow::onShowCompileCommand);

    actRunConfig_ = new QAction(tr("Run Con&figuration..."), this);
    actRunConfig_->setStatusTip(
        tr("Edit the program arguments, working directory and environment "
           "variables used when the project runs"));
    connect(actRunConfig_, &QAction::triggered, this,
            &MainWindow::onRunConfiguration);

    actCloseProject_ = new QAction(tr("&Close Project"), this);
    actCloseProject_->setStatusTip(tr("Forget the open project and its build tree"));
    connect(actCloseProject_, &QAction::triggered, this, &MainWindow::onCloseProject);

    // --- git --------------------------------------------------------------
    actGitRefresh_ = new QAction(tr("&Refresh Status"), this);
    actGitRefresh_->setStatusTip(tr("Re-read the working tree and show every change"));
    connect(actGitRefresh_, &QAction::triggered, this, &MainWindow::onGitRefresh);

    actGitStageAll_ = new QAction(tr("Stage &All Changes"), this);
    actGitStageAll_->setStatusTip(tr("git add -A — stage every change, including deletions"));
    connect(actGitStageAll_, &QAction::triggered, this, &MainWindow::onGitStageAll);

    actGitUnstageAll_ = new QAction(tr("&Unstage All Changes"), this);
    actGitUnstageAll_->setStatusTip(tr("git reset — take everything back out of the index"));
    connect(actGitUnstageAll_, &QAction::triggered, this, &MainWindow::onGitUnstageAll);

    actGitCommit_ = new QAction(tr("&Commit..."), this);
    actGitCommit_->setStatusTip(tr("Commit what is staged, with a message you type"));
    connect(actGitCommit_, &QAction::triggered, this, &MainWindow::onGitCommit);

    actGitLog_ = new QAction(tr("Show &History..."), this);
    actGitLog_->setStatusTip(tr("Browse commits and preview each commit's diff"));
    connect(actGitLog_, &QAction::triggered, this, &MainWindow::onGitLog);

    actGitDiff_ = new QAction(tr("Diff &Working Tree"), this);
    actGitDiff_->setStatusTip(tr("Show the unstaged changes of the active file"));
    connect(actGitDiff_, &QAction::triggered, this, [this] { showGitDiff(false); });

    actGitDiffStaged_ = new QAction(tr("Diff &Staged"), this);
    actGitDiffStaged_->setStatusTip(tr("Show the staged changes of the active file"));
    connect(actGitDiffStaged_, &QAction::triggered, this, [this] { showGitDiff(true); });

    actGitBranches_ = new QAction(tr("&Branches, Tags, Remotes, Stash..."), this);
    actGitBranches_->setStatusTip(
        tr("Manage branches, tags, remotes, stashes, submodules and worktrees"));
    connect(actGitBranches_, &QAction::triggered, this, &MainWindow::onGitBranches);

    actGitClone_ = new QAction(tr("&Clone Repository..."), this);
    actGitClone_->setStatusTip(tr("Clone a remote repository with the guided wizard"));
    connect(actGitClone_, &QAction::triggered, this, &MainWindow::onGitClone);

    actGitInit_ = new QAction(tr("&Initialise Repository..."), this);
    actGitInit_->setStatusTip(tr("git init in the directory git would run in"));
    connect(actGitInit_, &QAction::triggered, this, &MainWindow::onGitInit);

    actGitRefresh_->setEnabled(false);
    actGitStageAll_->setEnabled(false);
    actGitUnstageAll_->setEnabled(false);
    actGitCommit_->setEnabled(false);
    actGitLog_->setEnabled(false);
    actGitDiff_->setEnabled(false);
    actGitDiffStaged_->setEnabled(false);
    actGitBranches_->setEnabled(false);
    actGitClone_->setEnabled(LightCpp::App::GitClient::isAvailable());

    // Stable object names: this is the address space plugins use through
    // IdeServices::setActionText / actionText. The names are the ids the
    // plugin API documents (e.g. "actionNew", "actionBuildProject").
    const QHash<QAction*, QString> actionNames = {
        {actNew_, "actionNew"},
        {actOpen_, "actionOpen"},
        {actOpenFolder_, "actionOpenFolder"},
        {actSave_, "actionSave"},
        {actSaveAs_, "actionSaveAs"},
        {actSaveAll_, "actionSaveAll"},
        {actExit_, "actionExit"},
        {actToggleExplorer_, "actionToggleExplorer"},
        {actToggleOutput_, "actionToggleOutput"},
        {actToggleProjectPanel_, "actionToggleProjectPanel"},
        {actToggleGitPanel_, "actionToggleGitPanel"},
        {actToggleDebugPanel_, "actionToggleDebugPanel"},
        {actToggleTestsPanel_, "actionToggleTestsPanel"},
        {actToggleOutlinePanel_, "actionToggleOutlinePanel"},
        {actTogglePluginsPanel_, "actionTogglePluginsPanel"},
        {actSyntaxCheck_, "actionSyntaxCheck"},
        {actCompile_, "actionCompile"},
        {actCompileRun_, "actionCompileRun"},
        {actRun_, "actionRun"},
        {actStopRun_, "actionStopRun"},
        {actToggleBreakpoint_, "actionToggleBreakpoint"},
        {actDebugStart_, "actionDebugStart"},
        {actDebugSelectTarget_, "actionDebugSelectTarget"},
        {actDebugStop_, "actionDebugStop"},
        {actDebugContinue_, "actionDebugContinue"},
        {actDebugPause_, "actionDebugPause"},
        {actDebugStepOver_, "actionDebugStepOver"},
        {actDebugStepInto_, "actionDebugStepInto"},
        {actDebugStepOut_, "actionDebugStepOut"},
        {actTestRefresh_, "actionTestRefresh"},
        {actTestRunAll_, "actionTestRunAll"},
        {actTestRunSelected_, "actionTestRunSelected"},
        {actTestRerun_, "actionTestRerun"},
        {actTestRerunFailed_, "actionTestRerunFailed"},
        {actTestStop_, "actionTestStop"},
        {actTestCoverage_, "actionTestCoverage"},
        {actSettings_, "actionSettings"},
        {actReloadSettings_, "actionReloadSettings"},
        {actOpenConfigDir_, "actionOpenConfigDir"},
        {actCommandPalette_, "actionCommandPalette"},
        {actMarkdownPreview_, "actionMarkdownPreview"},
        {actNotificationCenter_, "actionNotificationCenter"},
        {actOpenAnalysisPanel_, "actionOpenAnalysisPanel"},
        {actOpenTerminalPanel_, "actionOpenTerminalPanel"},
        {actOpenTestRunnerPanel_, "actionOpenTestRunnerPanel"},
        {actOpenDebugViewsPanel_, "actionOpenDebugViewsPanel"},
        {actAbout_, "actionAbout"},
        {actFold_, "actionFold"},
        {actUnfold_, "actionUnfold"},
        {actFoldAll_, "actionFoldAll"},
        {actUnfoldAll_, "actionUnfoldAll"},
        {actFind_, "actionFind"},
        {actFindNext_, "actionFindNext"},
        {actFindPrev_, "actionFindPrev"},
        {actReplace_, "actionReplace"},
        {actUndo_, "actionUndo"},
        {actRedo_, "actionRedo"},
        {actCut_, "actionCut"},
        {actCopy_, "actionCopy"},
        {actPaste_, "actionPaste"},
        {actSearchInProject_, "actionSearchInProject"},
        {actSwitchHeaderSource_, "actionSwitchHeaderSource"},
        {actGotoDeclaration_, "actionGotoDeclaration"},
        {actGotoImplementation_, "actionGotoImplementation"},
        {actFindReferences_, "actionFindReferences"},
        {actGoToSymbol_, "actionGoToSymbol"},
        {actRenameSymbol_, "actionRenameSymbol"},
        {actQuickFix_, "actionQuickFix"},
        {actToggleBookmark_, "actionToggleBookmark"},
        {actNextBookmark_, "actionNextBookmark"},
        {actPrevBookmark_, "actionPrevBookmark"},
        {actFormat_, "actionFormat"},
        {actFormatFolder_, "actionFormatFolder"},
        {actFormatProject_, "actionFormatProject"},
        {actOpenProject_, "actionOpenProject"},
        {actNewProject_, "actionNewProject"},
        {actConfigureProject_, "actionConfigureProject"},
        {actBuildProject_, "actionBuildProject"},
        {actBuildRunProject_, "actionBuildRunProject"},
        {actRunProject_, "actionRunProject"},
        {actCleanProject_, "actionCleanProject"},
        {actRebuildProject_, "actionRebuildProject"},
        {actInstallProject_, "actionInstallProject"},
        {actDeployProject_, "actionDeployProject"},
        {actShowCompileCommand_, "actionShowCompileCommand"},
        {actRunConfig_, "actionRunConfiguration"},
        {actCloseProject_, "actionCloseProject"},
        {actGitRefresh_, "actionGitRefresh"},
        {actGitStageAll_, "actionGitStageAll"},
        {actGitUnstageAll_, "actionGitUnstageAll"},
        {actGitCommit_, "actionGitCommit"},
        {actGitLog_, "actionGitLog"},
        {actGitDiff_, "actionGitDiff"},
        {actGitDiffStaged_, "actionGitDiffStaged"},
        {actGitBranches_, "actionGitBranches"},
        {actGitClone_, "actionGitClone"},
        {actGitInit_, "actionGitInit"},
    };
    for (auto it = actionNames.constBegin(); it != actionNames.constEnd();
         ++it) {
        it.key()->setObjectName(it.value());
    }
}

void MainWindow::syncSidePanelToggles()
{
    if (sideTabs_ == nullptr) {
        return;
    }
    const bool paneVisible = sideTabs_->panelVisible();
    const QList<QPair<QAction*, QWidget*>> pages = {
        {actToggleExplorer_, fileExplorer_},
        {actToggleProjectPanel_, projectManager_},
        {actToggleGitPanel_, gitPanel_},
        {actToggleDebugPanel_,
         debugView_ != nullptr ? static_cast<QWidget*>(debugView_) : nullptr},
        {actToggleTestsPanel_,
         testExplorer_ != nullptr ? static_cast<QWidget*>(testExplorer_)
                                  : nullptr},
        {actToggleOutlinePanel_, outlinePanel_},
        {actTogglePluginsPanel_, pluginPanel_},
    };
    for (const auto& [action, page] : pages) {
        if (action == nullptr) {
            continue;
        }
        QSignalBlocker blocker(action);
        action->setChecked(paneVisible && page != nullptr
                           && sideTabs_->currentWidget() == page);
    }
}

void MainWindow::createMenuBar()
{
    hostMenuBar_ = QMainWindow::menuBar();
    // Every menu carries a stable objectName: plugins address menus by id
    // (ide.ui.setMenuTitle("menuFile", ...)), so the ids are contract.
    auto* fileMenu = hostMenuBar_->addMenu(tr("&File"));
    fileMenu->setObjectName(QStringLiteral("menuFile"));
    fileMenu->addAction(actNew_);
    fileMenu->addAction(actOpen_);
    fileMenu->addAction(actOpenFolder_);
    fileMenu->addSeparator();
    fileMenu->addAction(actSave_);
    fileMenu->addAction(actSaveAs_);
    fileMenu->addAction(actSaveAll_);
    fileMenu->addSeparator();
    fileMenu->addAction(actExit_);

    auto* editMenu = hostMenuBar_->addMenu(tr("&Edit"));
    editMenu->setObjectName(QStringLiteral("menuEdit"));
    editMenu->addAction(actUndo_);
    editMenu->addAction(actRedo_);
    editMenu->addSeparator();
    editMenu->addAction(actCut_);
    editMenu->addAction(actCopy_);
    editMenu->addAction(actPaste_);
    editMenu->addSeparator();
    editMenu->addAction(actFind_);
    editMenu->addAction(actFindNext_);
    editMenu->addAction(actFindPrev_);
    editMenu->addAction(actReplace_);
    editMenu->addSeparator();
    editMenu->addAction(actSwitchHeaderSource_);
    editMenu->addSeparator();
    editMenu->addAction(actGotoDeclaration_);
    editMenu->addAction(actGotoImplementation_);
    editMenu->addAction(actFindReferences_);
    editMenu->addAction(actGoToSymbol_);
    editMenu->addSeparator();
    editMenu->addAction(actRenameSymbol_);
    editMenu->addAction(actQuickFix_);
    editMenu->addSeparator();
    editMenu->addAction(actToggleBookmark_);
    editMenu->addAction(actNextBookmark_);
    editMenu->addAction(actPrevBookmark_);
    editMenu->addSeparator();
    editMenu->addAction(actFormat_);
    editMenu->addAction(actFormatFolder_);
    editMenu->addSeparator();
    auto* foldingMenu = editMenu->addMenu(tr("&Folding"));
    foldingMenu->setObjectName(QStringLiteral("menuFolding"));
    foldingMenu->addAction(actFold_);
    foldingMenu->addAction(actUnfold_);
    foldingMenu->addSeparator();
    foldingMenu->addAction(actFoldAll_);
    foldingMenu->addAction(actUnfoldAll_);
    editMenu->addSeparator();
    editMenu->addAction(actSettings_);

    auto* projectMenu = hostMenuBar_->addMenu(tr("&Project"));
    projectMenu->setObjectName(QStringLiteral("menuProject"));
    // One home for the whole project workflow: create, open, search, build,
    // run, stop, format and close all sit in the Project menu instead of
    // being split across File, Edit, View and Tools.
    projectMenu->addAction(actNewProject_);
    projectMenu->addAction(actOpenProject_);
    projectMenu->addAction(actCloseProject_);
    projectMenu->addSeparator();
    projectMenu->addAction(actSearchInProject_);
    projectMenu->addSeparator();
    projectMenu->addAction(actConfigureProject_);
    projectMenu->addAction(actBuildProject_);
    projectMenu->addAction(actRebuildProject_);
    projectMenu->addAction(actCleanProject_);
    projectMenu->addAction(actBuildRunProject_);
    projectMenu->addAction(actRunProject_);
    projectMenu->addAction(actStopRun_);
    projectMenu->addAction(actRunConfig_);
    projectMenu->addSeparator();
    projectMenu->addAction(actInstallProject_);
    projectMenu->addAction(actDeployProject_);
    projectMenu->addSeparator();
    projectMenu->addAction(actShowCompileCommand_);
    projectMenu->addSeparator();
    projectMenu->addAction(actFormatProject_);

    auto* toolsMenu = hostMenuBar_->addMenu(tr("&Tools"));
    toolsMenu->setObjectName(QStringLiteral("menuTools"));
    toolsMenu->addAction(actSyntaxCheck_);
    toolsMenu->addAction(actReloadSettings_);
    toolsMenu->addAction(actOpenConfigDir_);
    toolsMenu->addSeparator();
    toolsMenu->addAction(actCompile_);
    toolsMenu->addAction(actCompileRun_);
    toolsMenu->addAction(actRun_);
    toolsMenu->addAction(actStopRun_);
    toolsMenu->addSeparator();
    toolsMenu->addAction(actOpenAnalysisPanel_);
    toolsMenu->addAction(actOpenTerminalPanel_);

    auto* debugMenu = hostMenuBar_->addMenu(tr("&Debug"));
    debugMenu->setObjectName(QStringLiteral("menuDebug"));
    debugMenu->addAction(actToggleBreakpoint_);
    debugMenu->addSeparator();
    debugMenu->addAction(actDebugStart_);
    debugMenu->addAction(actDebugSelectTarget_);
    if (actDebugAttach_ != nullptr) {
        debugMenu->addAction(actDebugAttach_);
    }
    debugMenu->addAction(actDebugStop_);
    debugMenu->addSeparator();
    debugMenu->addAction(actDebugContinue_);
    if (actDebugPause_ != nullptr) {
        debugMenu->addAction(actDebugPause_);
    }
    debugMenu->addAction(actDebugStepOver_);
    debugMenu->addAction(actDebugStepInto_);
    debugMenu->addAction(actDebugStepOut_);
    debugMenu->addSeparator();
    if (actDebugLogWindow_ != nullptr) {
        debugMenu->addAction(actDebugLogWindow_);
    }
    debugMenu->addAction(actOpenDebugViewsPanel_);

    // Mnemonic collision: "&Tests" and "&Tools" both want Alt+T, and Tools is
    // created first, so Alt+T always opened Tools and the Tests menu had no
    // keyboard route at all. "&Tests" underlined T; the F/E/P/T/D/V/G/H of
    // the other menus leave S free, so the "s" carries the mnemonic (Alt+S).
    auto* testMenu = hostMenuBar_->addMenu(tr("Te&sts"));
    testMenu->setObjectName(QStringLiteral("menuTests"));
    testMenu->addAction(actTestRefresh_);
    testMenu->addSeparator();
    testMenu->addAction(actTestRunAll_);
    testMenu->addAction(actTestRunSelected_);
    testMenu->addAction(actTestRerun_);
    testMenu->addAction(actTestRerunFailed_);
    testMenu->addAction(actTestStop_);
    testMenu->addSeparator();
    testMenu->addAction(actTestCoverage_);
    testMenu->addAction(actOpenTestRunnerPanel_);

    auto* viewMenu = hostMenuBar_->addMenu(tr("&View"));
    viewMenu->setObjectName(QStringLiteral("menuView"));
    viewMenu->addAction(actToggleExplorer_);
    if (actToggleProjectPanel_ != nullptr) {
        viewMenu->addAction(actToggleProjectPanel_);
    }
    if (actToggleGitPanel_ != nullptr) {
        viewMenu->addAction(actToggleGitPanel_);
    }
    if (actToggleDebugPanel_ != nullptr) {
        viewMenu->addAction(actToggleDebugPanel_);
    }
    if (actToggleTestsPanel_ != nullptr) {
        viewMenu->addAction(actToggleTestsPanel_);
    }
    if (actToggleOutlinePanel_ != nullptr) {
        viewMenu->addAction(actToggleOutlinePanel_);
    }
    if (actTogglePluginsPanel_ != nullptr) {
        viewMenu->addAction(actTogglePluginsPanel_);
    }
    viewMenu->addSeparator();
    viewMenu->addAction(actToggleOutput_);
    viewMenu->addSeparator();
    viewMenu->addAction(actCommandPalette_);
    viewMenu->addAction(actMarkdownPreview_);
    viewMenu->addAction(actNotificationCenter_);

    auto* gitMenu = hostMenuBar_->addMenu(tr("&Git"));
    gitMenu->setObjectName(QStringLiteral("menuGit"));
    gitMenu->addAction(actGitRefresh_);
    gitMenu->addSeparator();
    gitMenu->addAction(actGitStageAll_);
    gitMenu->addAction(actGitUnstageAll_);
    gitMenu->addAction(actGitCommit_);
    gitMenu->addSeparator();
    gitMenu->addAction(actGitLog_);
    gitMenu->addAction(actGitDiff_);
    gitMenu->addAction(actGitDiffStaged_);
    gitMenu->addSeparator();
    gitMenu->addAction(actGitBranches_);
    gitMenu->addSeparator();
    gitMenu->addAction(actGitClone_);
    gitMenu->addAction(actGitInit_);

    auto* helpMenu = hostMenuBar_->addMenu(tr("&Help"));
    helpMenu->setObjectName(QStringLiteral("menuHelp"));
    helpMenu->addAction(actAbout_);
}

void MainWindow::createToolBar()
{
    auto* tb = addToolBar(tr("Main"));
    tb->setMovable(false);
    tb->setIconSize(QSize(20, 20));
    tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    tb->addAction(actNew_);
    tb->addAction(actOpen_);
    tb->addAction(actSave_);
    tb->addAction(actSaveAll_);
    tb->addSeparator();
    tb->addAction(actCompile_);
    tb->addAction(actCompileRun_);
    tb->addAction(actRun_);
    tb->addSeparator();
    tb->addAction(actBuildProject_);
    tb->addAction(actBuildRunProject_);
    tb->addAction(actRunProject_);
    tb->addSeparator();
    projectTargetCombo_ = new QComboBox(tb);
    projectTargetCombo_->setObjectName(QStringLiteral("projectTargetCombo"));
    projectTargetCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    projectTargetCombo_->setToolTip(
        tr("Project: the build target used by Build, Clean, Rebuild, Install "
           "and Deploy"));
    projectTargetCombo_->addItem(tr("All targets"), QString());
    projectTargetCombo_->setEnabled(false);
    connect(projectTargetCombo_, &QComboBox::currentIndexChanged, this,
            [this](int) {
        if (projectTargetCombo_ == nullptr) {
            return;
        }
        projectTarget_ = projectTargetCombo_->currentData().toString();
        updateProjectActions();
    });
    tb->addWidget(projectTargetCombo_);

    // Everything past the spacer goes to the far right, which is where a
    // build configuration belongs: it is a setting, not an action.
    auto* spacer = new QWidget(tb);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);
    tb->addWidget(createKitWidget());
    tb->addWidget(createBuildConfigurationWidget());
}

QWidget* MainWindow::createKitWidget()
{
    auto* container = new QWidget(this);
    auto* layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 4, 0);
    layout->setSpacing(6);

    layout->addWidget(new QLabel(tr("Kit:"), container));

    kitCombo_ = new QComboBox(container);
    kitCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    kitCombo_->setToolTip(
        tr("The build environment used to compile and to resolve includes.\n"
           "Defined in config/kits.json next to the executable."));
    // Picking a kit changes the compiler (and with it which headers clangd
    // must resolve against) and the configuration list below it.
    connect(kitCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0) {
            return;
        }
        const auto kit = activeKit();
        if (kit.has_value()) {
            outputPanel_->appendBuildOutput(
                tr("Kit: %1 (%2)").arg(kit->name.isEmpty() ? kit->id : kit->name,
                                       kit->cppCompiler));
        }
        applyToolchainHeaders();
        applyPreferences();  // kit styles (clang-format/clangd) follow the kit
        syncConfigCombo();
        // A different kit means a different compiler, so whatever was built
        // is no longer the thing this kit produces. syncConfigCombo() blocks
        // its own signals, so the configuration combo cannot report this.
        invalidateBuiltExecutables();
    });
    layout->addWidget(kitCombo_);
    return container;
}

void MainWindow::syncKitUi()
{
    if (kitCombo_ == nullptr) {
        return;
    }
    const QString previous = kitCombo_->currentData().toString();
    QSignalBlocker blocker(kitCombo_);
    kitCombo_->clear();
    // Enabled, usable kits only: a kit missing a compiler is not selectable.
    for (const LightCpp::Settings::Kit& kit : settings_->kits()) {
        if (!kit.enabled || !kit.isValid()) {
            continue;
        }
        kitCombo_->addItem(kit.name.isEmpty() ? kit.id : kit.name, kit.id);
    }
    // The settings' default kit wins; otherwise keep the previous choice,
    // otherwise the first entry.
    int index = kitCombo_->findData(settings_->defaults().defaultKitId);
    if (index < 0) {
        index = kitCombo_->findData(previous);
    }
    if (index < 0) {
        index = kitCombo_->count() > 0 ? 0 : -1;
    }
    kitCombo_->setCurrentIndex(index);
    syncConfigCombo();
}

QWidget* MainWindow::createBuildConfigurationWidget()
{
    auto* container = new QWidget(this);
    auto* layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 4, 0);
    layout->setSpacing(6);

    layout->addWidget(new QLabel(tr("Configuration:"), container));

    configCombo_ = new QComboBox(container);
    // The entries are the active kit's buildConfigurations (Debug/Release
    // when the kit defines none); what the toolbar shows is exactly the
    // name the kit's flags are looked up by, and for CMake projects it is
    // also the CMAKE_BUILD_TYPE spelling.
    configCombo_->setToolTip(
        tr("Flags used when compiling, taken from the kit's build "
           "configurations.\n"
           "Debug adds debug info and leaves optimisation off;\n"
           "Release optimises and defines NDEBUG."));
    connect(configCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
        outputPanel_->appendBuildOutput(
            tr("Build configuration: %1").arg(currentBuildConfigurationName()));
        // The binaries on disk belong to the configuration that was selected
        // when they were built. Keeping them cached here is how Run/Debug(F4)
        // ends up starting the old Debug build while the toolbar says Release.
        invalidateBuiltExecutables();
    });
    syncConfigCombo();
    layout->addWidget(configCombo_);
    return container;
}

void MainWindow::syncConfigCombo()
{
    if (configCombo_ == nullptr) {
        return;
    }
    const QString previous = configCombo_->currentData().toString();
    QSignalBlocker blocker(configCombo_);
    configCombo_->clear();
    QStringList names = {QStringLiteral("Debug"), QStringLiteral("Release")};
    const auto kit = activeKit();
    if (kit.has_value()) {
        names = settings_->buildConfigurationNames(*kit);
    }
    for (const QString& name : names) {
        configCombo_->addItem(name, name);
    }
    // Keep the previous selection when the new list still has it; else the
    // settings' default configuration; else Debug; else the first entry.
    int index = configCombo_->findData(previous);
    if (index < 0) {
        index = configCombo_->findData(
            settings_->defaults().defaultBuildConfiguration);
    }
    if (index < 0) {
        index = configCombo_->findData(QStringLiteral("Debug"));
    }
    if (index < 0) {
        index = configCombo_->count() > 0 ? 0 : -1;
    }
    configCombo_->setCurrentIndex(index);
}

QString MainWindow::currentBuildConfigurationName() const
{
    if (configCombo_ == nullptr) {
        return QStringLiteral("Debug");
    }
    const QString name = configCombo_->currentData().toString();
    return name.isEmpty() ? QStringLiteral("Debug") : name;
}

LightCpp::Project::BuildConfiguration MainWindow::buildConfiguration() const
{
    // Parsed back through the same function CMake settings are read with, so
    // an unexpected label degrades to the default instead of crashing.
    return LightCpp::Project::buildConfigurationFromName(
               currentBuildConfigurationName())
        .value_or(LightCpp::Project::BuildConfiguration::Debug);
}

std::optional<LightCpp::Settings::Kit> MainWindow::activeKit() const
{
    if (settings_ == nullptr || kitCombo_ == nullptr) {
        return std::nullopt;
    }
    const QString id = kitCombo_->currentData().toString();
    if (id.isEmpty()) {
        return std::nullopt;
    }
    return settings_->kit(id);
}

bool MainWindow::isMsvcKit(const LightCpp::Settings::Kit& kit) const
{
    // The family the kit declares is authoritative; a kit that names cl.exe
    // outright (no family, or one that does not cover MSVC) is MSVC too.
    // Anything else is treated as GNU/clang-style.
    return kit.compilerFamily.compare(QLatin1String("msvc"),
                                      Qt::CaseInsensitive) == 0
           || kit.cppCompiler.endsWith(QLatin1String("cl.exe"),
                                       Qt::CaseInsensitive);
}

bool MainWindow::activeKitIsMsvc() const
{
    const auto kit = activeKit();
    return kit.has_value() && isMsvcKit(*kit);
}

QString MainWindow::kitToolchainDirectory() const
{
    const auto kit = activeKit();
    if (!kit.has_value()) {
        return {};
    }
    const QString compiler = !kit->cCompiler.isEmpty() ? kit->cCompiler
                                                       : kit->cppCompiler;
    if (compiler.isEmpty()) {
        return {};
    }
    return QFileInfo(compiler).absolutePath();
}

QString MainWindow::resolveBuildTool(const QString& role,
                                     const QString& executable) const
{
    const auto executableNames = [&executable] {
        QStringList names{executable};
        if (!executable.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive)) {
            names.append(executable + QStringLiteral(".exe"));
        }
        return names;
    };

    const auto usable = [](const QString& path) {
        const QFileInfo info(path);
        return info.isFile() && info.isExecutable();
    };

    const auto warnFallback = [this, &role](const QString& configured,
                                            const QString& fallback) {
        const QString message =
            fallback.isEmpty()
                ? tr("Kit tool '%1' path is invalid (%2); no fallback found.")
                      .arg(role, configured)
                : tr("Kit tool '%1' path is invalid (%2); falling back to %3.")
                      .arg(role, configured, fallback);
        if (outputPanel_ != nullptr) {
            outputPanel_->appendBuildOutput(tr("Warning: %1").arg(message));
        }
        if (statusBar() != nullptr) {
            statusBar()->showMessage(message, 5000);
        }
    };

    const auto kit = activeKit();
    if (kit.has_value()) {
        const QString configured = kit->buildTools.value(role).trimmed();
        if (!configured.isEmpty()) {
            if (usable(configured)) {
                return QFileInfo(configured).absoluteFilePath();
            }
            if (!configured.contains(QLatin1Char('/'))
                && !configured.contains(QLatin1Char('\\'))) {
                const QString configuredOnPath =
                    QStandardPaths::findExecutable(configured);
                if (!configuredOnPath.isEmpty()) {
                    return configuredOnPath;
                }
            }
            for (const QString& name : executableNames()) {
                const QString onPath = QStandardPaths::findExecutable(name);
                if (!onPath.isEmpty()) {
                    warnFallback(configured, onPath);
                    return onPath;
                }
            }
            warnFallback(configured, QString());
        }
    }

    for (const QString& name : executableNames()) {
        const QString onPath = QStandardPaths::findExecutable(name);
        if (!onPath.isEmpty()) {
            return onPath;
        }
    }

    // MSVC kits usually come from a Visual Studio install whose CMake and
    // Ninja are not on PATH. They live under Common7/IDE and are the versions
    // that install's toolset expects, so use them when nothing else has them.
    QString clPath;
    if (kit.has_value() && isMsvcKit(*kit)) {
        clPath = kit->cppCompiler;
    }
    if (clPath.isEmpty() && msvcToolchain_.isValid()) {
        clPath = msvcToolchain_.clPath;
    }
    if (!clPath.isEmpty()) {
        LightCpp::App::Msvc::Toolchain toolchain;
        toolchain.clPath = clPath;
        // Derive from the kit's own compiler first: several Visual Studios can
        // be installed side by side, and the detected one need not be the one
        // this kit was configured against.
        toolchain.installRoot =
            LightCpp::App::Msvc::installRootFromCompiler(clPath);
        if (toolchain.installRoot.isEmpty()) {
            toolchain.installRoot = msvcToolchain_.installRoot;
        }
        const QString bundled =
            LightCpp::App::Msvc::findBundledBuildTool(toolchain, role);
        if (!bundled.isEmpty()) {
            return bundled;
        }
    }

    const QString bundledDir = ToolchainPaths::mingwBin();
    if (!bundledDir.isEmpty()) {
        for (const QString& name : executableNames()) {
            const QString candidate = QDir(bundledDir).filePath(name);
            if (usable(candidate)) {
                return candidate;
            }
        }
    }

    return executable;
}

void MainWindow::ensureMsvcToolchainDetected()
{
    // The detection runs on its own thread from startup on; a build can be the
    // first thing that needs its answer. Wait for it — bounded, and the status
    // bar says why the window pauses — instead of reporting "no toolchain" for
    // something still being looked up.
    if (msvcDetector_ == nullptr || !msvcDetector_->isRunning()) {
        return;
    }
    statusBar()->showMessage(tr("Looking for the MSVC toolchain…"));
    const bool done = msvcDetector_->waitForFinished();
    statusBar()->clearMessage();
    if (done) {
        // Blocking here means the queued detected() has not been delivered yet
        // (that needs the event loop), so apply the result directly; the later
        // copy is a no-op.
        onMsvcDetected(msvcDetector_->result());
    }
}

void MainWindow::invalidateBuiltExecutables()
{
    const bool hadOne = !lastProjectExe_.isEmpty() || !lastBuildExe_.isEmpty();
    lastProjectExe_.clear();
    lastBuildExe_.clear();
    lastSingleBuildMs_ = 0;
    lastProjectBuildMs_ = 0;
    if (hadOne && outputPanel_ != nullptr) {
        outputPanel_->appendBuildOutput(
            tr("Build output for the previous selection dropped — build again "
               "before running."));
    }
    updateProjectActions();
}

void MainWindow::createStatusBar()
{
    statusCursor_->setText(tr("Ln 1, Col 1"));
    statusFile_->setText(tr("Untitled"));

    // Branch / drift / dirty marker. Hidden until a repository turns up: a
    // folder outside git must not show a git slot at all. It reports, it does
    // not act.
    statusGit_->setObjectName(QStringLiteral("statusGit"));
    statusGit_->setToolTip(tr("Git branch and working tree state"));
    statusGit_->hide();

    // Encoding combo — rightmost in the status bar.
    // Layout: [UTF-8, ANSI (<local name>), <other encodings alphabetical>]
    // The user can change it to re-open the file with a forced codec.
    const QList<ComboEntry> entries = buildEncodingList();
    for (const ComboEntry& e : entries) {
        encodingCombo_->addItem(e.display,
                                QVariant::fromValue(e.encoding));
    }
    encodingCombo_->setMinimumWidth(160);
    connect(encodingCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onEncodingChanged);

    // Line-ending combo — sits next to the encoding drop-down. Shows the
    // active buffer's line endings (LF or CRLF); picking one sets a per-tab
    // override that the next save honours, converting the whole buffer.
    if (eolCombo_ == nullptr) {
        eolCombo_ = new QComboBox(this);
    }
    eolCombo_->clear();
    eolCombo_->addItems({QStringLiteral("LF"), QStringLiteral("CRLF"),
                         QStringLiteral("CR")});
    eolCombo_->setToolTip(
        tr("Line endings of the active file. LF saves with \\n, CRLF with "
           "\\r\\n, CR with \\r; the choice applies when the file is saved."));
    connect(eolCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onEolChanged);

    // File-type picker: the IDE core offers plain text; plugins add the rest
    // (C++, Rust, Go, JSON/JSONL, CSS, ...). Selecting one retargets both the
    // highlighter and the language server for the active buffer.
    fileTypeCombo_->setObjectName(QStringLiteral("statusFileType"));
    fileTypeCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    fileTypeCombo_->setMinimumWidth(96);
    fileTypeCombo_->addItem(tr("Plain Text"), QStringLiteral("plaintext"));
    fileTypeCombo_->setToolTip(
        tr("File type of the active buffer. Choosing a plugin-provided type "
           "switches syntax highlighting and the language server; new "
           "Untitled files use the default from Settings."));
    connect(fileTypeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onFileTypeChanged);

    // Clickable entry point to the notification history, kept beside the
    // other permanent widgets so it is reachable even after every toast has
    // auto-dismissed.
    statusNotifications_ = new QToolButton(this);
    statusNotifications_->setObjectName(QStringLiteral("statusNotifications"));
    statusNotifications_->setAutoRaise(true);
    statusNotifications_->setText(tr("Notifications"));
    statusNotifications_->setToolTip(tr("Open the notification history"));
    connect(statusNotifications_, &QToolButton::clicked, this, [this] {
        ensureNotificationCenter();
        notificationCenter_->showHistory();
    });
    statusBar()->addWidget(statusFile_, 3);
    statusBar()->addPermanentWidget(statusNotifications_);
    // statusGit_ is NOT added here: a hidden permanent widget still leaves
    // its separator behind in the status bar, so the slot is inserted only
    // when a repository actually reports in (onGitStatusReady) and removed
    // again the moment it is gone.
    statusBar()->addPermanentWidget(fileTypeCombo_);
    statusBar()->addPermanentWidget(statusCursor_);
    statusBar()->addPermanentWidget(eolCombo_);
    statusBar()->addPermanentWidget(encodingCombo_);
    updateFileTypeCombo(nullptr);
}

// ---------------------------------------------------------------------------
// Slots
// ---------------------------------------------------------------------------
void MainWindow::onNewFile()
{
    const QString title = tr("Untitled-%1").arg(++untitledCounter_);
    CodeEditor* ed = createEditorTab(title);
    ed->setEncodingLabel(QStringLiteral("UTF-8"));
    // The settings decide what a new buffer starts as. Only "plaintext" is
    // built into the IDE; every other id names a plugin-provided type, and
    // applyFileType() gives the buffer a virtual path whose extension routes
    // both the highlighter and the language server to that plugin.
    applyFileType(ed, defaultFileTypeId());
    updateEncodingCombo(ed);
    updateEolCombo(ed);
}

QString MainWindow::sourceFileFilter() const
{
    QStringList patterns;
    if (pluginManager_ != nullptr) {
        for (const LightCpp::Plugin::SyntaxHighlighterProvider* provider :
             pluginManager_->highlighterProviders()) {
            if (provider != nullptr) {
                patterns.append(provider->filePatterns());
            }
        }
    }
    patterns.removeDuplicates();
    patterns.sort(Qt::CaseInsensitive);
    if (patterns.isEmpty()) {
        return {};
    }
    return tr("Source Files (%1)").arg(patterns.join(QLatin1Char(' ')));
}

namespace {

/// The extension of a simple "*.ext" glob, dot included. Compound patterns
/// (CMakeLists.txt, *.{cpp,h}) are not file types the picker can offer.
QString simpleExtension(const QString& pattern)
{
    if (!pattern.startsWith(QLatin1String("*."))
        || pattern.indexOf(QLatin1Char('*'), 1) >= 0
        || pattern.contains(QLatin1Char('?'))
        || pattern.contains(QLatin1Char('/'))) {
        return {};
    }
    return pattern.mid(1).toLower();
}

}  // namespace

void MainWindow::rebuildFileTypeCatalog()
{
    fileTypes_.clear();
    FileTypeInfo plain;
    plain.id = QStringLiteral("plaintext");
    plain.displayName = tr("Plain Text");
    plain.languageId = QStringLiteral("plaintext");
    plain.plainText = true;
    fileTypes_.append(plain);

    if (pluginManager_ != nullptr) {
        // One entry per language variant, not per extension. C++ alone has
        // seven extensions and headers five; listing each extension made the
        // picker show repeated "C++" / "C/C++ Header" rows. Extensions that
        // name the same (language, display name) are aliases of one type;
        // the canonical extension is chosen below.
        QSet<QString> seenExtensions;
        QHash<QString, int> groupIndex;
        const auto addExtension = [&](const QString& extension,
                                      const QString& languageId,
                                      const QString& displayName) {
            const QString ext = extension.toLower();
            if (ext.isEmpty() || seenExtensions.contains(ext)) {
                return;
            }
            seenExtensions.insert(ext);
            const QString lang = languageId.trimmed();
            QString label = displayName.trimmed();
            if (label.isEmpty()) {
                label = ext.mid(1).toUpper();
            }
            const QString key = lang.toLower() + QChar(0x1f) + label.toLower();
            const auto it = groupIndex.constFind(key);
            if (it == groupIndex.constEnd()) {
                FileTypeInfo type;
                type.id = ext.mid(1);
                type.extension = ext;
                type.aliases = {ext};
                type.languageId = lang.isEmpty() ? ext.mid(1) : lang;
                type.displayName = label;
                groupIndex.insert(key, fileTypes_.size());
                fileTypes_.append(type);
            } else {
                FileTypeInfo& type = fileTypes_[it.value()];
                if (!type.aliases.contains(ext)) {
                    type.aliases.append(ext);
                }
            }
        };

        for (const LightCpp::Plugin::SyntaxHighlighterProvider* provider :
             pluginManager_->highlighterProviders()) {
            if (provider == nullptr) {
                continue;
            }
            for (const QString& pattern : provider->filePatterns()) {
                const QString extension = simpleExtension(pattern);
                if (extension.isEmpty()) {
                    continue;
                }
                addExtension(extension, provider->languageId(),
                             provider->displayNameForFile(QStringLiteral("x")
                                                          + extension));
            }
        }
        // A plugin may provide only a language server (no highlighter); its
        // claimed extensions still need to be selectable.
        for (const LightCpp::Plugin::LanguageServerProvider* provider :
             pluginManager_->languageServers()) {
            if (provider == nullptr) {
                continue;
            }
            for (const QString& pattern : provider->filePatterns()) {
                const QString extension = simpleExtension(pattern);
                if (extension.isEmpty()) {
                    continue;
                }
                addExtension(extension, provider->languageId(),
                             extension.mid(1).toUpper());
            }
        }
    }

    // Pick a stable canonical extension per type and make it the first alias.
    // C++ maps to .cpp, C to .c, a header to .h; any other type keeps the
    // first extension its plugin listed.
    static const QStringList preferredExtensions = {
        QStringLiteral(".cpp"), QStringLiteral(".c"),
        QStringLiteral(".h"), QStringLiteral(".hpp")};
    for (int i = 1; i < fileTypes_.size(); ++i) {
        FileTypeInfo& type = fileTypes_[i];
        type.aliases.removeDuplicates();
        QString canonical = type.extension;
        for (const QString& preferred : preferredExtensions) {
            if (type.aliases.contains(preferred)) {
                canonical = preferred;
                break;
            }
        }
        type.extension = canonical;
        type.id = canonical.mid(1);
        type.aliases.removeAll(canonical);
        type.aliases.prepend(canonical);
    }

    std::sort(fileTypes_.begin() + 1, fileTypes_.end(),
              [](const FileTypeInfo& left, const FileTypeInfo& right) {
                  return left.displayName.localeAwareCompare(right.displayName)
                         < 0;
              });
    if (fileTypeForIdOrLanguage(defaultFileType_) == nullptr) {
        defaultFileType_ = QStringLiteral("plaintext");
    }
    if (fileTypeCombo_ != nullptr) {
        const QString current = fileTypeCombo_->currentData().toString();
        updatingFileTypeCombo_ = true;
        fileTypeCombo_->clear();
        for (const FileTypeInfo& type : fileTypes_) {
            fileTypeCombo_->addItem(type.displayName, type.id);
        }
        int index = fileTypeCombo_->findData(current);
        if (index < 0) {
            index = fileTypeCombo_->findData(QStringLiteral("plaintext"));
        }
        fileTypeCombo_->setCurrentIndex(qMax(0, index));
        updatingFileTypeCombo_ = false;
    }
    updateFileTypeCombo(currentEditor());
}

QList<QPair<QString, QString>> MainWindow::fileTypeChoices() const
{
    QList<QPair<QString, QString>> choices;
    choices.reserve(fileTypes_.size());
    for (const FileTypeInfo& type : fileTypes_) {
        choices.append({type.id, type.displayName});
    }
    if (choices.isEmpty()) {
        choices.append({QStringLiteral("plaintext"), tr("Plain Text")});
    }
    return choices;
}

const MainWindow::FileTypeInfo* MainWindow::fileTypeForId(
    const QString& id) const
{
    for (const FileTypeInfo& type : fileTypes_) {
        if (type.id.compare(id, Qt::CaseInsensitive) == 0) {
            return &type;
        }
    }
    return nullptr;
}

const MainWindow::FileTypeInfo* MainWindow::fileTypeForIdOrLanguage(
    const QString& value) const
{
    if (value.isEmpty()) {
        return nullptr;
    }
    if (const FileTypeInfo* byId = fileTypeForId(value)) {
        return byId;
    }
    // Old settings and picker ids used an extension ("cc", "hpp", ...).
    // Resolve them to the canonical type so saved defaults keep working.
    const QString ext = value.startsWith(QLatin1Char('.'))
                            ? value.toLower()
                            : QLatin1Char('.') + value.toLower();
    for (const FileTypeInfo& type : fileTypes_) {
        for (const QString& alias : type.aliases) {
            if (alias.compare(ext, Qt::CaseInsensitive) == 0) {
                return &type;
            }
        }
    }
    for (const FileTypeInfo& type : fileTypes_) {
        if (type.languageId.compare(value, Qt::CaseInsensitive) == 0) {
            return &type;
        }
    }
    return nullptr;
}

const MainWindow::FileTypeInfo* MainWindow::fileTypeForPath(
    const QString& path) const
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (!suffix.isEmpty()) {
        const QString extension = QLatin1Char('.') + suffix;
        for (const FileTypeInfo& type : fileTypes_) {
            if (type.extension.compare(extension, Qt::CaseInsensitive) == 0
                || type.aliases.contains(extension, Qt::CaseInsensitive)) {
                return &type;
            }
        }
    }
    return fileTypeForId(QStringLiteral("plaintext"));
}

const MainWindow::FileTypeInfo* MainWindow::fileTypeForEditor(
    CodeEditor* editor) const
{
    if (editor == nullptr) {
        return nullptr;
    }
    const QString id = editor->property("fileTypeId").toString();
    if (const FileTypeInfo* type = fileTypeForIdOrLanguage(id)) {
        return type;
    }
    return fileTypeForPath(editor->languagePath());
}

QStringList MainWindow::fileDialogFilters(const QString& currentTypeId) const
{
    const FileTypeInfo* current = fileTypeForIdOrLanguage(currentTypeId);
    QStringList filters;
    const auto addTypeFilter = [this, &filters](const FileTypeInfo& type) {
        if (type.plainText) {
            return;
        }
        QStringList patterns;
        for (const QString& extension : type.aliases.isEmpty()
                                                ? QStringList{type.extension}
                                                : type.aliases) {
            if (!extension.isEmpty()) {
                patterns.append(QLatin1Char('*') + extension);
            }
        }
        if (!patterns.isEmpty()) {
            filters.append(tr("%1 (%2)").arg(type.displayName,
                                               patterns.join(QLatin1Char(' '))));
        }
    };

    if (current == nullptr) {
        filters.append(tr("All Files (*)"));
    } else if (current->plainText) {
        filters.append(tr("Text (*.txt)"));
    } else {
        addTypeFilter(*current);
    }
    for (const FileTypeInfo& type : fileTypes_) {
        if (&type == current) {
            continue;
        }
        addTypeFilter(type);
    }
    filters.append(tr("CMake (*.cmake CMakeLists.txt)"));
    if (current == nullptr || !current->plainText) {
        filters.append(tr("Text (*.txt)"));
    }
    if (current != nullptr) {
        filters.append(tr("All Files (*)"));
    }
    filters.removeDuplicates();
    return filters;
}

QString MainWindow::ensureFileExtension(const QString& path,
                                        const QString& typeId) const
{
    if (path.isEmpty()) {
        return path;
    }
    const FileTypeInfo* type = fileTypeForIdOrLanguage(typeId);
    if (type == nullptr || type->plainText || type->extension.isEmpty()) {
        return path;
    }
    const QFileInfo info(path);
    if (!info.suffix().isEmpty()) {
        return path;
    }
    QString base = path;
    while (base.endsWith(QLatin1Char('.'))) {
        base.chop(1);
    }
    return base + type->extension;
}

QString MainWindow::defaultFileTypeId() const
{
    if (const FileTypeInfo* type = fileTypeForIdOrLanguage(defaultFileType_)) {
        return type->id;
    }
    return QStringLiteral("plaintext");
}

void MainWindow::applyFileType(CodeEditor* editor, const QString& id)
{
    if (editor == nullptr) {
        return;
    }
    const FileTypeInfo* type = fileTypeForId(id);
    if (type == nullptr) {
        type = fileTypeForId(QStringLiteral("plaintext"));
    }
    if (type == nullptr) {
        return;
    }

    QString base = editor->filePath();
    if (base.isEmpty()) {
        const QString title = tabTitleFor(editor);
        const QString virtualDir = QDir(QDir::tempPath())
                                       .filePath(QStringLiteral("lightcpp-untitled"));
        QDir().mkpath(virtualDir);
        base = QDir(virtualDir).filePath(title.isEmpty()
                                             ? QStringLiteral("Untitled")
                                             : title);
    }
    const QFileInfo baseInfo(base);
    // A sentinel without a plugin extension: the picker's plain-text entry
    // must not fall through to a plugin that happens to claim "*.txt".
    const QString extension = type->plainText
                                  ? QStringLiteral(".lightcpp-plain")
                                  : type->extension;
    const QString languagePath =
        extension.isEmpty()
            ? base
            : QDir(baseInfo.absolutePath())
                  .filePath(baseInfo.completeBaseName() + extension);

    const QString oldLint = editor->lintPath();
    editor->setFileTypePath(languagePath);
    editor->setProperty("fileTypeId", type->id);
    updateFileTypeCombo(editor);
    refreshLanguageServerForActiveEditor();

    const QString newLint = editor->lintPath();
    if (lsp_->isRunning() && oldLint != newLint) {
        if (!oldLint.isEmpty()) {
            lsp_->closeDocument(oldLint);
            lspOpenDocuments_.remove(oldLint);
        }
        if (usesLanguageServer(newLint)) {
            lsp_->openDocument(newLint, languageIdForFile(newLint),
                               editor->toPlainText());
            lspOpenDocuments_.insert(newLint);
        }
    }
}

void MainWindow::updateFileTypeCombo(CodeEditor* editor)
{
    if (fileTypeCombo_ == nullptr) {
        return;
    }
    updatingFileTypeCombo_ = true;
    if (editor == nullptr) {
        const int index = fileTypeCombo_->findData(QStringLiteral("plaintext"));
        fileTypeCombo_->setCurrentIndex(qMax(0, index));
        fileTypeCombo_->setEnabled(false);
        updatingFileTypeCombo_ = false;
        return;
    }

    // A real file with no picker override takes its type from its own
    // extension. A buffer created before setFilePath() ran may still carry
    // the "plaintext" id that was filled in while it had no path; that stale
    // value must not win over the file the user just opened.
    QString id = editor->property("fileTypeId").toString();
    if (editor->fileTypePath().isEmpty() && !editor->filePath().isEmpty()) {
        const FileTypeInfo* type = fileTypeForPath(editor->filePath());
        id = type != nullptr ? type->id : QStringLiteral("plaintext");
        editor->setProperty("fileTypeId", id);
    } else if (id.isEmpty()) {
        const FileTypeInfo* type = fileTypeForPath(editor->languagePath());
        id = type != nullptr ? type->id : QStringLiteral("plaintext");
        editor->setProperty("fileTypeId", id);
    } else if (const FileTypeInfo* type = fileTypeForIdOrLanguage(id)) {
        id = type->id;
        editor->setProperty("fileTypeId", id);
    }
    int index = fileTypeCombo_->findData(id);
    if (index < 0) {
        index = fileTypeCombo_->findData(QStringLiteral("plaintext"));
    }
    fileTypeCombo_->setCurrentIndex(qMax(0, index));
    fileTypeCombo_->setEnabled(true);
    updatingFileTypeCombo_ = false;
}

void MainWindow::onFileTypeChanged(int /*index*/)
{
    if (updatingFileTypeCombo_) {
        return;
    }
    CodeEditor* editor = currentEditor();
    if (editor == nullptr || fileTypeCombo_ == nullptr) {
        return;
    }
    applyFileType(editor, fileTypeCombo_->currentData().toString());
}

void MainWindow::refreshLanguageServerForActiveEditor()
{
    if (actSyntaxCheck_ == nullptr || !actSyntaxCheck_->isChecked()) {
        return;
    }
    const bool changed = configureLanguageServer();
    if (!lsp_->launch().isValid()) {
        if (lsp_->isRunning()) {
            lsp_->stop();
        }
        return;
    }
    if (lsp_->isRunning() && changed) {
        lsp_->stop();
    }
    if (!lsp_->isRunning()) {
        lsp_->start();
    }
}

void MainWindow::onOpenFile()
{
    const QString filter = fileDialogFilters().join(QStringLiteral(";;"));
    const QStringList paths = chooseOpenFiles(tr("Open Files"), filter);
    for (const auto& path : paths) {
        openFileInTab(path);
    }
}

QString MainWindow::effectiveLineEnding(CodeEditor* ed) const
{
    // Priority: the per-tab override from the status-bar combo, then the
    // line-ending style the file itself was loaded with (keep what is
    // there — an LF file must not become CRLF because a global default
    // says so), then the global files.lineEnding setting for new files.
    QString eol = ed->property("lineEndingOverride")
                      .toString();
    if (eol.isEmpty()) {
        eol = ed->property("detectedLineEnding").toString();
    }
    if (eol.isEmpty()) {
        eol = lineEndingForSaving_;
    }
    return eol;
}

std::optional<QByteArray> MainWindow::encodedSavePayload(CodeEditor* ed)
{
    namespace LT = LightCpp::Text;

    // The tab's encoding — what the drop-down shows — decides the bytes on
    // disk. An unparseable label falls back to UTF-8 (the historical
    // behavior for buffers that never touched the encoding UI).
    const auto parsed = LT::fromName(ed->encodingLabel().toUtf8());
    const LT::TextEncoding encoding =
        parsed.value_or(LT::TextEncoding::Utf8);

    // UTF-16/32 always get a BOM so detection on reopen is unambiguous;
    // UTF-8 keeps whatever the file on disk had — a BOM is a signal other
    // tools act on (MSVC picks its code page from it; without one Chinese
    // comments fail to compile as C4819), and a file that had none must not
    // silently gain one. The rule itself lives in Text::bomOnSave().
    const bool addBom = LT::bomOnSave(encoding, ed->property("sourceHadBom").toBool());

    // Newline translation happens on the text (before encoding): a byte
    // level 0x0A->0x0D0A replace would corrupt UTF-16/32 payloads.
    const QString eol = effectiveLineEnding(ed);
    QString text = ed->toPlainText();
    if (eol == QLatin1String("CRLF")) {
        text.replace(u'\n', QStringLiteral("\r\n"));
    } else if (eol == QLatin1String("CR")) {
        // Classic-Mac line endings. Without this branch a pure-CR file saved
        // here came back as the global default (CRLF) — the file's own style
        // was detected, shown in the combo, and then ignored.
        text.replace(u'\n', QStringLiteral("\r"));
    }

    const LT::ConvertResult result = LT::encodeFromQString(text, encoding, addBom);
    if (!result.hasValue()) {
        QMessageBox::warning(
            this, tr("Encoding Error"),
            tr("Cannot save %1 in %2: %3.\nThe text contains characters the "
               "encoding cannot represent; switch the encoding (e.g. to "
               "UTF-8) or remove those characters.")
                .arg(tabTitleFor(ed),
                     QString::fromLatin1(LT::toName(encoding)),
                     QString::fromLatin1(LT::toString(result.error()))));
        return std::nullopt;
    }
    return result.value();
}

void MainWindow::onSaveFile()
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        LightCpp::Plugin::EditorHandle* handle = pluginEditors_.value(current);
        QString path = current->property("path").toString();
        if (path.isEmpty()) {
            const QString filter = fileDialogFilters(
                current->property("fileTypeId").toString())
                                       .join(QStringLiteral(";;"));
            path = chooseSaveFile(tr("Save File"),
                                  tabWidget_->tabText(tabWidget_->indexOf(current)),
                                  filter);
            if (path.isEmpty()) return;
            current->setProperty("path", path);
        }
        QString error;
        if (!writeFile(path, handle->text().toUtf8(), &error)) {
            QMessageBox::warning(this, tr("Save Error"), error);
            return;
        }
        handle->setModified(false);
        outputPanel_->appendBuildOutput(tr("Saved: %1").arg(path));
        emitPluginEvent(QStringLiteral("file.saved"),
                        QJsonObject{{QStringLiteral("path"), path}});
        return;
    }

    CodeEditor* ed = currentEditor();
    if (!ed) return;

    QString path = ed->filePath();
    if (path.isEmpty()) {
        const FileTypeInfo* type = fileTypeForEditor(ed);
        const QString typeId = type != nullptr ? type->id
                                               : QStringLiteral("plaintext");
        QString suggested = tabTitleFor(ed);
        if (type != nullptr && !type->plainText) {
            suggested += type->extension;
        }
        const QString filter = fileDialogFilters(typeId)
                                   .join(QStringLiteral(";;"));
        path = chooseSaveFile(tr("Save File"), suggested, filter);
        if (path.isEmpty()) return;
        path = ensureFileExtension(path, typeId);
        // Keep the old virtual lint key so saveEditorToDisk() can close the
        // old document on the language server and re-key diagnostics.
        const QString oldLint = ed->lintPath();
        ed->setFilePath(path);
        ed->setLintPath(oldLint);
        ed->setProperty("fileTypeId", QVariant());
        // The buffer now has a real extension: refresh the status-bar type
        // instead of keeping what it was while it was Untitled.
        updateFileTypeCombo(ed);
    }

    if (!saveEditorToDisk(ed)) {
        // The write is atomic, so a failure at this point means the file on
        // disk still holds exactly what it held before — worth saying, since
        // the opposite assumption is what makes a failed save frightening.
        QMessageBox::warning(
            this, tr("Save Error"),
            tr("Cannot write to %1.\n\nThe file is unchanged; see the Build "
               "output for the reason.").arg(path));
    }
}

/// The disk-write half of saving, without any user interaction: encodes the
/// buffer, writes it, syncs the language server and the problem list. Used
/// by Ctrl+S and by the auto-save timer alike; returns false when the
/// payload cannot be produced or the file cannot be written.
bool MainWindow::saveEditorToDisk(CodeEditor* ed)
{
    const QString path = ed->filePath();

    // A guessed encoding is still a guess until the user says otherwise. The
    // write below re-encodes the whole buffer in it: for the legacy fallback
    // that rewrites every byte of the file, and for a nearly-UTF-8 file the
    // U+FFFD standing in for the undecodable bytes becomes permanent. Ask
    // once per tab, before the payload is built, and treat "cancel" as "not
    // saved" rather than saving anyway.
    if (ed->property("encodingGuessed").toBool()
        && !ed->property("encodingGuessAcknowledged").toBool()) {
        const QString encodingName = ed->encodingLabel();
        const auto answer = QMessageBox::question(
            this, tr("Save with a Guessed Encoding"),
            tr("<p><b>%1</b> was opened as <b>%2</b>, and that encoding was "
               "guessed — the file is not valid UTF-8.</p>"
               "<p>Saving writes the whole buffer back as %2. If the text "
               "looks wrong, cancel and pick the right encoding in the status "
               "bar first.</p>"
               "<p>Save anyway?</p>")
                .arg(QFileInfo(path).fileName(), encodingName),
            QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Save) {
            outputPanel_->appendBuildOutput(
                tr("Not saved: %1 is open as %2, which was guessed. Pick the "
                   "encoding in the status bar, then save again.")
                    .arg(path, encodingName));
            return false;
        }
        ed->setProperty("encodingGuessAcknowledged", true);
    }

    const std::optional<QByteArray> payload = encodedSavePayload(ed);
    if (!payload.has_value()) {
        return false;
    }

    // Atomic write: the bytes land in a temporary file beside the target and
    // only replace it once they are complete. Truncating the target first
    // (QIODevice::Truncate, as this used to do) means a full disk, a locked
    // file or a power cut destroys the old contents *and* leaves nothing of
    // the new ones — while the UI below still reported "Saved".
    if (const std::optional<LightCpp::Text::WriteFileError> writeError =
            LightCpp::Text::writeFileAtomically(path, *payload)) {
        outputPanel_->appendBuildOutput(
            tr("Cannot save %1: %2")
                .arg(path,
                     QString::fromUtf8(LightCpp::Text::toString(*writeError))));
        return false;
    }

    // Our own write will fire fileChanged within milliseconds; the
    // timestamp marks it as ours so the watcher does not reload.
    selfWriteMs_.insert(path, QDateTime::currentMSecsSinceEpoch());
    // QFileSystemWatcher silently drops files that were deleted while
    // watched, so a save-as-new-file (or a recreate) needs a re-add.
    if (!fileWatcher_->files().contains(path)) {
        fileWatcher_->addPath(path);
    }
    ed->setModified(false);
    // The buffer now matches what was written: record the style that
    // was actually used as the file's line endings, so the status-bar
    // combo and the next save agree with the bytes on disk even after
    // a save-as-new-file.
    ed->setProperty("detectedLineEnding", effectiveLineEnding(ed));
    updateEolCombo(ed);
    const int idx = tabWidget_->indexOf(ed);
    if (idx >= 0) {
        refreshTabLabels();
    }
    statusFile_->setText(path);
    updateFileTypeCombo(ed);
    outputPanel_->appendBuildOutput(tr("Saved: %1").arg(path));
    emitPluginEvent(QStringLiteral("file.saved"),
                    QJsonObject{{QStringLiteral("path"), path}});
    // Re-sync the language server: the buffer may have moved from its
    // virtual (untitled) path to the real location, and the extension may
    // have changed the parse mode. changeDocument() sends didChange and
    // opens the document itself when the server has not seen it yet, so a
    // save no longer emits a second didOpen() for an already-open file —
    // which the shared save path would otherwise repeat on every F7 too.
    const QString oldLint = ed->lintPath();
    ed->setLintPath(path);
    const QString newLint = ed->lintPath();
    if (lsp_->isRunning()) {
        if (!oldLint.isEmpty()
            && QFileInfo(oldLint).absoluteFilePath()
                   != QFileInfo(newLint).absoluteFilePath()) {
            lsp_->closeDocument(oldLint);
            lspOpenDocuments_.remove(oldLint);
        }
        if (usesLanguageServer(newLint)) {
            lsp_->changeDocument(newLint, ed->toPlainText());
            lspOpenDocuments_.insert(newLint);
        }
    }
    // The problem list is keyed by lint path — re-key it, otherwise the
    // entries would end up orphaned under the old virtual path.
    if (oldLint != newLint && diagnosticsByFile_.contains(oldLint)) {
        diagnosticsByFile_.insert(newLint, diagnosticsByFile_.take(oldLint));
        rebuildProblems();
    }
    // formatOnSave: the buffer is formatted after the write, by whichever
    // plugin formatter claims it. The answer is asynchronous, so the
    // formatted text lands as a modification the user saves like any other
    // edit.
    if (formatOnSaveAppliesTo(newLint)) {
        onFormatDocument();
    }
    // Save-as can change the extension, and therefore the plugin that owns
    // the buffer. Re-derive the server for the active editor; a normal save
    // resolves to the same launch and does not restart it.
    if (ed == currentEditor()) {
        refreshLanguageServerForActiveEditor();
    }
    return true;
}

void MainWindow::onAutoSaveTimeout()
{
    // Silent pass over the open buffers: anything modified with a real file
    // name goes back to disk. Untitled buffers stay untouched (no path, and
    // prompting for one would defeat the point of auto-save), read-only
    // editors cannot be written anyway.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (ed == nullptr || !ed->isModified() || ed->isReadOnly()
            || ed->filePath().isEmpty()) {
            continue;
        }
        if (saveEditorToDisk(ed)) {
            outputPanel_->appendBuildOutput(
                tr("Auto-saved: %1").arg(ed->filePath()));
        }
    }
}

void MainWindow::onSaveAs()
{
    if (QWidget* current = tabWidget_->currentWidget();
        current != nullptr && pluginEditors_.contains(current)) {
        LightCpp::Plugin::EditorHandle* handle = pluginEditors_.value(current);
        const QString suggested = current->property("path").toString();
        const QString filter = fileDialogFilters(
            current->property("fileTypeId").toString())
                                   .join(QStringLiteral(";;"));
        const QString path = chooseSaveFile(tr("Save As"), suggested,
                                            filter);
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (!writeFile(path, handle->text().toUtf8(), &error)) {
            QMessageBox::warning(this, tr("Save Error"), error);
            return;
        }
        current->setProperty("path", path);
        handle->setModified(false);
        const int index = tabWidget_->indexOf(current);
        if (index >= 0) {
            refreshTabLabels();
        }
        outputPanel_->appendBuildOutput(tr("Saved: %1").arg(path));
        updateWindowTitle();
        emitPluginEvent(QStringLiteral("file.saved"),
                        QJsonObject{{QStringLiteral("path"), path}});
        return;
    }

    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        return;
    }
    const FileTypeInfo* type = fileTypeForEditor(ed);
    const QString typeId = type != nullptr ? type->id
                                           : QStringLiteral("plaintext");
    QString suggested = ed->filePath();
    if (type != nullptr && !type->plainText && !type->extension.isEmpty()) {
        if (suggested.isEmpty()) {
            suggested = tabTitleFor(ed) + type->extension;
        } else {
            // Keep a file's own name while its extension already belongs to
            // this type (.cc stays .cc for C++). If the user switched the
            // type in the status bar (a .c file shown as C++), suggest the
            // canonical extension instead of silently saving the old one.
            const FileTypeInfo* pathType = fileTypeForPath(suggested);
            if (pathType == nullptr || pathType->id != type->id) {
                const QFileInfo info(suggested);
                suggested = QDir(info.absolutePath())
                                .filePath(info.completeBaseName()
                                          + type->extension);
            }
        }
    }
    const QString filter = fileDialogFilters(typeId)
                               .join(QStringLiteral(";;"));
    QString path = chooseSaveFile(tr("Save As"), suggested, filter);
    if (path.isEmpty()) {
        return;
    }
    path = ensureFileExtension(path, typeId);
    const QString oldLint = ed->lintPath();
    ed->setFilePath(path);
    ed->setLintPath(oldLint);
    ed->setProperty("fileTypeId", QVariant());
    updateFileTypeCombo(ed);
    onSaveFile();
    updateWindowTitle();
}

void MainWindow::onSaveAll()
{
    // Save every tab without stranding the user on the last one: switching
    // tabs just to save stole focus and moved the caret's file on screen.
    const int activeIndex = tabWidget_->currentIndex();
    for (int i = 0; i < tabWidget_->count(); ++i) {
        tabWidget_->setCurrentIndex(i);
        onSaveFile();
    }
    if (activeIndex >= 0 && activeIndex < tabWidget_->count()) {
        tabWidget_->setCurrentIndex(activeIndex);
    }
}

void MainWindow::onCloseTab(int index)
{
    // Read the path before the tab is gone: the widget carries it, and a
    // plugin watching "file.closed" needs the real file, not a tab index.
    QString closedPath;
    if (QWidget* closing = tabWidget_->widget(index); closing != nullptr) {
        if (auto* closingEditor = qobject_cast<CodeEditor*>(closing);
            closingEditor != nullptr) {
            closedPath = closingEditor->filePath();
        } else if (pluginEditors_.contains(closing)) {
            closedPath = closing->property("path").toString();
        }
    }
    if (qobject_cast<StartupPage*>(tabWidget_->widget(index)) != nullptr
        || tabWidget_->widget(index) == startupTab_) {
        // The start page owns no buffer; its close goes through the shared
        // path, which removes the tab and deletes the page.
        closeStartupTab();
        return;
    }
    if (QWidget* pluginWidget = tabWidget_->widget(index);
        pluginWidget != nullptr && pluginEditors_.contains(pluginWidget)) {
        LightCpp::Plugin::EditorHandle* handle = pluginEditors_.take(pluginWidget);
        if (handle->isModified()) {
            const auto reply = QMessageBox::warning(
                this, tr("Unsaved Changes"),
                tr("File \"%1\" has unsaved changes. Save?")
                    .arg(tabWidget_->tabText(index)),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
            if (reply == QMessageBox::Cancel) {
                pluginEditors_.insert(pluginWidget, handle);
                return;
            }
            if (reply == QMessageBox::Yes) {
                QString error;
                if (!writeFile(handle->widget()->property("path").toString(),
                               handle->text().toUtf8(), &error)) {
                    QMessageBox::warning(this, tr("Save Error"), error);
                    pluginEditors_.insert(pluginWidget, handle);
                    return;
                }
            }
        }
        tabWidget_->removeTab(index);
        delete handle;
        pluginWidget->deleteLater();
        refreshTabLabels();
        if (!closedPath.isEmpty()) {
            emitPluginEvent(QStringLiteral("file.closed"),
                            QJsonObject{{QStringLiteral("path"), closedPath}});
        }
        return;
    }
    if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(index))) {
        if (ed->isModified()) {
            const auto reply = QMessageBox::warning(
                this, tr("Unsaved Changes"),
                tr("File \"%1\" has unsaved changes. Save?")
                    .arg(tabWidget_->tabText(index)),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
            if (reply == QMessageBox::Yes) {
                tabWidget_->setCurrentIndex(index);
                onSaveFile();
            } else if (reply == QMessageBox::Cancel) {
                return;
            }
        }
    }
    if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(index))) {
        const QString lintPath = ed->lintPath();
        if (!lintPath.isEmpty() && lsp_->isRunning()
            && usesLanguageServer(lintPath)) {
            lsp_->closeDocument(lintPath);
            lspOpenDocuments_.remove(lintPath);
        }
        // The buffer is going away — drop its Problems entries too.
        if (diagnosticsByFile_.remove(lintPath)) {
            rebuildProblems();
        }
        watchEditorFile(ed, false);
    }
    tabWidget_->removeTab(index);
    refreshTabLabels();
    if (!closedPath.isEmpty()) {
        emitPluginEvent(QStringLiteral("file.closed"),
                        QJsonObject{{QStringLiteral("path"), closedPath}});
    }
}

void MainWindow::onFileActivated(const QString& path)
{
    openFileInTab(path);
    // Opening a file elsewhere can move the whole session into a different
    // repository, so the git pane follows the active file.
    syncGitWorkingDirectory();
}

void MainWindow::onExplorerFilesystemChanged(const QString& path)
{
    Q_UNUSED(path);
    // Created or deleted from the Explorer: the project page lists what is
    // on disk, so it is rebuilt. A deleted file's open tab keeps its buffer
    // (unsaved work is never thrown away) but says the file is gone.
    const QString cleanPath = QDir::cleanPath(path);
    if (!QFileInfo::exists(cleanPath)) {
        for (int i = 0; i < tabWidget_->count(); ++i) {
            QWidget* page = tabWidget_->widget(i);
            QString pagePath;
            if (auto* ed = qobject_cast<CodeEditor*>(page)) {
                pagePath = ed->filePath();
            } else if (pluginEditors_.contains(page)) {
                pagePath = page->property("path").toString();
            }
            if (pagePath.isEmpty()
                || QDir::cleanPath(pagePath) != cleanPath) {
                continue;
            }
            const QString name = tabWidget_->tabText(i);
            if (!name.endsWith(QStringLiteral(" (deleted)"))) {
                tabWidget_->setTabText(i,
                                       name + QStringLiteral(" (deleted)"));
            }
            fileWatcher_->removePath(pagePath);
        }
    }
    refreshProjectManager();
}

void MainWindow::onExplorerEntryRenamed(const QString& oldPath,
                                        const QString& newPath)
{
    const QString oldClean = QDir::cleanPath(oldPath);
    const QString newClean = QDir::cleanPath(newPath);
    for (int i = 0; i < tabWidget_->count(); ++i) {
        QWidget* page = tabWidget_->widget(i);
        CodeEditor* ed = qobject_cast<CodeEditor*>(page);
        if (ed != nullptr && !ed->filePath().isEmpty()
            && QDir::cleanPath(ed->filePath()) == oldClean) {
            ed->setFilePath(newClean);
            fileWatcher_->removePath(oldClean);
            watchEditorFile(ed, true);
            if (ed == currentEditor()) {
                statusFile_->setText(newClean);
                updateFileTypeCombo(ed);
                updateWindowTitle();
            }
            continue;
        }
        if (page != nullptr && pluginEditors_.contains(page)
            && QDir::cleanPath(page->property("path").toString())
                   == oldClean) {
            page->setProperty("path", newClean);
            continue;
        }
    }
    refreshTabLabels();
    refreshProjectManager();
}

namespace {

ProjectManager::ProjectFilePolicy buildProjectFilePolicy(
    LightCpp::Plugin::PluginManager* pluginManager)
{
    ProjectManager::ProjectFilePolicy policy;
    if (pluginManager == nullptr) {
        return policy;
    }
    auto addPattern = [&policy](const QString& rawPattern,
                                const QString& label) {
        const QString pattern = rawPattern.trimmed();
        if (pattern.isEmpty()) {
            return;
        }
        if (!policy.filePatterns.contains(pattern)) {
            policy.filePatterns.append(pattern);
        }
        if (label.isEmpty()) {
            return;
        }
        if (pattern.startsWith(QLatin1String("*.")) && pattern.size() > 2
            && !pattern.mid(2).contains(QLatin1Char('*'))) {
            const QString suffix = pattern.mid(2).toLower();
            if (!policy.typeLabels.contains(suffix)) {
                policy.typeLabels.insert(suffix, label);
            }
        } else if (!pattern.contains(QLatin1Char('*'))
                   && !pattern.contains(QLatin1Char('?'))) {
            const QString name = pattern.toLower();
            if (!policy.typeLabels.contains(name)) {
                policy.typeLabels.insert(name, label);
            }
        }
    };

    for (const LightCpp::Plugin::SyntaxHighlighterProvider* provider :
         pluginManager->highlighterProviders()) {
        if (provider == nullptr) {
            continue;
        }
        for (const QString& pattern : provider->filePatterns()) {
            const QString sample = pattern.startsWith(QLatin1String("*."))
                                       ? QStringLiteral("x") + pattern.mid(1)
                                       : pattern;
            addPattern(pattern, provider->displayNameForFile(sample));
        }
    }
    for (const LightCpp::Plugin::LanguageServerProvider* provider :
         pluginManager->languageServers()) {
        if (provider == nullptr) {
            continue;
        }
        for (const QString& pattern : provider->filePatterns()) {
            addPattern(pattern, provider->languageId());
        }
    }
    // Extract project descriptor patterns from backend filters such as
    // "Python (pyproject.toml)" or "MSVC (*.sln *.vcxproj)".
    for (const QString& filter : pluginManager->projectFilters()) {
        const qsizetype open = filter.indexOf(QLatin1Char('('));
        const qsizetype close = filter.lastIndexOf(QLatin1Char(')'));
        if (open < 0 || close <= open + 1) {
            continue;
        }
        const QString formatLabel = filter.left(open).trimmed();
        const QString inside = filter.mid(open + 1, close - open - 1);
        for (const QString& token :
             inside.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            const QString cleaned = token.trimmed();
            if (cleaned.isEmpty() || cleaned == QLatin1String("*")
                || cleaned == QLatin1String("*.*")) {
                continue;
            }
            if (!policy.descriptorNames.contains(cleaned)) {
                policy.descriptorNames.append(cleaned);
            }
            if (!formatLabel.isEmpty() && !cleaned.contains(QLatin1Char('*'))) {
                policy.typeLabels.insert(cleaned.toLower(), formatLabel);
            }
        }
    }
    return policy;
}

}  // namespace

void MainWindow::refreshProjectManager()
{
    if (projectManager_ == nullptr || projectKind_ == ProjectKind::None) {
        return;
    }
    const QString root = projectRootDirectory();
    if (root.isEmpty()) {
        return;
    }
    const ProjectManager::ProjectFilePolicy policy =
        buildProjectFilePolicy(pluginManager_);
    projectManager_->setFileTypeLabels(policy.typeLabels);
    projectManager_->setProject(projectDisplayName(), root,
                                ProjectManager::collectProjectFiles(root, policy));
    // Editing CMakeLists.txt in the project panel can add or remove targets.
    refreshProjectTargets();
    updateWindowTitle();
}

void MainWindow::openProjectEntryFile()
{
    const QString root = projectRootDirectory();
    if (root.isEmpty()) {
        return;
    }
    const QDir rootDir(root);
    // Prefer an explicit runnable source file reported by the backend
    // (e.g. Python's entry script in runArguments).
    if (hasPluginProject_ && !pluginSummary_.runArguments.isEmpty()) {
        const QString candidate =
            QFileInfo(pluginSummary_.runArguments.first()).isRelative()
                ? rootDir.filePath(pluginSummary_.runArguments.first())
                : pluginSummary_.runArguments.first();
        if (QFileInfo(candidate).isFile()) {
            openFile(candidate);
            return;
        }
    }
    static const QStringList kEntryCandidates = {
        QStringLiteral("main.py"),     QStringLiteral("src/main.py"),
        QStringLiteral("__main__.py"), QStringLiteral("app.py"),
        QStringLiteral("main.cpp"),    QStringLiteral("src/main.cpp"),
        QStringLiteral("main.c"),      QStringLiteral("src/main.c"),
        QStringLiteral("main.go"),     QStringLiteral("cmd/main.go"),
        QStringLiteral("src/main.rs"), QStringLiteral("src/lib.rs"),
        QStringLiteral("src/main.zig"), QStringLiteral("src/root.zig"),
        QStringLiteral("Main.java"),   QStringLiteral("src/Main.java"),
        QStringLiteral("index.ts"),    QStringLiteral("src/index.ts"),
        QStringLiteral("index.js"),    QStringLiteral("src/index.js"),
    };
    for (const QString& relative : kEntryCandidates) {
        const QString full = rootDir.filePath(relative);
        if (QFileInfo(full).isFile()) {
            openFile(full);
            return;
        }
    }
}

void MainWindow::onCursorPositionChanged()
{
    CodeEditor* ed = currentEditor();
    if (!ed) {
        statusCursor_->clear();
        return;
    }
    const QTextCursor c = ed->textCursor();
    const int line = c.blockNumber() + 1;
    // column = position within block + 1
    int col = c.positionInBlock() + 1;
    // Adjust for tab width (simple: 1 tab = 4 visual cols)
    const QString blockText = c.block().text().left(c.positionInBlock());
    col += blockText.count(u'\t') * 3;
    statusCursor_->setText(tr("Ln %1, Col %2").arg(line).arg(col));
    updateBreadcrumb();
}

void MainWindow::onEncodingChanged(int index)
{
    if (index < 0) return;
    const auto encoding = encodingCombo_->itemData(index)
                              .value<LightCpp::Text::TextEncoding>();
    CodeEditor* ed = currentEditor();
    if (!ed) return;

    // If the encoding matches what the editor already shows, no-op.
    if (ed->encodingLabel() == QString::fromLatin1(
            LightCpp::Text::toName(encoding))) {
        return;
    }
    reloadWithEncoding(encoding);
}

void MainWindow::onAbout()
{
    // Every value in the About box was captured by CMake at configure time.
    // Opening this dialog does not run the compiler, query Qt, or look at the
    // active kit.
    const LightCpp::App::AboutInfo info = LightCpp::App::buildAboutInfo();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("About LightC++"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* browser = new QTextBrowser(&dialog);
    browser->setOpenExternalLinks(true);
    browser->setHtml(LightCpp::App::aboutHtml(info));
    layout->addWidget(browser, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.resize(760, 640);
    dialog.exec();
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
CodeEditor* MainWindow::currentEditor() const
{
    return qobject_cast<CodeEditor*>(tabWidget_->currentWidget());
}

void MainWindow::updateEditActions()
{
    // A plugin-provided editor can be the active tab too: save, save-as and
    // close already accept it, so the five edit actions must not be greyed
    // out just because there is no CodeEditor behind the tab. They forward
    // to the focused widget of that page (see dispatchPluginEdit).
    const bool hasCodeEditor = currentEditor() != nullptr;
    QWidget* const page = tabWidget_ != nullptr ? tabWidget_->currentWidget()
                                                : nullptr;
    const bool hasPluginEditor = page != nullptr && pluginEditors_.contains(page);
    const bool hasEditor = hasCodeEditor || hasPluginEditor;
    actUndo_->setEnabled(hasEditor);
    actRedo_->setEnabled(hasEditor);
    actCut_->setEnabled(hasEditor);
    actCopy_->setEnabled(hasEditor);
    // Paste also needs something on the clipboard.
    actPaste_->setEnabled(hasEditor
                          && !QGuiApplication::clipboard()->text().isEmpty());
    updateFormatActions();
    updateNavigationActions();
    updateGitDiffActionsState();
}

void MainWindow::updateNavigationActions()
{
    // These actions used to be enabled unconditionally and then silently
    // return when there was no editor, no running server, or the file was
    // not one the server serves. Greying them out tells the user up front
    // that there is nothing to navigate from.
    if (actGotoDeclaration_ == nullptr) {
        return;
    }
    const CodeEditor* ed = currentEditor();
    const bool syntaxOn = actSyntaxCheck_ != nullptr
                          && actSyntaxCheck_->isChecked();
    const bool lspRunning = lsp_ != nullptr && lsp_->isRunning();
    const QString lintPath = ed != nullptr ? ed->lintPath() : QString();
    const bool languageServed =
        ed != nullptr && !lintPath.isEmpty() && usesLanguageServer(lintPath);
    const bool canQuery = syntaxOn && lspRunning && languageServed;
    // Declaration / implementation / references additionally lean on the
    // clangd index, which the user can switch off.
    const bool canNavigate = canQuery && clangdNavigationEnabled_;
    actGotoDeclaration_->setEnabled(canNavigate);
    if (actGotoImplementation_ != nullptr) {
        actGotoImplementation_->setEnabled(canNavigate);
    }
    actFindReferences_->setEnabled(canNavigate);
    if (actGoToSymbol_ != nullptr) {
        actGoToSymbol_->setEnabled(canQuery);
    }
    if (actRenameSymbol_ != nullptr) {
        actRenameSymbol_->setEnabled(canQuery);
    }
    if (actQuickFix_ != nullptr) {
        actQuickFix_->setEnabled(canQuery);
    }
}

bool MainWindow::dispatchPluginEdit(const char* method)
{
    if (method == nullptr || tabWidget_ == nullptr) {
        return false;
    }
    QWidget* page = tabWidget_->currentWidget();
    if (page == nullptr || !pluginEditors_.contains(page)) {
        return false;
    }
    QWidget* target = page->focusWidget();
    if (target == nullptr) {
        target = page;
    }
    // QPlainTextEdit / QTextEdit / QLineEdit all expose undo, redo, cut,
    // copy and paste as invokable slots; a plugin editor built from them
    // answers through the focus widget. A custom widget that does not is
    // left alone (returns false rather than pretending it edited text).
    return QMetaObject::invokeMethod(target, method, Qt::DirectConnection);
}

void MainWindow::onSearchInProject()
{
    // The search scope is the Explorer root when one is open, else the
    // active file's folder. With neither, ask once — no silent global scan.
    QString root = fileExplorer_->rootPath();
    if (root.isEmpty()) {
        if (CodeEditor* ed = currentEditor();
            ed != nullptr && !ed->filePath().isEmpty()) {
            root = QFileInfo(ed->filePath()).absolutePath();
        }
    }
    if (root.isEmpty()) {
        root = QFileDialog::getExistingDirectory(
            this, tr("Choose the Folder to Search In"), QString());
        if (root.isEmpty()) {
            return;
        }
    }

    auto* dialog = new ProjectSearchDialog(root, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &ProjectSearchDialog::resultActivated,
            this, [this](const QString& path, int line) {
        CodeEditor* ed = openFileInTab(path);
        if (ed == nullptr) {
            return;
        }
        // gotoLine() takes a 0-based block number; search hits are 1-based.
        gotoLine(line - 1);
        ed->setFocus();
    });
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

void MainWindow::onSwitchHeaderSource()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || ed->filePath().isEmpty()) {
        return;
    }
    const QFileInfo info(ed->filePath());
    const QString ext = info.suffix().toLower();

    // The two extension families and their translation table. A .h pairs
    // with either kind of source; a .c prefers C sources but still falls
    // back to C++ ones.
    static const QStringList headerExts = {
        QStringLiteral("h"), QStringLiteral("hh"), QStringLiteral("hpp"),
        QStringLiteral("hxx")};
    static const QStringList sourceExts = {
        QStringLiteral("cpp"), QStringLiteral("cc"), QStringLiteral("cxx"),
        QStringLiteral("c++"), QStringLiteral("c")};

    QStringList targets;
    if (ext == QLatin1String("h") || ext == QLatin1String("hh")
        || ext == QLatin1String("hpp") || ext == QLatin1String("hxx")) {
        targets = sourceExts;
    } else if (ext == QLatin1String("c")) {
        targets = {QStringLiteral("h"), QStringLiteral("hh"),
                   QStringLiteral("hpp"), QStringLiteral("hxx"),
                   QStringLiteral("cpp"), QStringLiteral("cc"),
                   QStringLiteral("cxx"), QStringLiteral("c++")};
    } else if (sourceExts.contains(ext)) {
        targets = headerExts;
    } else {
        outputPanel_->appendBuildOutput(
            tr("Switch Header/Source: %1 is neither a C/C++ header nor a "
               "source file.").arg(info.fileName()));
        return;
    }

    // Same directory first — the overwhelmingly common layout and instant
    // to check (a handful of stat calls, not a tree walk).
    const QDir dir = info.absoluteDir();
    const QString base = info.completeBaseName();
    for (const QString& targetExt : targets) {
        const QString candidate = dir.filePath(base + u'.' + targetExt);
        if (QFileInfo(candidate).isFile()) {
            openFileInTab(candidate);
            return;
        }
    }
    outputPanel_->appendBuildOutput(
        tr("Switch Header/Source: no %1 next to %2.")
            .arg(targets.join(QStringLiteral("/")), info.fileName()));
}

void MainWindow::requestNavigation(int kind)
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || !lsp_->isRunning()) {
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
        return;
    }
    // Navigation answers lean on clangd's index: same gates as Ctrl+Click
    // go-to-definition.
    if (!clangdNavigationEnabled_
        || fileExceeds(lintPath, largeFileParseMB_)
        || fileExceeds(lintPath, largeFileIndexMB_)) {
        return;
    }
    // Push the current text first (lint didChange is debounced), then ask.
    lsp_->changeDocument(lintPath, ed->toPlainText());
    const int line = ed->textCursor().blockNumber();
    // columnNumber() counts UTF-16 code units within the block — exactly
    // what LSP positions use.
    const int column = ed->textCursor().columnNumber();

    int reqId = 0;
    switch (kind) {
    case 0:
        reqId = lsp_->requestDeclaration(lintPath, line, column);
        break;
    case 1:
        reqId = lsp_->requestImplementation(lintPath, line, column);
        break;
    case 2:
        reqId = lsp_->requestReferences(lintPath, line, column);
        break;
    default:
        return;
    }
    if (reqId > 0) {
        latestLocationRequestId_ = reqId;
        navigationKinds_[reqId] = kind;
    }
}

void MainWindow::showSignatureHelp(
    const LightCpp::App::LspSignatureHelp& help)
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        return;
    }
    if (help.label.isEmpty()) {
        // Not inside a call (or the caret left the argument list).
        ed->showSignatureHelp(QString());
        return;
    }
    // Rich text: the active parameter bolded inside the escaped label. The
    // ranges are cut BEFORE escaping — toHtmlEscaped() changes the length
    // (& < → &lt;), so slicing afterwards would point at the wrong bytes.
    QString html;
    if (help.paramStart >= 0 && help.paramEnd > help.paramStart
        && help.paramEnd <= help.label.size()) {
        html = help.label.left(help.paramStart).toHtmlEscaped()
               + QStringLiteral("<b>")
               + help.label.mid(help.paramStart,
                                help.paramEnd - help.paramStart)
                     .toHtmlEscaped()
               + QStringLiteral("</b>")
               + help.label.mid(help.paramEnd).toHtmlEscaped();
    } else {
        html = help.label.toHtmlEscaped();
    }
    ed->showSignatureHelp(html);
}

// ---------------------------------------------------------------------------
// Outline / document symbols
// ---------------------------------------------------------------------------

QWidget* MainWindow::createOutlinePanel()
{
    outlineTree_ = new QTreeWidget(this);
    outlineTree_->setObjectName(QStringLiteral("outlineTree"));
    outlineTree_->setColumnCount(1);
    outlineTree_->setHeaderHidden(true);
    outlineTree_->setUniformRowHeights(true);
    outlineTree_->setMinimumWidth(140);
    outlineTree_->setContextMenuPolicy(Qt::NoContextMenu);
    // A palette placeholder while nothing has been parsed yet.
    outlineTree_->setWordWrap(false);

    // Single click jumps (VSCode jumps on click in its outline).
    connect(outlineTree_, &QTreeWidget::itemClicked,
            this, [this](QTreeWidgetItem* item, int) {
        if (item != nullptr) {
            jumpToSymbolLine(item->data(0, Qt::UserRole).toInt());
        }
    });

    auto* box = new QWidget(this);
    auto* layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(outlineTree_);
    return box;
}

void MainWindow::requestOutline()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || !lsp_->isRunning()) {
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
        return;
    }
    // Push the buffer first: the lint didChange is debounced, so a fresh
    // edit would otherwise produce a stale outline.
    lsp_->changeDocument(lintPath, ed->toPlainText());
    const int reqId = lsp_->requestDocumentSymbols(lintPath);
    if (reqId > 0) {
        latestOutlineRequestId_ = reqId;
    }
}

void MainWindow::applyOutlineSymbols(
    const QString& filePath,
    const QList<LightCpp::App::LspSymbol>& symbols)
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || ed->lintPath() != filePath) {
        return;  // the answer describes a tab that is no longer active
    }
    if (outlineTree_ == nullptr) {
        return;  // the outline panel was never created — nothing to fill
    }

    outlineTree_->clear();
    outlineEntries_.clear();
    outlineFilePath_ = filePath;

    // Walk the (possibly nested) symbol list, building tree items and the
    // flattened cache used by the Ctrl+Shift+O dialog in one pass. Top-level
    // symbols hang off the tree's invisible root item.
    std::function<void(const LightCpp::App::LspSymbol&, QTreeWidgetItem*, int)>
        addSymbol = [&](const LightCpp::App::LspSymbol& symbol,
                        QTreeWidgetItem* parent, int depth) {
            auto* item = new QTreeWidgetItem(
                parent != nullptr ? parent
                                  : outlineTree_->invisibleRootItem());
            QString label = symbol.name;
            if (!symbol.detail.isEmpty()) {
                label += QStringLiteral("  ");
                label += symbol.detail.left(80);
            }
            item->setText(0, label);
            item->setToolTip(0, symbol.detail.isEmpty() ? symbol.name
                                                        : symbol.detail);
            item->setData(0, Qt::UserRole, symbol.line);

            OutlineEntry entry;
            entry.name = symbol.name;
            entry.detail = symbol.detail;
            entry.kind = symbol.kind;
            entry.line = symbol.line;
            entry.endLine = symbol.endLine;
            entry.depth = depth;
            outlineEntries_.append(entry);

            for (const LightCpp::App::LspSymbol& child : symbol.children) {
                addSymbol(child, item, depth + 1);
            }
        };
    for (const LightCpp::App::LspSymbol& symbol : symbols) {
        addSymbol(symbol, nullptr, 0);
    }
    outlineTree_->expandToDepth(0);
    updateBreadcrumb();
}

void MainWindow::jumpToSymbolLine(int line)
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || line < 0) {
        return;
    }
    const QTextBlock block = ed->document()->findBlockByNumber(line);
    if (!block.isValid()) {
        return;
    }
    QTextCursor cursor(block);
    ed->setTextCursor(cursor);
    ed->centerCursor();
    ed->setFocus();
}

void MainWindow::updateBreadcrumb()
{
    CodeEditor* ed = currentEditor();
    // The enclosing-symbol chain: every outline entry whose body spans the
    // caret line, in document order (the flat list is depth-first, so outer
    // scopes come first — exactly breadcrumb order).
    QString key;
    // The cached entries describe one specific file: after a tab switch the
    // chain must hide instead of showing (and jumping to) the previous
    // file's scopes.
    if (ed != nullptr && !outlineEntries_.isEmpty()
        && ed->lintPath() == outlineFilePath_) {
        const int caretLine = ed->textCursor().blockNumber();
        QList<const OutlineEntry*> chain;
        for (const OutlineEntry& entry : outlineEntries_) {
            if (entry.line <= caretLine && caretLine <= entry.endLine) {
                chain.append(&entry);
                key += entry.name + u'\x1F';
            }
        }
        if (chain.size() > 5) {
            chain = chain.mid(chain.size() - 5);  // innermost five scopes
        }
        if (!chain.isEmpty()) {
            key = QStringLiteral("%1|%2").arg(ed->lintPath()).arg(key);
            if (key == breadcrumbKey_) {
                return;  // same scope chain — nothing to rebuild
            }
            breadcrumbKey_ = key;

            while (breadcrumbLayout_->count() > 1) {
                QLayoutItem* item = breadcrumbLayout_->takeAt(0);
                if (item->widget() != nullptr) {
                    item->widget()->deleteLater();
                }
                delete item;
            }
            for (int i = 0; i < chain.size(); ++i) {
                if (i > 0) {
                    auto* sep = new QLabel(QStringLiteral("\u203A"),
                                           breadcrumbBar_);
                    breadcrumbLayout_->insertWidget(
                        breadcrumbLayout_->count() - 1, sep);
                }
                const OutlineEntry* entry = chain[i];
                auto* button = new QPushButton(entry->name, breadcrumbBar_);
                button->setFlat(true);
                button->setCursor(Qt::PointingHandCursor);
                button->setToolTip(entry->detail.isEmpty()
                                       ? entry->name
                                       : entry->detail);
                connect(button, &QPushButton::clicked, this,
                        [this, line = entry->line] { jumpToSymbolLine(line); });
                breadcrumbLayout_->insertWidget(
                    breadcrumbLayout_->count() - 1, button);
            }
            breadcrumbBar_->show();
            return;
        }
    }
    breadcrumbKey_.clear();
    breadcrumbBar_->hide();
}

void MainWindow::showSymbolSearch()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        return;
    }
    // The cache holds one file's symbols, and after a tab switch it still
    // describes the file that was active when the answer arrived. Listing
    // those used to send the caret of the file on screen to a line that means
    // nothing there, so the cache is only used when it is this file's.
    const bool cacheMatchesEditor =
        !ed->lintPath().isEmpty() && ed->lintPath() == outlineFilePath_;
    if (!cacheMatchesEditor) {
        // Nothing usable cached (another file's symbols, a stale file, or the
        // answer has not arrived): ask once and let the user retry in a
        // moment rather than answer with somebody else's outlines.
        requestOutline();
    }

    auto* dialog = new QDialog(this);
    dialog->setWindowTitle(tr("Go to Symbol in File"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QVBoxLayout(dialog);

    auto* filterEdit = new QLineEdit(dialog);
    filterEdit->setPlaceholderText(
        tr("Filter symbols (Enter jumps, Esc closes)"));
    layout->addWidget(filterEdit);

    auto* list = new QListWidget(dialog);
    list->setUniformItemSizes(true);
    layout->addWidget(list, 1);

    if (!cacheMatchesEditor) {
        // Say what is happening instead of presenting an empty box: the
        // first Ctrl+Shift+O after a tab switch lands here.
        const QString message = usesLanguageServer(ed->lintPath())
            ? tr("Reading symbols for %1 — press Ctrl+Shift+O again in a "
                 "moment.")
                  .arg(tabTitleFor(ed))
            : tr("No symbol outline for this kind of file.");
        auto* pending = new QListWidgetItem(message, list);
        pending->setFlags(Qt::NoItemFlags);
        dialog->show();
        return;
    }

    for (const OutlineEntry& entry : outlineEntries_) {
        QString label = entry.name;
        if (!entry.detail.isEmpty()) {
            label += QStringLiteral("  ") + entry.detail.left(80);
        }
        auto* item = new QListWidgetItem(label, list);
        item->setData(Qt::UserRole, entry.line);
    }
    if (list->count() > 0) {
        list->setCurrentRow(0);
    }

    auto jumpFrom = [this, dialog](QListWidgetItem* item) {
        if (item == nullptr) {
            return;
        }
        jumpToSymbolLine(item->data(Qt::UserRole).toInt());
        dialog->close();
    };
    connect(list, &QListWidget::itemActivated, this,
            [jumpFrom](QListWidgetItem* item) { jumpFrom(item); });
    connect(list, &QListWidget::itemClicked, this,
            [jumpFrom](QListWidgetItem* item) { jumpFrom(item); });

    connect(filterEdit, &QLineEdit::textChanged, this,
            [list](const QString& text) {
                const QString needle = text.trimmed();
                for (int i = 0; i < list->count(); ++i) {
                    QListWidgetItem* item = list->item(i);
                    item->setHidden(!needle.isEmpty()
                                    && !item->text().contains(
                                        needle, Qt::CaseInsensitive));
                }
                // Keep a visible row selected: first unhidden item.
                for (int i = 0; i < list->count(); ++i) {
                    if (!list->item(i)->isHidden()) {
                        list->setCurrentRow(i);
                        break;
                    }
                }
            });
    connect(filterEdit, &QLineEdit::returnPressed, this, [list, jumpFrom]() {
        jumpFrom(list->currentItem());
    });

    dialog->resize(560, 420);
    filterEdit->setFocus();
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

// ---------------------------------------------------------------------------
// Workspace edits: rename / quick fix
// ---------------------------------------------------------------------------

int MainWindow::applyWorkspaceEdits(
    const QList<LightCpp::App::LspTextEdit>& edits, int* skippedFiles)
{
    if (skippedFiles != nullptr) {
        *skippedFiles = 0;
    }
    // Group per open editor. QSet preserves insertion order? No — use a
    // QList of pairs to keep a deterministic order.
    QList<QPair<CodeEditor*, QList<LightCpp::App::LspTextEdit>>> grouped;
    QSet<QString> missingFiles;
    for (const auto& edit : edits) {
        CodeEditor* owner = nullptr;
        for (int i = 0; i < tabWidget_->count(); ++i) {
            auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
            if (ed != nullptr
                && QFileInfo(ed->lintPath()).absoluteFilePath()
                       == QFileInfo(edit.filePath).absoluteFilePath()) {
                owner = ed;
                break;
            }
        }
        if (owner == nullptr) {
            missingFiles.insert(edit.filePath);
            continue;
        }        // Find-or-append the editor's bucket (server edits for one document
        // are usually adjacent, so the loop is short).
        int bucket = -1;
        for (int i = 0; i < grouped.size(); ++i) {
            if (grouped[i].first == owner) {
                bucket = i;
                break;
            }
        }
        if (bucket < 0) {
            grouped.append(qMakePair(owner,
                                     QList<LightCpp::App::LspTextEdit>()));
            bucket = grouped.size() - 1;
        }
        grouped[bucket].second.append(edit);
    }

    int applied = 0;
    int droppedEdits = 0;
    for (const auto& pair : grouped) {
        CodeEditor* ed = pair.first;
        QList<LightCpp::App::LspTextEdit> list = pair.second;
        // Bottom-up: sort descending by (line, column) so applying one edit
        // never shifts the positions of the ones still to come.
        std::sort(list.begin(), list.end(),
                  [](const LightCpp::App::LspTextEdit& a,
                     const LightCpp::App::LspTextEdit& b) {
                      if (a.line != b.line) {
                          return a.line > b.line;
                      }
                      return a.column > b.column;
                  });
        QTextCursor cursor(ed->document());
        cursor.beginEditBlock();
        for (const auto& edit : list) {
            const QTextBlock startBlock =
                ed->document()->findBlockByNumber(edit.line);
            const QTextBlock endBlock =
                ed->document()->findBlockByNumber(edit.endLine);
            if (!startBlock.isValid() || !endBlock.isValid()) {
                ++droppedEdits;  // the buffer drifted past the server's view
                continue;
            }
            // Clamp to the real line extents: a stale column (or the line's
            // newline position) would otherwise place a cursor at an invalid
            // position and silently corrupt the following edits.
            const int startCol =
                qBound(0, edit.column, qMax(startBlock.length() - 1, 0));
            const int endCol =
                qBound(0, edit.endColumn, qMax(endBlock.length() - 1, 0));
            cursor.setPosition(startBlock.position() + startCol);
            cursor.setPosition(endBlock.position() + endCol,
                               QTextCursor::KeepAnchor);
            cursor.insertText(edit.newText);
            ++applied;
        }
        cursor.endEditBlock();
    }
    if (skippedFiles != nullptr) {
        *skippedFiles = missingFiles.size();
    }
    // Unopened files are not edited at all — naming them is the only way the
    // user can finish a rename by hand instead of discovering the half-renamed
    // state at build time.
    for (const QString& missing : std::as_const(missingFiles)) {
        outputPanel_->appendProgramOutput(
            tr("Edit not applied — file is not open in a tab: %1")
                .arg(missing));
    }
    if (droppedEdits > 0) {
        outputPanel_->appendProgramOutput(
            tr("%1 edit(s) were dropped because the document changed since "
               "the server computed them")
                .arg(droppedEdits));
    }
    return applied;
}

void MainWindow::renameSymbolAtCursor()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || !lsp_->isRunning()) {
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
        return;
    }
    // The identifier under the caret prefills the prompt.
    QTextCursor word = ed->textCursor();
    word.select(QTextCursor::WordUnderCursor);
    const QString currentName = word.selectedText();

    bool ok = false;
    const QString newName = QInputDialog::getText(
        this, tr("Rename Symbol"), tr("New name for \"%1\":").arg(currentName),
        QLineEdit::Normal, currentName, &ok);
    if (!ok || newName.isEmpty() || newName == currentName) {
        return;
    }
    // clangd wants the caret ON the symbol; WordUnderCursor's anchor may sit
    // before the first character — use the selection start which is inside
    // the word either way.
    const int line = word.blockNumber();
    const int column = word.selectionStart() - word.block().position();
    lsp_->changeDocument(lintPath, ed->toPlainText());
    const int reqId = lsp_->requestRename(lintPath, line, column, newName);
    if (reqId > 0) {
        latestRenameRequestId_ = reqId;
    } else {
        // 0 means the request never went out — the handshake has not finished,
        // the document is not open, or the server is down. Dropping that made
        // the prompt a dead end: it closed and nothing else happened, with no
        // hint that the rename was never attempted.
        appendServerProcessLog(
            tr("Rename was not requested: the language server is not ready."));
        statusBar()->showMessage(
            tr("Rename needs a running language server — see the language "
               "server output."),
            6000);
    }
}

void MainWindow::requestQuickFix()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || !lsp_->isRunning()) {
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
        return;
    }
    // Collect the diagnostics whose range touches the caret's line — that
    // is the context clangd matches fixes against.
    const int caretLine = ed->textCursor().blockNumber();
    QList<LightCpp::App::LspDiagnostic> nearby;
    for (const auto& d : diagnosticsByFile_.value(lintPath)) {
        if (caretLine >= d.startLine - 0 && caretLine <= d.endLine + 0) {
            nearby.append(d);
        }
    }
    lsp_->changeDocument(lintPath, ed->toPlainText());
    const int reqId = lsp_->requestCodeActions(
        lintPath, caretLine, ed->textCursor().positionInBlock(), nearby);
    if (reqId > 0) {
        latestCodeActionRequestId_ = reqId;
    } else {
        // Same dead end as Rename: the menu item is enabled, so the user is
        // entitled to know the request was never sent.
        appendServerProcessLog(tr(
            "Quick fixes were not requested: the language server is not ready."));
        statusBar()->showMessage(
            tr("Quick fixes need a running language server — see the language "
               "server output."),
            6000);
    }
}

QString MainWindow::tabTitleFor(const CodeEditor* editor) const
{
    const int index = tabWidget_->indexOf(editor);
    if (index < 0) {
        return tr("the active file");
    }
    QString title = tabWidget_->tabText(index);
    if (title.endsWith(u'\u25CF')) {
        title = title.left(title.length() - 2);  // drop " ●"
    }
    return title;
}

void MainWindow::refreshTabLabels()
{
    // Labels are derived from paths, but the tab text also carries the
    // unsaved dot and the "(deleted)" marker. Rebuild the name from the
    // path and re-attach whatever state this tab currently shows.
    QStringList paths;
    paths.reserve(tabWidget_->count());
    for (int i = 0; i < tabWidget_->count(); ++i) {
        QWidget* page = tabWidget_->widget(i);
        QString path;
        if (auto* ed = qobject_cast<CodeEditor*>(page)) {
            path = ed->filePath();
        } else if (pluginEditors_.contains(page)) {
            path = page->property("path").toString();
        }
        paths.append(path);
    }

    const QStringList labels = LightCpp::App::disambiguatedTabTitles(paths);
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (paths.at(i).isEmpty()) {
            continue;  // untitled buffers and the start page keep their title
        }
        const QString current = tabWidget_->tabText(i);
        QString label = labels.at(i);
        if (current.contains(QStringLiteral(" (deleted)"))) {
            label += QStringLiteral(" (deleted)");
        }
        bool modified = false;
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            modified = ed->document()->isModified();
        } else if (auto* handle = pluginEditors_.value(tabWidget_->widget(i))) {
            modified = handle->isModified();
        }
        if (modified) {
            label += QStringLiteral(" \u25CF");
        }
        if (label != current) {
            tabWidget_->setTabText(i, label);
        }
    }
}

CodeEditor* MainWindow::createEditorTab(const QString& title)
{
    auto* editor = new CodeEditor(this);
    // Highlighting comes from a language plugin, not from the IDE. The
    // editor's languagePath() carries either the real file name or the
    // status-bar override; an empty path means plain text, which is the
    // intended degradation when no plugin claims the buffer.
    editor->setHighlighterFactory(
        [this](QTextDocument* document, const QString& path)
            -> QSyntaxHighlighter* {
            if (pluginManager_ == nullptr || path.isEmpty()) {
                return nullptr;
            }
            auto* provider = pluginManager_->highlighterFor(path);
            return provider != nullptr
                       ? provider->createHighlighter(document)
                       : nullptr;
        });
    // The settings' fonts.editor choice applies to every editor created from
    // now on; the toolbar-font path goes through applyPreferences().
    if (!editorFont_.family().isEmpty()) {
        editor->setEditorFont(editorFont_);
    }
    editor->setLongLinesWrap(longLinesWrap_);
    editor->setShowWhitespaces(editorsShowWhitespaces_);
    editor->setShowIndentGuides(editorsShowIndentGuides_);
    connect(editor, &QPlainTextEdit::cursorPositionChanged,
            this, &MainWindow::onCursorPositionChanged);
    // The tab's modification dot follows the document's modified flag, not
    // textChanged: QTextDocument emits modificationChanged() in both
    // directions — the first edit after save marks it, setModified(false)
    // on save/load clears it, and undoing back to the saved state clears
    // it too — so the dot can never drift out of sync with the real state.
    connect(editor->document(), &QTextDocument::modificationChanged,
            this, [this, editor](bool modified) {
        const int idx = tabWidget_->indexOf(editor);
        if (idx < 0) {
            return;
        }
        QString t = tabWidget_->tabText(idx);
        // Add/remove the modification dot.
        if (modified && !t.endsWith(u'\u25CF')) {
            t += QStringLiteral(" \u25CF");
            tabWidget_->setTabText(idx, t);
        } else if (!modified && t.endsWith(u'\u25CF')) {
            t = t.left(t.length() - 2);
            tabWidget_->setTabText(idx, t);
        }
    });

    connect(editor, &QPlainTextEdit::textChanged, this, [this, editor]() {
        // Debounce a didChange notification to the language server.
        scheduleLint(editor);
    });

    // Diagnostics flow: clangd -> editor (squiggles) -> problem list. The
    // editor normalises positions before reporting, so the list and the
    // underlines always agree.
    // The merging pass (applyCompilerDiagnosticsToEditors) pushes LSP+compiler
    // diagnostics INTO the editor; the echo this signal produces must not be
    // stored back into diagnosticsByFile_ — that map stays LSP-only, or the
    // compiler entries would leak into the LSP problem list.
    connect(editor, &CodeEditor::diagnosticsChanged,
            this, [this](const QString& path,
                          const QList<LightCpp::App::LspDiagnostic>& diagnostics) {
        if (applyingCompilerDiagnostics_) {
            return;
        }
        if (path.isEmpty()) {
            return;
        }
        if (diagnostics.isEmpty()) {
            diagnosticsByFile_.remove(path);
        } else {
            diagnosticsByFile_.insert(path, diagnostics);
        }
        rebuildProblems();
    });

    // Forward manual / trigger-char completion requests from the editor to
    // the configured backend (clangd/ccls over LSP, or libclang in-process).
    // The requestId is tracked in pendingCompletions_ so the async response
    // can be routed back to the right popup.
    QPointer<CodeEditor> edPtr(editor);
    connect(editor, &CodeEditor::completionRequested,
            this, [this, edPtr](int line, int column,
                                 const QString& triggerChar) {
        requestCompletionFor(edPtr, line, column, triggerChar);
    });

    // Ctrl+Click / F12 in the editor becomes a textDocument/definition
    // request. Same contract as completion: push the current text first
    // (lint didChange is debounced, so clangd would otherwise resolve the
    // position against a stale buffer), then remember the id so the async
    // answer can be routed back.
    connect(editor, &CodeEditor::definitionRequested,
            this, [this, edPtr](int line, int column) {
        CodeEditor* ed = edPtr;
        if (ed == nullptr || !lsp_->isRunning()) {
            return;
        }
        const QString lintPath = ed->lintPath();
        if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
            return;
        }
        // Navigation answers lean on clangd's index: languageService.clangd.
        // indexing switches it off, and files above the large-file limits
        // (parse or index) are skipped as well.
        if (!clangdNavigationEnabled_
            || fileExceeds(lintPath, largeFileParseMB_)
            || fileExceeds(lintPath, largeFileIndexMB_)) {
            return;
        }
        lsp_->changeDocument(lintPath, ed->toPlainText());
        const int reqId = lsp_->requestDefinition(lintPath, line, column);
        if (reqId > 0) {
            latestDefinitionId_ = reqId;
            pendingDefinitions_[reqId] = edPtr;
        }
    });

    // `(` / `,` inside a call asks for signature help. Same push-text-first
    // contract; the answer is shown as a tooltip anchored at the caret of
    // the editor that asked, guarded by the newest-request id.
    connect(editor, &CodeEditor::signatureHelpRequested,
            this, [this, edPtr](int line, int column) {
        CodeEditor* ed = edPtr;
        if (ed == nullptr || !lsp_->isRunning()) {
            return;
        }
        const QString lintPath = ed->lintPath();
        if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
            return;
        }
        lsp_->changeDocument(lintPath, ed->toPlainText());
        const int reqId = lsp_->requestSignatureHelp(lintPath, line, column);
        if (reqId > 0) {
            latestSignatureHelpId_ = reqId;
        }
    });

    tabWidget_->addTab(editor, title);
    tabWidget_->setCurrentWidget(editor);
    return editor;
}

CodeEditor* MainWindow::openFileInTab(const QString& path)
{
    // A plugin editor that claims this file replaces the built-in text
    // editor. It owns its widget; the host only keeps the handle so save and
    // close can go through the same operations a plain buffer uses.
    if (pluginManager_ != nullptr) {
        if (LightCpp::Plugin::EditorProvider* provider =
                pluginManager_->editorFor(path)) {
            if (LightCpp::Plugin::EditorHandle* handle =
                    provider->createEditor(path, tabWidget_)) {
                if (QWidget* widget = handle->widget()) {
                    widget->setProperty("path", path);
                    pluginEditors_.insert(widget, handle);
                    const int index =
                        tabWidget_->addTab(widget, QFileInfo(path).fileName());
                    tabWidget_->setCurrentIndex(index);
                    refreshTabLabels();
                    noteRecentFile(path);
                    updateWindowTitle();
                    outputPanel_->appendBuildOutput(
                        tr("Opened: %1  [%2 editor]").arg(path, provider->id()));
                    emitPluginEvent(QStringLiteral("file.opened"),
                                    QJsonObject{{QStringLiteral("path"), path}});
                    return nullptr;
                }
                delete handle;
            }
        }
    }

    // Check if already open.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            if (ed->filePath() == path) {
                tabWidget_->setCurrentIndex(i);
                // Navigating back to an already-open file still counts as
                // using it: move it to the top of the recent list.
                noteRecentFile(path);
                return ed;
            }
        }
    }

    // Use LightCppText::readDetectedTextFile to detect encoding and convert.
    using namespace LightCpp::Text;
    const TextFileResult result = readDetectedTextFile(path);
    if (!result.hasValue()) {
        outputPanel_->appendBuildOutput(
            tr("Error opening %1: %2")
                .arg(path, toString(result.error())));
        return nullptr;
    }

    const TextFileContent& content = result.value();
    // Large files: syntax highlighting is the first thing to go — the
    // highlighter re-parses the whole document on every keystroke.
    const bool tooBigToHighlight = fileExceeds(path, largeFileHighlightMB_);
    auto* editor = createEditorTab(QFileInfo(path).fileName());
    if (tooBigToHighlight) {
        editor->setSyntaxHighlightEnabled(false);
        noteLargeFile(path, tr("syntax highlighting"));
    }
    editor->setFilePath(path);
    editor->loadUtf8(content.utf8);

    // A file the user cannot write opens read-only: editing it would only
    // produce a save error later, so the editor says so up front.
    const QFileInfo openedInfo(path);
    if (openedInfo.exists() && !openedInfo.isWritable()) {
        editor->setReadOnly(true);
        outputPanel_->appendBuildOutput(tr("Read-only: %1").arg(path));
    }

    setEncodingInfo(editor, toName(content.encoding));
    // Remember how the file on disk ends its lines, so saving keeps that
    // style instead of rewriting every line to the global default (an LF
    // file edited by one line used to come back all-CRLF).
    editor->setProperty("detectedLineEnding",
                        QString::fromLatin1(LightCpp::Text::toString(content.lineEndings)));
    // What to write back is a property of the file, not of the drop-down:
    // the label only says "UTF-8", which cannot express a BOM.
    editor->setProperty("sourceHadBom", content.hadBom);
    statusFile_->setText(path);
    updateEolCombo(editor);
    updateFileTypeCombo(editor);
    // The tab became current before setFilePath() ran, so the tab-change
    // handler still saw an empty path. Re-derive the server now that the
    // plugin that claims this file is known.
    updateWindowTitle();
    refreshLanguageServerForActiveEditor();
    outputPanel_->appendBuildOutput(
        tr("Opened: %1  [%2, %3 bytes%4]")
            .arg(path)
            // "(guessed)" when there was no BOM and the bytes were not clean
            // UTF-8: the label used to look identical to a verified read, and
            // the buffer's encoding then went back to disk on the next Ctrl+S.
            .arg(LightCpp::Text::encodingDisplayName(content.encoding,
                                                     content.detectionReliable))
            .arg(content.byteSize)
            .arg(content.hadBom ? QStringLiteral(", BOM") : QString()));
    noteEncodingGuess(editor, content);

    // A file that really opened goes to the top of the recent list the
    // start-up page shows.
    noteRecentFile(path);

    // Push the freshly opened document to the language server — unless the
    // large-file parse limit says even that is too much.
    if (lsp_->isRunning() && usesLanguageServer(path)) {
        if (fileExceeds(path, largeFileParseMB_)) {
            noteLargeFile(path, tr("parsing"));
        } else {
            lsp_->openDocument(path, languageIdForFile(path),
                               QString::fromUtf8(content.utf8));
            lspOpenDocuments_.insert(path);
        }
    }

    watchEditorFile(editor, true);

    refreshTabLabels();
    emitPluginEvent(QStringLiteral("file.opened"),
                    QJsonObject{{QStringLiteral("path"), path}});
    return editor;
}

void MainWindow::reloadWithEncoding(LightCpp::Text::TextEncoding encoding)
{
    CodeEditor* ed = currentEditor();
    if (!ed) return;
    if (ed->filePath().isEmpty()) {
        // Untitled document — just relabel and let the user keep typing.
        ed->setEncodingLabel(QString::fromLatin1(
            LightCpp::Text::toName(encoding)));
        return;
    }

    using namespace LightCpp::Text;

    // Re-reading reads the bytes again: the buffer is replaced and the undo
    // history goes with it. This used to happen without a word, so a stray
    // touch on the status-bar drop-down sent the editor back to the on-disk
    // version and the user only found out later. Ask first — and put the
    // combo back when they decline, or the status bar would claim an
    // encoding the buffer is not using.
    if (ed->isModified()) {
        const QMessageBox::StandardButton answer = QMessageBox::warning(
            this, tr("Reload with a Different Encoding"),
            tr("<p><b>%1</b> has unsaved changes.</p>"
               "<p>Re-reading the file as %2 replaces the buffer and clears "
               "the undo history, so those changes will be lost.</p>"
               "<p>Reload and discard them?</p>")
                .arg(QFileInfo(ed->filePath()).fileName(),
                     QString::fromLatin1(toName(encoding))),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Discard) {
            updateEncodingCombo(ed);
            return;
        }
    }

    const TextFileResult result =
        readTextFileWithEncoding(ed->filePath(), encoding);
    if (!result.hasValue()) {
        outputPanel_->appendBuildOutput(
            tr("Reload failed for %1: %2")
                .arg(ed->filePath(), toString(result.error())));
        // Restore the combo to the editor's previous label so the UI stays
        // consistent.
        updateEncodingCombo(ed);
        return;
    }

    const TextFileContent& content = result.value();
    ed->loadUtf8(content.utf8);
    setEncodingInfo(ed, toName(encoding));
    // The user chose this one, so it is not a guess: no save prompt later.
    ed->setProperty("encodingGuessed", false);
    ed->setProperty("encodingGuessAcknowledged", false);
    ed->setProperty("detectedLineEnding",
                    QString::fromLatin1(LightCpp::Text::toString(content.lineEndings)));
    // Every path that reads the file also records whether it had a BOM:
    // that flag — not the encoding drop-down, which cannot express it — is
    // what the next save writes back (Text::bomOnSave).
    ed->setProperty("sourceHadBom", content.hadBom);
    outputPanel_->appendBuildOutput(
        tr("Reloaded: %1  [%2]")
            .arg(ed->filePath())
            .arg(toName(encoding)));
    updateEolCombo(ed);
}

void MainWindow::updateEolCombo(CodeEditor* ed)
{
    if (eolCombo_ == nullptr) {
        return;
    }
    if (ed == nullptr) {
        eolCombo_->setEnabled(false);
        return;
    }
    eolCombo_->setEnabled(true);

    // Per-tab override wins (the user picked one for this tab); otherwise
    // the style the file was loaded with — the buffer itself always reads
    // as LF because QTextDocument normalizes, so the disk detection is the
    // only honest source — falling back to the global save default for
    // buffers that were never loaded from disk.
    QString eol = ed->property("lineEndingOverride")
                      .toString();
    if (eol.isEmpty()) {
        eol = ed->property("detectedLineEnding").toString();
    }
    if (eol.isEmpty()) {
        const QString text = ed->toPlainText();
        if (text.contains(QStringLiteral("\r\n"))) {
            eol = QStringLiteral("CRLF");
        } else if (text.contains(u'\n')) {
            eol = QStringLiteral("LF");
        } else {
            eol = lineEndingForSaving_;
        }
    }
    const QSignalBlocker blocker(eolCombo_);
    eolCombo_->setCurrentText(eol);
}

void MainWindow::onEolChanged(int index)
{
    if (index < 0) {
        return;
    }
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        return;
    }
    ed->setProperty("lineEndingOverride",
                    eolCombo_->currentText());
}

void MainWindow::watchEditorFile(CodeEditor* ed, bool watch)
{
    if (ed == nullptr || ed->filePath().isEmpty()) {
        return;
    }
    const QString absolute = QFileInfo(ed->filePath()).absoluteFilePath();
    if (watch) {
        if (!fileWatcher_->files().contains(absolute)) {
            fileWatcher_->addPath(absolute);
        }
    } else {
        fileWatcher_->removePath(absolute);
    }
}

void MainWindow::reloadEditorFromDisk(CodeEditor* ed)
{
    using namespace LightCpp::Text;
    const TextFileResult result = readDetectedTextFile(ed->filePath());
    if (!result.hasValue()) {
        outputPanel_->appendBuildOutput(
            tr("Reload failed for %1: %2")
                .arg(ed->filePath(), toString(result.error())));
        return;
    }
    const TextFileContent& content = result.value();
    // loadUtf8 replaces the text but the fold rebuild re-attaches the
    // collapsed regions by index + header text, so folds survive a reload.
    ed->loadUtf8(content.utf8);
    setEncodingInfo(ed, toName(content.encoding));
    ed->setProperty("detectedLineEnding",
                    QString::fromLatin1(LightCpp::Text::toString(content.lineEndings)));
    // Every path that reads the file also records whether it had a BOM:
    // that flag — not the encoding drop-down, which cannot express it — is
    // what the next save writes back (Text::bomOnSave).
    ed->setProperty("sourceHadBom", content.hadBom);
    // The file may have become writable (or read-only) outside the IDE.
    ed->setReadOnly(!QFileInfo(ed->filePath()).isWritable());
    if (lsp_->isRunning() && usesLanguageServer(ed->lintPath())
        && !fileExceeds(ed->filePath(), largeFileParseMB_)) {
        // changeDocument(): the buffer changed under the server's feet, so
        // didChange is the right notification; it opens the document if the
        // server has not seen it yet, instead of a second didOpen for one it
        // already has.
        lsp_->changeDocument(ed->lintPath(), QString::fromUtf8(content.utf8));
    }
    outputPanel_->appendBuildOutput(
        tr("Reloaded (changed on disk): %1").arg(ed->filePath()));
    // The file may have changed enough to be a different kind of read; the
    // guessed/verified flag follows the read, not the tab.
    noteEncodingGuess(ed, content);
    updateEolCombo(ed);
}

void MainWindow::onWatchedFileChanged(const QString& path)
{
    CodeEditor* ed = nullptr;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* candidate = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (candidate != nullptr
            && QFileInfo(candidate->filePath()).absoluteFilePath()
                   == QFileInfo(path).absoluteFilePath()) {
            ed = candidate;
            break;
        }
    }
    if (ed == nullptr) {
        // Nobody has this file open; stop watching it.
        fileWatcher_->removePath(path);
        return;
    }

    // A write from this process fires the same signal. Within the window it
    // is ours: skip, and make sure the path is still watched.
    if (const qint64 writtenAt = selfWriteMs_.value(path, 0);
        writtenAt != 0
        && QDateTime::currentMSecsSinceEpoch() - writtenAt < 750) {
        return;
    }
    selfWriteMs_.remove(path);

    if (!QFileInfo::exists(path)) {
        outputPanel_->appendBuildOutput(
            tr("File deleted on disk: %1").arg(path));
        return;
    }

    if (ed->isModified()) {
        // Do not touch the buffer — the user has unsaved work. Just say so.
        outputPanel_->appendBuildOutput(
            tr("File changed on disk with unsaved changes in the editor: %1")
                .arg(path));
    } else {
        reloadEditorFromDisk(ed);
    }
    // A deleted-then-recreated file is dropped from the watch list.
    if (QFileInfo::exists(path) && !fileWatcher_->files().contains(path)) {
        fileWatcher_->addPath(path);
    }
}

void MainWindow::updateEncodingCombo(CodeEditor* editor)
{
    if (!editor) return;
    const QString enc = editor->encodingLabel();
    // Match by canonical encoding name (slot 1 may show "ANSI (GBK)" but
    // the editor stores the canonical name, e.g. "GBK"; we resolve via
    // fromName so both forms select the same slot).
    const auto parsed = LightCpp::Text::fromName(enc.toUtf8());
    QSignalBlocker blocker(encodingCombo_);
    bool matched = false;
    if (parsed.has_value()) {
        for (int i = 0; i < encodingCombo_->count(); ++i) {
            const auto e = encodingCombo_->itemData(i)
                                .value<LightCpp::Text::TextEncoding>();
            if (e == *parsed) {
                encodingCombo_->setCurrentIndex(i);
                matched = true;
                break;
            }
        }
    }
    // Fallback: match by display text.
    if (!matched) {
        for (int i = 0; i < encodingCombo_->count(); ++i) {
            if (encodingCombo_->itemText(i) == enc) {
                encodingCombo_->setCurrentIndex(i);
                matched = true;
                break;
            }
        }
    }
    if (!matched) {
        encodingCombo_->setCurrentIndex(0);  // default to UTF-8
    }
    // The drop-down has to say what the log line says: a guess and a verified
    // read chose the same slot, and the tooltip is the only place on that bar
    // where the difference can live without breaking the label the save path
    // parses (encodingLabel() must stay a plain encoding name).
    encodingCombo_->setToolTip(
        editor->property("encodingGuessed").toBool()
            ? tr("Encoding guessed from the file's bytes — not verified by a "
                 "BOM. The next save writes the buffer back in this encoding.")
            : QString());
}

void MainWindow::setEncodingInfo(CodeEditor* editor, const QString& encodingName)
{
    editor->setEncodingLabel(encodingName);
    updateEncodingCombo(editor);
}

void MainWindow::noteEncodingGuess(CodeEditor* editor,
                                   const LightCpp::Text::TextFileContent& content)
{
    namespace LT = LightCpp::Text;
    // The flag is per tab, and it starts unacknowledged: the first save is the
    // moment the guess becomes the file's bytes, so that is when the user is
    // asked. Re-reading the file (encoding override, external reload) resets
    // both — a different read deserves its own question.
    editor->setProperty("encodingGuessed", !content.detectionReliable);
    editor->setProperty("encodingGuessAcknowledged", false);
    const QString warning = LT::encodingGuessWarning(
        content.encoding, content.detectionReliable, content.invalidUtf8Sequences);
    if (!warning.isEmpty()) {
        outputPanel_->appendBuildOutput(warning);
    }
    updateEncodingCombo(editor);  // the tooltip carries the same marker
}
// ---------------------------------------------------------------------------
// Syntax check (clangd over LSP)
// ---------------------------------------------------------------------------
void MainWindow::onSyntaxCheckToggled(bool enabled)
{
    if (enabled) {
        // Re-derive the launch first: the engine may have changed since the
        // last start (a new kit, a different settings page), and starting
        // with a stale program would run the previous engine. With no editor
        // open there is nothing to route, so this stays quiet and the first
        // tab that a plugin claims starts the matching server.
        refreshLanguageServerForActiveEditor();
        if (lsp_->isRunning()) {
            appendLanguageServerLog(
                tr("Starting language server: %1").arg(lsp_->serverPath()));
        }
    } else {
        lsp_->stop();
        appendLanguageServerLog(tr("Language server stopped"));
        // Clear all diagnostic markers and any pending completion popups.
        pendingCompletions_.clear();
        pendingDefinitions_.clear();
        // In-flight declaration/implementation/references answers are dead
        // with the server: drop them so a stale response is never applied.
        navigationKinds_.clear();
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                ed->setDiagnostics({});
                ed->dismissPopup();
            }
        }
        // The server is gone, so its diagnostics are no longer meaningful.
        diagnosticsByFile_.clear();
        rebuildProblems();
    }
    updateNavigationActions();
}

// ---------------------------------------------------------------------------
// Problems list
// ---------------------------------------------------------------------------
void MainWindow::rebuildProblems()
{
    QList<ProblemEntry> problems;
    for (auto it = diagnosticsByFile_.constBegin();
         it != diagnosticsByFile_.constEnd(); ++it) {
        for (const LightCpp::App::LspDiagnostic& d : it.value()) {
            ProblemEntry entry;
            entry.filePath = it.key();
            entry.line = d.startLine;
            entry.column = d.startColumn;
            entry.severity = d.severity;
            entry.message = d.message;
            entry.code = d.code;
            problems.append(entry);
        }
    }
    // Stable order: by file, then by position. QHash iteration is arbitrary,
    // so sorting is what keeps the list from jumping around between updates.
    std::sort(problems.begin(), problems.end(),
              [](const ProblemEntry& a, const ProblemEntry& b) {
        if (a.filePath != b.filePath) {
            return a.filePath.compare(b.filePath, Qt::CaseInsensitive) < 0;
        }
        if (a.line != b.line) return a.line < b.line;
        return a.column < b.column;
    });
    outputPanel_->setProblems(problems);
}

// ---------------------------------------------------------------------------
// Compiler problems (parsed from the compiler / build-system log)
// ---------------------------------------------------------------------------
void MainWindow::clearCompilerProblems()
{
    compilerProblems_.clear();
    outputPanel_->setCompilerProblems({});
    // Strip the compiler markers off the editors; the LSP squiggles come
    // straight back from diagnosticsByFile_ (that map stays LSP-only).
    applyCompilerDiagnosticsToEditors();
}

void MainWindow::consumeCompilerLines(const QString& text, QString& tail)
{
    if (text.isEmpty()) {
        return;
    }
    const QStringList lines = (tail + text).split(QLatin1Char('\n'));
    // The last element is the unfinished remainder ("" after a trailing
    // newline) — kept for the next chunk.
    for (int i = 0; i < lines.size() - 1; ++i) {
        processCompilerLogLine(lines.at(i));
    }
    tail = lines.last();
}

void MainWindow::processCompilerLogLine(const QString& line)
{
    QString text = line;
    while (text.endsWith(QLatin1Char('\r'))) {
        text.chop(1);
    }
    if (text.isEmpty()) {
        return;
    }
    // The grammar belongs to the toolchain, so the plugin that wraps the
    // compiler owns it. With no parser installed the line stays plain output —
    // the same honest degradation as losing syntax highlighting.
    using LightCpp::Plugin::DiagnosticsParser;
    if (pluginManager_ == nullptr) {
        return;
    }
    // The build log does not carry a language id. Try every installed grammar
    // instead of hard-coding "cpp": a BASIC/Pascal project starts fbc/fpc,
    // whose diagnostics belong to those plugins. C/C++ keeps the first slot so
    // the existing compiler grammar is not displaced by a newer plugin.
    QList<DiagnosticsParser*> parsers = pluginManager_->diagnosticsParsers();
    if (DiagnosticsParser* cpp =
            pluginManager_->diagnosticsParserFor(QStringLiteral("cpp"));
        cpp != nullptr) {
        parsers.removeAll(cpp);
        parsers.prepend(cpp);
    }
    LightCpp::Plugin::PluginDiagnostic parsed;
    bool matched = false;
    for (DiagnosticsParser* parser : parsers) {
        if (parser != nullptr && parser->parseLine(text, &parsed)) {
            matched = true;
            break;
        }
    }
    if (!matched) {
        return;
    }

    ProblemEntry entry;
    entry.severity = parsed.severity == 2 ? 2 : 1;
    entry.message = parsed.message;
    entry.line = parsed.line;
    entry.column = parsed.column;
    if (!parsed.file.isEmpty()) {
        // The compiler prints absolute paths for single-file compiles, but
        // build systems often print paths relative to the step's working
        // directory — resolve those so entries (and editor markers) always
        // point at a real file.
        entry.filePath =
            QDir(currentBuildWorkingDir_).absoluteFilePath(parsed.file);
    }
    // Entries without a location (driver errors) keep an empty filePath and
    // are listed under the "Build" group without navigation.

    compilerProblems_.append(entry);
    outputPanel_->setCompilerProblems(compilerProblems_);
    // Live markers: the squiggle appears while the compiler is still running.
    applyCompilerDiagnosticsToEditors();
}

void MainWindow::applyCompilerDiagnosticsToEditors()
{
    applyingCompilerDiagnostics_ = true;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (ed == nullptr) {
            continue;
        }
        const QString editorPath =
            QFileInfo(ed->lintPath()).absoluteFilePath();

        // Base layer: the LSP diagnostics for this editor, from the
        // LSP-only store (matched by absolute path, as everywhere else).
        QList<LightCpp::App::LspDiagnostic> merged;
        for (auto it = diagnosticsByFile_.constBegin();
             it != diagnosticsByFile_.constEnd(); ++it) {
            if (QFileInfo(it.key()).absoluteFilePath() == editorPath) {
                merged = it.value();
                break;
            }
        }
        QSet<int> lspLines;
        for (const LightCpp::App::LspDiagnostic& d : merged) {
            lspLines.insert(d.startLine);
        }
        // Compiler layer: added only where the LSP has nothing to say on
        // the same line — the LSP's view wins when both report a position.
        for (const ProblemEntry& p : compilerProblems_) {
            if (p.filePath.isEmpty()) {
                continue;  // driver errors have no editor position
            }
            if (QFileInfo(p.filePath).absoluteFilePath() != editorPath) {
                continue;
            }
            if (lspLines.contains(p.line)) {
                continue;
            }
            LightCpp::App::LspDiagnostic d;
            d.startLine = p.line;
            // Same conversion as the jump uses: p.column is gcc's display
            // column, and CodeEditor's squiggles are in UTF-16 code units.
            const int column = LightCpp::App::TextColumns::utf16ColumnForDisplayColumn(
                ed->document()->findBlockByNumber(qMax(p.line, 0)).text(), p.column);
            d.startColumn = column;
            d.endLine = p.line;
            d.endColumn = column;
            d.severity = p.severity;
            d.message = p.message;
            d.code = QStringLiteral("compiler");
            merged.append(d);
        }
        // The echo this triggers is suppressed by the guard flag so the
        // merged list never leaks back into diagnosticsByFile_.
        ed->setDiagnostics(merged);
    }
    applyingCompilerDiagnostics_ = false;
}

void MainWindow::onProblemActivated(const QString& filePath, int line, int column,
                                    bool compilerColumn)
{
    // A compiler entry's column counts display cells (gcc's default unit: each
    // CJK character is two) while the editor counts UTF-16 code units, so the
    // same number means a different character as soon as the line holds
    // non-ASCII text. jumpToLocation() opens or loads the editor first, so the
    // conversion can work from the text that is actually about to be shown.
    jumpToLocation(filePath, line, column, compilerColumn);
}

void MainWindow::jumpToLocation(const QString& filePath, int line, int column,
                                bool compilerColumn)
{
    // Convert only a compiler's column, and only once the editor holding the
    // line is in hand — the LSP's columns are already in editor units.
    const auto editorColumn = [compilerColumn, line](CodeEditor* ed, int rawColumn) {
        if (!compilerColumn || ed == nullptr) {
            return rawColumn;
        }
        return LightCpp::App::TextColumns::utf16ColumnForDisplayColumn(
            ed->document()->findBlockByNumber(qMax(line, 0)).text(), rawColumn);
    };

    // A diagnostic or a definition may belong to an unsaved buffer, whose
    // "path" is a virtual temp location rather than a real file — look for an
    // open tab first and only fall back to loading from disk.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (ed == nullptr) {
            continue;
        }
        if (QFileInfo(ed->lintPath()).absoluteFilePath()
                == QFileInfo(filePath).absoluteFilePath()) {
            tabWidget_->setCurrentIndex(i);
            ed->gotoLocation(line, editorColumn(ed, column));
            return;
        }
    }
    if (CodeEditor* ed = openFileInTab(filePath)) {
        ed->gotoLocation(line, editorColumn(ed, column));
    } else {
        outputPanel_->appendBuildOutput(
            tr("Cannot jump to %1: the file could not be opened.").arg(filePath));
    }
}

void MainWindow::onFormatDocument()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No active file to format."));
        return;
    }
    // Single-file policy from lightcpp.1.md §2: the server's own formatter
    // first, the standalone tool only when it cannot answer. Both produce the
    // same style — the difference is that clangd already has the file parsed.
    if (tryFormatWithLanguageServer(ed)) {
        return;
    }
    formatWithTool(ed);
}

bool MainWindow::tryFormatWithLanguageServer(CodeEditor* ed)
{
    if (ed == nullptr || lsp_ == nullptr || !lsp_->isRunning()) {
        return false;
    }
    const QString path = ed->lintPath();
    // The server formats documents it has been told about. A language whose
    // plugin registers no server (or whose file sits outside the open
    // project) goes to the standalone tool instead.
    if (!usesLanguageServer(path)) {
        return false;
    }
    // 4 spaces matches the editor's own tab stop (CodeEditor sets it once,
    // from the font); sending the real value keeps clangd's output stable
    // when it re-indents continuation lines.
    const int id = lsp_->requestFormatting(path, 4, true);
    if (id == 0) {
        // The document is not open on the server (server restarted since the
        // tab was created). clang-format can still do the job.
        return false;
    }
    latestLspFormatRequest_ = id;
    formatTarget_ = ed;
    statusBar()->showMessage(tr("Formatting %1...").arg(tabTitleFor(ed)), 2000);
    return true;
}

void MainWindow::onLspFormattingReady(
    int requestId, const QString& filePath,
    const QList<LightCpp::App::LspTextEdit>& edits)
{
    Q_UNUSED(filePath);
    if (requestId != latestLspFormatRequest_) {
        return;
    }
    latestLspFormatRequest_ = 0;
    CodeEditor* ed = formatTarget_;
    if (ed == nullptr) {
        return;
    }
    if (edits.isEmpty()) {
        // No edits: either the file was already formatted or this clangd was
        // built without the clang-format library. Falling back is cheap and
        // correct in the first case, so prefer the tool over guessing — but
        // only when it exists, otherwise the user gets a "not found" error
        // for a file that was in fact formatted.
        if (formattingAvailable(formatterProbePath(ed))) {
            formatWithTool(ed);
        } else {
            statusBar()->showMessage(
                tr("%1 was already formatted").arg(tabTitleFor(ed)), 4000);
        }
        return;
    }

    int skipped = 0;
    const int applied = applyWorkspaceEdits(edits, &skipped);
    if (applied == 0) {
        statusBar()->showMessage(
            tr("Formatting produced no applicable edit"), 4000);
        return;
    }
    statusBar()->showMessage(tr("Formatted %1").arg(tabTitleFor(ed)), 4000);
}

void MainWindow::formatWithTool(CodeEditor* ed)
{
    if (formatter_ == nullptr) {
        formatter_ = new LightCpp::App::CodeFormatter(this);
        connect(formatter_, &LightCpp::App::CodeFormatter::formatted, this,
                &MainWindow::onFormatted);
        connect(formatter_, &LightCpp::App::CodeFormatter::failed, this,
                &MainWindow::onFormatFailed);
    }
    // Per request, not once: the provider is chosen by the buffer's own
    // pattern, and two tabs may well belong to two different languages.
    const QString path = formatterProbePath(ed);
    applyFormatterProviders(path);
    if (!formattingAvailable(path)) {
        const auto* provider = pluginManager_ != nullptr
                                   ? pluginManager_->formatterFor(path)
                                   : nullptr;
        const QString message = formatterUnavailableMessage(ed->filePath(),
                                                            provider);
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(message);
        statusBar()->showMessage(message, 6000);
        return;
    }

    // The buffer's own file names the style search; an untitled buffer has
    // none, and the formatter then falls back to its own default, which is
    // what it would do anyway for a file that does not exist yet.
    const QTextCursor sel = ed->textCursor();
    if (sel.hasSelection()) {
        const int startLine =
            ed->document()->findBlock(sel.selectionStart()).blockNumber() + 1;
        const int endLine =
            ed->document()->findBlock(sel.selectionEnd()).blockNumber() + 1;
        latestFormatRequest_ = formatter_->formatRange(
            ed->toPlainText(), ed->filePath(),
            LightCpp::Plugin::FormatRange{startLine, endLine});
    } else {
        latestFormatRequest_ =
            formatter_->format(ed->toPlainText(), ed->filePath());
    }
    formatTarget_ = ed;
    statusBar()->showMessage(tr("Formatting %1...").arg(tabTitleFor(ed)), 2000);
}

void MainWindow::onFormatted(int requestId, const QString& text)
{
    // Only the newest request counts: an earlier run's answer describes text
    // the user has since changed, and applying it would throw that away.
    if (requestId != latestFormatRequest_ || formatTarget_.isNull()) {
        return;
    }
    CodeEditor* ed = formatTarget_;
    // A format that changes nothing must not dirty the buffer or the undo
    // stack, so report it rather than pretending work happened.
    const bool changed = (text != ed->toPlainText());
    ed->applyFormattedText(text);
    if (changed) {
        // The tab's modification dot is maintained by the editor's textChanged
        // handler, so there is nothing to set here beyond the caret, which
        // applyFormattedText() has already restored.
        statusBar()->showMessage(tr("Formatted %1").arg(tabTitleFor(ed)), 4000);
    } else {
        statusBar()->showMessage(tr("%1 was already formatted").arg(tabTitleFor(ed)),
                                 4000);
    }
}

void MainWindow::onFormatFailed(int requestId, const QString& message)
{
    if (requestId != latestFormatRequest_) {
        return;
    }
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    outputPanel_->appendBuildOutput(tr("Formatting failed: %1").arg(message));
    statusBar()->showMessage(tr("Formatting failed — see the Build Log"), 6000);
}

// ---------------------------------------------------------------------------
// Batch formatting (clang-format -i over a folder / the project)
// ---------------------------------------------------------------------------
void MainWindow::onFormatFolder()
{
    const QString dir =
        QFileDialog::getExistingDirectory(this, tr("Format Folder"));
    if (!dir.isEmpty()) {
        formatFolder(dir);
    }
}

void MainWindow::onFormatProject()
{
    formatFolder(projectRootDirectory());
}

void MainWindow::formatFolder(const QString& dir)
{
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    if (dir.isEmpty() || !QFileInfo(dir).isDir()) {
        outputPanel_->appendBuildOutput(
            tr("Format folder: %1 is not a directory.").arg(dir));
        return;
    }
    // Folder formatting stays C/C++: a directory holds files of many
    // languages and BatchFormatter runs a single provider over all of them.
    applyFormatterProviders(kCppFormatterProbe);
    if (!formattingAvailable(kCppFormatterProbe)) {
        const QString message = missingFormatterMessage();
        outputPanel_->appendBuildOutput(message);
        statusBar()->showMessage(message, 6000);
        return;
    }

    const QStringList files = collectFormatFiles(dir);
    if (files.isEmpty()) {
        outputPanel_->appendBuildOutput(
            tr("Format folder: no C/C++ files under %1.").arg(dir));
        return;
    }

    // Buffers with unsaved edits are skipped, not rewritten: clang-format
    // would change the disk copy out from under them, and a later save
    // would throw that formatting away anyway. The user's edits win.
    const QSet<QString> dirty = openModifiedFilePaths();
    QStringList runnable;
    runnable.reserve(files.size());
    for (const QString& file : files) {
        if (!dirty.contains(QFileInfo(file).absoluteFilePath())) {
            runnable.append(file);
        }
    }
    const int skipped = files.size() - runnable.size();

    // At/above the threshold a batch is a large diff — ask before rewriting
    // a whole tree the user may only have meant to look at.
    if (runnable.size() >= LightCpp::App::BatchFormatter::kWarnThreshold) {
        QString text =
            tr("About to reformat %1 files under\n%2\n\n"
               "This rewrites the files in place. Continue?")
                .arg(runnable.size())
                .arg(QDir::toNativeSeparators(dir));
        if (skipped > 0) {
            text += tr("\n\n%1 open file(s) with unsaved changes will be "
                       "skipped.")
                        .arg(skipped);
        }
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("Format Many Files"), text,
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            outputPanel_->appendBuildOutput(
                tr("Batch format cancelled (%1 files).").arg(runnable.size()));
            return;
        }
    }

    if (batchFormatter_ == nullptr) {
        batchFormatter_ = new LightCpp::App::BatchFormatter(this);
        connect(batchFormatter_, &LightCpp::App::BatchFormatter::progress,
                this, &MainWindow::onBatchProgress);
        connect(batchFormatter_, &LightCpp::App::BatchFormatter::finished,
                this, &MainWindow::onBatchFinished);
        // The object did not exist when applyFormatterProviders() ran at the
        // top of this function, so it has no plugin yet. Without this call the
        // batch would start with a null provider and fail every file.
        applyFormatterProviders(kCppFormatterProbe);
    }

    batchFormattedPaths_.clear();
    if (skipped > 0) {
        outputPanel_->appendBuildOutput(
            tr("Skipping %1 open file(s) with unsaved changes.").arg(skipped));
    }
    outputPanel_->appendBuildOutput(
        tr("--- Formatting %1 files under %2 ---")
            .arg(runnable.size())
            .arg(QDir::toNativeSeparators(dir)));
    latestBatchRequestId_ = batchFormatter_->formatFiles(runnable, dir);
    statusBar()->showMessage(tr("Formatting %1/%2...")
                                 .arg(0)
                                 .arg(runnable.size()));
}

void MainWindow::onBatchProgress(int done, int total, const QString& file,
                                 bool success)
{
    // Successes are collected so the matching open tabs can be reloaded at
    // the end; failures are already listed in the finished() summary, so no
    // per-file log line here.
    if (success) {
        batchFormattedPaths_.append(file);
    }
    statusBar()->showMessage(tr("Formatting %1/%2: %3")
                                 .arg(done)
                                 .arg(total)
                                 .arg(QFileInfo(file).fileName()));
}

void MainWindow::onBatchFinished(int requestId, int formatted, int failed,
                                 const QStringList& failures)
{
    if (requestId != latestBatchRequestId_) {
        return;  // a superseded batch reporting late
    }
    latestBatchRequestId_ = 0;
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    outputPanel_->appendBuildOutput(
        tr("--- Batch format finished: %1 formatted, %2 failed ---")
            .arg(formatted)
            .arg(failed));
    for (const QString& failure : failures) {
        outputPanel_->appendBuildOutput(failure);
    }
    reloadFormattedOpenTabs(batchFormattedPaths_);
    batchFormattedPaths_.clear();
    if (failed == 0) {
        statusBar()->showMessage(
            tr("Batch format finished: %1 file(s)").arg(formatted), 6000);
    } else {
        statusBar()->showMessage(
            tr("Batch format finished with %1 failure(s) — see the Build Log")
                .arg(failed),
            6000);
    }
}

QStringList MainWindow::collectFormatFiles(const QString& dir) const
{
    const QString root = QDir(dir).absolutePath();
    QStringList files;
    QDirIterator it(root, QDir::Files | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        // Build output and vendored dependencies are not ours to reformat:
        // skipping them keeps the batch fast and the diff reviewable. Only
        // directory components are excluded — the chosen root itself is
        // never excluded, so an explicit pick wins.
        const QString relative = QDir(root).relativeFilePath(path);
        QStringList parts =
            relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (!parts.isEmpty()) {
            parts.removeLast();  // drop the file name
        }
        bool excluded = false;
        for (const QString& part : parts) {
            if (part.startsWith(QLatin1Char('.'))
                || part == QLatin1String("build")
                || part == QLatin1String("CMakeFiles")
                || part == QLatin1String("third_party")
                || part == QLatin1String("node_modules")) {
                excluded = true;
                break;
            }
        }
        if (excluded || pluginManager_ == nullptr
            || pluginManager_->formatterFor(path) == nullptr) {
            continue;
        }
        files.append(QFileInfo(path).absoluteFilePath());
    }
    // Sorted so the Build Log reads the same on every run.
    std::sort(files.begin(), files.end());
    return files;
}

void MainWindow::reloadFormattedOpenTabs(const QStringList& paths)
{
    if (paths.isEmpty()) {
        return;
    }
    QSet<QString> rewritten;
    rewritten.reserve(paths.size());
    for (const QString& path : paths) {
        rewritten.insert(QFileInfo(path).absoluteFilePath());
    }
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        // Modified buffers keep the user's edits — the batch skipped their
        // files, so there is nothing on disk to pick up either.
        if (ed == nullptr || ed->isModified()) {
            continue;
        }
        const QString path = ed->filePath();
        if (path.isEmpty()
            || !rewritten.contains(QFileInfo(path).absoluteFilePath())) {
            continue;
        }
        // Re-read with the tab's own encoding: the batch only reflowed the
        // bytes clang-format accepted, so the encoding the file was opened
        // with is still the right one.
        using namespace LightCpp::Text;
        const auto parsed = fromName(ed->encodingLabel().toUtf8());
        if (!parsed.has_value()) {
            continue;
        }
        const TextFileResult result = readTextFileWithEncoding(path, *parsed);
        if (!result.hasValue()) {
            outputPanel_->appendBuildOutput(
                tr("Reload after format failed for %1: %2")
                    .arg(path, toString(result.error())));
            continue;
        }
        // loadUtf8 clears the modified flag; the textChanged handler then
        // re-pushes the document to clangd through the lint debounce.
        ed->loadUtf8(result.value().utf8);
        ed->setProperty(
            "detectedLineEnding",
            QString::fromLatin1(
                LightCpp::Text::toString(result.value().lineEndings)));
    }
}

QSet<QString> MainWindow::openModifiedFilePaths() const
{
    QSet<QString> result;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (ed == nullptr || !ed->isModified()) {
            continue;
        }
        // Untitled buffers have no path — they were never going to be in a
        // folder listing anyway.
        const QString path = ed->filePath();
        if (!path.isEmpty()) {
            result.insert(QFileInfo(path).absoluteFilePath());
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Project (CMake / Dev-C++)
// ---------------------------------------------------------------------------
void MainWindow::onOpenFolder()
{
    const QString dir = chooseDirectory(tr("Open Folder"), QString());
    if (!dir.isEmpty()) {
        openFolder(dir);
    }
}

void MainWindow::openFolder(const QString& dir)
{
    if (!LightCpp::Project::isDirectory(dir)) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(
            tr("Cannot open folder: %1 is not a directory.").arg(dir));
        return;
    }

    // A folder the user picked by hand is a root in its own right, so the
    // Explorer is pointed at it *before* anything is decided about projects.
    // If it turns out to hold one, openProjectFile() moves the root down to
    // where the project actually starts.
    fileExplorer_->setRootPath(dir);
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    outputPanel_->appendBuildOutput(tr("Opened folder: %1").arg(dir));

    // The plugin manager decides what counts as a descriptor: a folder
    // holding a format no installed plugin can open is an ordinary folder,
    // which is what the user sees when they disable that plugin.
    const auto descriptor = LightCpp::Project::projectFileIn(dir, pluginManager_);
    if (!descriptor.has_value()) {
        // Moving to a folder that is not a project leaves the previous project
        // behind: Build would otherwise keep building something the user has
        // visibly navigated away from.
        if (projectKind_ != ProjectKind::None) {
            const QString previous = projectRootDirectory();
            clearProjectState();
            syncLanguageServerForProjectChange(previous);
            outputPanel_->appendBuildOutput(
                tr("Project closed: %1 was left behind.").arg(previous));
        }
        outputPanel_->appendBuildOutput(
            tr("No project descriptor here — showing the folder on its own."));
        // The status-bar git slot follows the folder just opened: leaving a
        // repository behind (or entering one) must show up immediately.
        syncGitWorkingDirectory();
        // Leaving the previous project also drops its config/ overlay; the
        // base settings apply again from here on.
        syncSettingsOverlays();
        return;
    }

    // Passing showInExplorer: the descriptor's directory is the project root,
    // which is the folder worth showing — and a descriptor always lives in
    // its own project's folder, so a project ends up rooted where it starts.
    openProjectFile(descriptor->filePath, true);
}

void MainWindow::onOpenProject()
{
    // One dialog for every format. The combined first entry is assembled
    // from the backends' own filters, so a new project plugin shows up here
    // without this code learning its extension — asking the user to say
    // which format they have would be asking them to make a distinction the
    // file already makes.
    QStringList pluginFilters;
    if (pluginManager_ != nullptr) {
        pluginFilters = pluginManager_->projectFilters();
    }
    const QString filter = LightCpp::App::projectFileDialogFilter(pluginFilters);
    QString path;
    if (pluginManager_ != nullptr) {
        if (auto* provider = pluginManager_->fileDialogProvider()) {
            path = provider->openProjectFile(this, tr("Open Project"), filter);
        }
    }
    if (path.isEmpty()
        && (pluginManager_ == nullptr
            || pluginManager_->fileDialogProvider() == nullptr)) {
        path = QFileDialog::getOpenFileName(this, tr("Open Project"), QString(),
                                            filter);
    }
    if (!path.isEmpty()) {
        openProjectFile(path, true);
    }
}

void MainWindow::onCloseProject()
{
    if (projectKind_ == ProjectKind::None) {
        return;
    }
    // A program started from this project does not get to outlive it: closing
    // the project stops the run, the same as Tools > Stop Program would.
    const bool programRunning = runner_ != nullptr
        && runner_->state() != QProcess::NotRunning;
    const bool terminalRunning = terminalRunner_ != nullptr
        && terminalRunner_->state() != QProcess::NotRunning;
    if (programRunning || terminalRunning) {
        onStopProgram();
    }
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    const QString previous = projectRootDirectory();
    closeTabsUnderDirectory(previous);
    clearProjectState();
    syncLanguageServerForProjectChange(previous);
    // No project, no overlay: the project's config/ stops applying here.
    syncSettingsOverlays();
    outputPanel_->appendBuildOutput(tr("Project closed."));
}

void MainWindow::clearProjectState()
{
    // Remember where the project was before the state is torn down: the
    // Explorer is still rooted there, and the user's folder should survive
    // closing the project they opened inside it.
    const QString root = projectRootDirectory();
    projectKind_ = ProjectKind::None;
    hasPluginProject_ = false;
    pluginSummary_ = {};
    projectPath_.clear();
    lastProjectExe_.clear();
    runConfig_ = {};
    projectTarget_.clear();
    if (projectTargetCombo_ != nullptr) {
        const QSignalBlocker blocker(projectTargetCombo_);
        projectTargetCombo_->clear();
        projectTargetCombo_->addItem(tr("All targets"), QString());
        projectTargetCombo_->setEnabled(false);
    }
    if (projectManager_ != nullptr) {
        projectManager_->clearProject();
    }
    updateWindowTitle();
    updateProjectActions();
    syncGitWorkingDirectory();
    if (!root.isEmpty() && fileExplorer_ != nullptr
        && fileExplorer_->rootPath() == root) {
        // Nothing was opened *around* the project, so there is no outer folder
        // to fall back to — the Explorer keeps showing where the user was
        // rather than emptying itself out.
        outputPanel_->appendBuildOutput(
            tr("The Explorer still shows %1.").arg(root));
    }
}

void MainWindow::onConfigureProject()
{
    currentProjectOperation_ = ProjectOperation::Build;
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    if (projectKind_ == ProjectKind::None) {
        outputPanel_->appendBuildOutput(tr("No project is open."));
        return;
    }
    // Configure is a backend capability, not a CMake special case: a format
    // that has nothing to configure answers with an empty list and gets told
    // so, and a format that does configure gets its own command line.
    LightCpp::Plugin::ProjectBackend* backend =
        hasPluginProject_ && pluginManager_ != nullptr
            ? pluginManager_->backendFor(pluginSummary_.filePath)
            : nullptr;
    if (backend == nullptr) {
        outputPanel_->appendBuildOutput(
            tr("The plugin that opened this project is no longer loaded — "
               "cannot configure."));
        return;
    }
    projectSteps_ = toProjectSteps(backend->configureSteps(makeBuildRequest()));
    if (projectSteps_.isEmpty()) {
        outputPanel_->appendBuildOutput(
            tr("%1 is configured by its own descriptor — nothing to do.")
                .arg(projectDisplayName()));
        return;
    }
    startProjectBuildSteps();
}

void MainWindow::onBuildProject()
{
    currentProjectOperation_ = ProjectOperation::Build;
    runAfterProjectBuild_ = false;
    projectSteps_ = projectBuildSteps();
    if (!projectSteps_.isEmpty()) {
        startProjectBuildSteps();
    }
}

void MainWindow::onBuildAndRunProject()
{
    if (projectKind_ == ProjectKind::None) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No project is open."));
        return;
    }
    currentProjectOperation_ = ProjectOperation::Build;
    // The run is armed before the build starts: finishProjectBuild() checks
    // this flag and would otherwise have to know who asked for the build.
    runAfterProjectBuild_ = true;
    projectSteps_ = projectBuildSteps();
    if (projectSteps_.isEmpty()) {
        runAfterProjectBuild_ = false;  // nothing will reach finishProjectBuild
        return;
    }
    startProjectBuildSteps();
}

void MainWindow::onRunProject()
{
    if (projectKind_ == ProjectKind::None) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No project is open."));
        return;
    }
    // Ask the backend rather than trusting a remembered path: the user may
    // have built outside the IDE, or switched configuration in between. Every
    // format answers the same question — "which binary does this
    // configuration produce?" — including CMake, which used to answer it here.
    if (hasPluginProject_ && pluginManager_ != nullptr) {
        if (auto* backend = pluginManager_->backendFor(pluginSummary_.filePath)) {
            const QString resolved = backend->outputPath(currentBuildConfigurationName());
            if (!resolved.isEmpty()) {
                lastProjectExe_ = resolved;
            }
        }
    }
    const QString target = projectRunTarget();
    if (target.isEmpty() || !QFileInfo::exists(target)) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(
            tr("Nothing to run yet — build the project first (%1).")
                .arg(actBuildProject_->shortcut().toString()));
        return;
    }
    // A backend that names a runner (an interpreter) also names its working
    // set: the project root, so relative paths in the script resolve the way
    // the user expects. Compiled binaries run next to their output. The
    // project's saved run configuration overrides arguments, working
    // directory and environment when it is not empty.
    QStringList arguments;
    QString workDir = QFileInfo(target).absolutePath();
    if (projectKind_ == ProjectKind::Plugin && hasPluginProject_) {
        arguments = pluginSummary_.runArguments;
        if (!pluginSummary_.projectDir.isEmpty()) {
            workDir = pluginSummary_.projectDir;
        }
    }
    if (!runConfig_.arguments.isEmpty()) {
        arguments = runConfig_.arguments;
    }
    const QString configuredDir = runConfig_.workingDirectory.trimmed();
    if (!configuredDir.isEmpty()) {
        const QString baseDir = projectRootDirectory();
        workDir = QFileInfo(configuredDir).isAbsolute()
                      ? configuredDir
                      : QDir(baseDir).absoluteFilePath(configuredDir);
    }
    startProgram(target, workDir, arguments, runConfig_.environment);
}

void MainWindow::runProjectOperation(ProjectOperation operation)
{
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    if (projectKind_ == ProjectKind::None) {
        outputPanel_->appendBuildOutput(tr("No project is open."));
        return;
    }
    LightCpp::Plugin::ProjectBackend* backend =
        hasPluginProject_ && pluginManager_ != nullptr
            ? pluginManager_->backendFor(pluginSummary_.filePath)
            : nullptr;
    if (backend == nullptr) {
        outputPanel_->appendBuildOutput(
            tr("The plugin that opened this project is no longer loaded — "
               "cannot continue."));
        return;
    }
    const LightCpp::Plugin::BuildRequest request = makeBuildRequest();
    QList<LightCpp::Plugin::BuildStep> steps;
    QString label;
    switch (operation) {
    case ProjectOperation::Build:
        steps = backend->buildSteps(request);
        label = tr("build");
        break;
    case ProjectOperation::Clean:
        steps = backend->cleanSteps(request);
        label = tr("clean");
        break;
    case ProjectOperation::Rebuild:
        steps = backend->cleanSteps(request);
        steps.append(backend->buildSteps(request));
        label = tr("rebuild");
        break;
    case ProjectOperation::Install:
        steps = backend->installSteps(request);
        label = tr("install");
        break;
    case ProjectOperation::Deploy:
        steps = backend->deploySteps(request);
        label = tr("deploy");
        break;
    }
    if (steps.isEmpty()) {
        outputPanel_->appendBuildOutput(
            tr("No %1 steps for %2 — the required build tools are missing, "
               "or the build tree is not configured yet.")
                .arg(label, projectDisplayName()));
        return;
    }
    currentProjectOperation_ = operation;
    runAfterProjectBuild_ = false;
    projectSteps_ = toProjectSteps(steps);
    startProjectBuildSteps();
}

void MainWindow::onCleanProject()
{
    runProjectOperation(ProjectOperation::Clean);
}

void MainWindow::onRebuildProject()
{
    runProjectOperation(ProjectOperation::Rebuild);
}

void MainWindow::onInstallProject()
{
    runProjectOperation(ProjectOperation::Install);
}

void MainWindow::onDeployProject()
{
    runProjectOperation(ProjectOperation::Deploy);
}

void MainWindow::onRunConfiguration()
{
    if (projectKind_ == ProjectKind::None) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No project is open."));
        return;
    }
    LightCpp::App::RunConfigurationDialog dialog(runConfig_, projectRootDirectory(),
                                                 this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    runConfig_ = dialog.configuration();
    QString error;
    if (!LightCpp::App::RunConfigurationStore::saveForProject(projectPath_,
                                                              runConfig_,
                                                              &error)) {
        QMessageBox::warning(this, tr("Run Configuration"), error);
        return;
    }
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    outputPanel_->appendBuildOutput(
        tr("Run configuration saved for %1.").arg(projectDisplayName()));
}

bool MainWindow::projectSupportsCppFormatting() const
{
    if (projectKind_ != ProjectKind::Plugin || projectPath_.isEmpty()) {
        return false;
    }
    const QString name = QFileInfo(projectPath_).fileName().toLower();
    return name == QLatin1String("cmakelists.txt")
           || name == QLatin1String("makefile")
           || name == QLatin1String("gnumakefile")
           || name.endsWith(QLatin1String(".dev"))
           || name.endsWith(QLatin1String(".dsp"))
           || name.endsWith(QLatin1String(".vcxproj"))
           || name.endsWith(QLatin1String(".pro"));
}

void MainWindow::closeTabsUnderDirectory(const QString& root,
                                         const QString& keepRoot)
{
    if (root.isEmpty() || tabWidget_ == nullptr) {
        return;
    }
    const QString cleanRoot = QDir::cleanPath(QFileInfo(root).absoluteFilePath());
    const QString prefix = cleanRoot.endsWith(QLatin1Char('/'))
                               ? cleanRoot
                               : cleanRoot + QLatin1Char('/');
    const QString cleanKeep = keepRoot.isEmpty()
                                  ? QString()
                                  : QDir::cleanPath(
                                        QFileInfo(keepRoot).absoluteFilePath());
    const QString keepPrefix = cleanKeep.isEmpty()
                                   ? QString()
                                   : (cleanKeep.endsWith(QLatin1Char('/'))
                                          ? cleanKeep
                                          : cleanKeep + QLatin1Char('/'));
    for (int i = tabWidget_->count() - 1; i >= 0; --i) {
        QWidget* page = tabWidget_->widget(i);
        if (page == nullptr) {
            continue;
        }
        QString path;
        bool modified = false;
        if (auto* ed = qobject_cast<CodeEditor*>(page)) {
            path = ed->filePath();
            modified = ed->isModified();
        } else if (pluginEditors_.contains(page)) {
            path = page->property("path").toString();
            auto* handle = pluginEditors_.value(page);
            modified = handle != nullptr && handle->isModified();
        }
        if (path.isEmpty() || modified) {
            // Unsaved work is never discarded by a project switch.
            continue;
        }
        const QString clean = QDir::cleanPath(path);
        if (clean.startsWith(prefix)
            && (keepPrefix.isEmpty() || !clean.startsWith(keepPrefix))) {
            onCloseTab(i);
        }
    }
}

QString MainWindow::projectRunTarget() const
{
    if (projectKind_ == ProjectKind::Plugin && hasPluginProject_) {
        return pluginSummary_.runProgram.isEmpty() ? lastProjectExe_
                                                   : pluginSummary_.runProgram;
    }
    return {};
}

void MainWindow::openProjectFile(const QString& path, bool showInExplorer)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("Cannot open project: %1 does not exist.").arg(path));
        return;
    }

    // Where the previous project was rooted (empty if none). The language
    // server has to be re-pointed whenever this changes: its rootUri and the
    // compilation database it reads both belong to the project it started on.
    const QString previousRoot = projectRootDirectory();

    outputPanel_->showChannel(OutputPanel::ChannelBuild);

    {
        // Every format — CMake included — belongs to a project backend
        // plugin. The first backend that claims the file owns it; the IDE core
        // knows no concrete format at all any more.
        LightCpp::Plugin::ProjectBackend* backend =
            pluginManager_ == nullptr
                ? nullptr
                : pluginManager_->backendFor(info.absoluteFilePath());
        if (backend == nullptr) {
            // The Build Log alone is easy to miss when that panel is
            // collapsed, so an unopenable file used to look like a dead
            // click. Say it in a dialog and name the formats that do work.
            QStringList supported;
            if (pluginManager_ != nullptr) {
                supported = pluginManager_->projectFilters();
            }
            const QString message =
                LightCpp::App::unrecognisedProjectMessage(info.fileName(),
                                                           supported);
            outputPanel_->appendBuildOutput(message);
            QMessageBox::warning(this, tr("Open Project"), message);
            return;
        }
        QString error;
        LightCpp::Plugin::ProjectSummary summary;
        if (!backend->openProject(info.absoluteFilePath(), &summary, &error)) {
            outputPanel_->appendBuildOutput(
                tr("Cannot read %1: %2").arg(path, error));
            return;
        }
        pluginSummary_ = summary;
        hasPluginProject_ = true;
        projectKind_ = ProjectKind::Plugin;
        projectPath_ = info.absoluteFilePath();
        lastProjectExe_ = summary.outputPath;
        runConfig_ = LightCpp::App::RunConfigurationStore::loadForProject(
            projectPath_);
        // Switching projects closes the previous project's unmodified tabs so
        // the editor does not strand files the user has left behind.
        const QString newRoot = QDir::cleanPath(projectRootDirectory());
        if (!previousRoot.isEmpty()
            && QDir::cleanPath(previousRoot) != newRoot) {
            // A project opened inside the previous folder keeps its own tabs.
            closeTabsUnderDirectory(previousRoot, newRoot);
        }
        // The format that claimed the file names the banner; every backend
        // that fills formatName gets "X project opened", the rest stay
        // generic rather than claiming a format they are not.
        const QString formatName = summary.formatName.isEmpty()
                                       ? tr("Project")
                                       : summary.formatName;
        outputPanel_->appendBuildOutput(
            tr("%1 project opened: %2 [%3, %4 unit(s)]")
                .arg(formatName,
                     summary.name.isEmpty() ? info.fileName() : summary.name,
                     summary.targetLabel)
                .arg(summary.unitCount));
        outputPanel_->appendBuildOutput(
            tr("Output: %1").arg(lastProjectExe_));
    }

    // The Explorer follows the project rather than the descriptor: a CMake
    // project found by climbing lives at its source dir, and showing the file
    // that was named would hide the tree the user is about to work in.
    if (showInExplorer) {
        fileExplorer_->setRootPath(projectRootDirectory());
    }

    // The Project page now shows what the project is made of — the files CMake
    // compiles plus the project's own headers and CMake files — rather than
    // the folder tree.
    const ProjectManager::ProjectFilePolicy policy =
        buildProjectFilePolicy(pluginManager_);
    projectManager_->setFileTypeLabels(policy.typeLabels);
    projectManager_->setProject(projectDisplayName(), projectRootDirectory(),
                                ProjectManager::collectProjectFiles(
                                    projectRootDirectory(), policy));

    updateWindowTitle();
    openProjectEntryFile();
    // The descriptor goes on top of the recent list (the start-up page
    // routes it back through openFromRecent on the next launch).
    noteRecentFile(info.absoluteFilePath());
    refreshProjectTargets();
    updateProjectActions();
    syncGitWorkingDirectory();
    // The project's own config/ directory (if any) now overlays the
    // executable's settings.
    syncSettingsOverlays();
    // Switching projects re-roots the language server and closes the previous
    // project's documents on it (G11). Runs after the overlays so the
    // effective settings belong to the new project already.
    syncLanguageServerForProjectChange(previousRoot);

    emitPluginEvent(QStringLiteral("project.opened"),
                    QJsonObject{{QStringLiteral("path"), projectRootDirectory()},
                                {QStringLiteral("descriptor"),
                                 info.absoluteFilePath()}});
}

QString MainWindow::projectRootDirectory() const
{
    if (projectKind_ == ProjectKind::Plugin && hasPluginProject_
        && !pluginSummary_.projectDir.isEmpty()) {
        return pluginSummary_.projectDir;
    }
    return projectPath_.isEmpty() ? QString() : QFileInfo(projectPath_).absolutePath();
}

QString MainWindow::projectDisplayName() const
{
    if (projectPath_.isEmpty()) {
        return {};
    }
    const QFileInfo info(projectPath_);
    if (hasPluginProject_ && !pluginSummary_.name.isEmpty()) {
        return pluginSummary_.name;
    }
    return info.fileName();
}

QList<MainWindow::ProjectStep> MainWindow::projectBuildSteps()
{
    outputPanel_->showChannel(OutputPanel::ChannelBuild);

    // One path for every format, including CMake. The backend decides what to
    // run — and whether a configure step is needed at all — while the IDE only
    // resolves the kit's tools and reports what came back. Before this, CMake
    // took a parallel road and the generic path was only ever exercised by
    // plugins, so the two drifted.
    if (projectKind_ == ProjectKind::Plugin && hasPluginProject_) {
        LightCpp::Plugin::ProjectBackend* backend =
            pluginManager_ == nullptr
                ? nullptr
                : pluginManager_->backendFor(pluginSummary_.filePath);
        if (backend == nullptr) {
            outputPanel_->appendBuildOutput(
                tr("The plugin that opened %1 is no longer loaded — cannot "
                   "build.")
                    .arg(pluginSummary_.filePath));
            return {};
        }
        QList<ProjectStep> steps =
            toProjectSteps(backend->buildSteps(makeBuildRequest()));
        if (steps.isEmpty()) {
            // The backend declined (its build tools are missing, most
            // likely) — a silent "nothing happens" is the one outcome worse
            // than a failure, so say why the queue is empty.
            outputPanel_->appendBuildOutput(
                tr("No build steps for %1 — the required build tools are "
                   "missing. See the Plugins channel for details.")
                    .arg(pluginSummary_.filePath));
        }
        return steps;
    }

    outputPanel_->appendBuildOutput(tr("No project is open."));
    return {};
}

void MainWindow::startProjectBuildSteps()
{
    if (projectProcess_ != nullptr
        && projectProcess_->state() != QProcess::NotRunning) {
        outputPanel_->appendBuildOutput(tr("A project build is already running."));
        projectSteps_.clear();
        // The dropped request must not make the running build start a program
        // when it finishes.
        runAfterProjectBuild_ = false;
        return;
    }
    if (projectSteps_.isEmpty()) {
        runAfterProjectBuild_ = false;
        return;
    }

    // A fresh project build starts with a fresh problem list, like a
    // single-file compile: the stale entries of the previous run must not
    // resurface mixed into the new ones.
    clearCompilerProblems();
    projectLineTail_.clear();
    // Where this build's output starts in the Build Log channel: the "save the
    // build log" setting writes this build, not the channel's whole history.
    buildLogStartOffset_ = outputPanel_->buildOutputText().size();
    reportBuildServiceSetup();

    if (projectProcess_ == nullptr) {
        projectProcess_ = new QProcess(this);
        // One stream: CMake writes warnings to stderr and progress to stdout,
        // and interleaving them in the order they happened reads better than
        // two separate halves of the log.
        projectProcess_->setProcessChannelMode(QProcess::MergedChannels);
        connect(projectProcess_, &QProcess::readyReadStandardOutput, this, [this] {
            if (projectProcess_ == nullptr) return;
            // Probed decoding: MSVC speaks the local code page, MinGW UTF-8.
            const QString text = projectBuildDecoder_.decode(
                projectProcess_->readAllStandardOutput());
            if (!text.isEmpty()) {
                outputPanel_->appendBuildOutput(text);
                // Same line-splitting as the single-file compiler: a chunk
                // may end mid-line, so the remainder is kept for next time.
                consumeCompilerLines(text, projectLineTail_);
            }
        });
        connect(projectProcess_,
                QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus status) {
            if (projectProcess_ == nullptr) return;
            const QString tail = projectBuildDecoder_.flush();
            if (!tail.isEmpty()) {
                outputPanel_->appendBuildOutput(tail);
            }
            consumeCompilerLines(tail, projectLineTail_);
            if (!projectLineTail_.isEmpty()) {
                processCompilerLogLine(projectLineTail_);
                projectLineTail_.clear();
            }
            if (status != QProcess::NormalExit || code != 0) {
                finishProjectBuild(false, code);
                return;
            }
            runNextProjectStep();  // next step, or done
        });
        connect(projectProcess_, &QProcess::errorOccurred, this, [this] {
            if (projectProcess_ == nullptr) return;
            if (projectProcess_->error() != QProcess::FailedToStart) {
                return;
            }
            outputPanel_->appendBuildOutput(
                tr("Cannot start %1. Is the toolchain installed and on PATH?")
                    .arg(projectProcess_->program()));
            finishProjectBuild(false, -1);
        });
    }
    runNextProjectStep();
}

void MainWindow::runNextProjectStep()
{
    if (projectSteps_.isEmpty()) {
        finishProjectBuild(true, 0);
        return;
    }
    const ProjectStep step = projectSteps_.takeFirst();

    QDir().mkpath(step.workingDirectory);
    // Relative diagnostic paths the step prints ("src/main.cpp:3:5: ...")
    // are resolved against the step's own working directory.
    currentBuildWorkingDir_ = step.workingDirectory;
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    outputPanel_->appendBuildOutput(
        tr("--- %1 ---").arg(step.label.isEmpty() ? step.program : step.label));
    outputPanel_->appendBuildOutput(
        QStringLiteral("> %1 %2").arg(step.program, step.arguments.join(QLatin1Char(' '))));

    // PATH, in this order: for an MSVC kit the toolset's own bin directory
    // (cl.exe is unusable without it), then the kit's compiler directory (so
    // CMake's compiler detection picks the compiler the kit names — otherwise
    // it finds whatever g++ the IDE's tool directory happens to hold and the
    // project builds with a different toolchain than F7 and clangd use), then
    // the IDE's build-tool directory (cmake/ninja/make plus the MinGW runtime
    // DLLs the binaries it produces need), then everything already on PATH.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QStringList pathParts;

    if (activeKitIsMsvc()) {
        // Exactly what vcvarsall.bat would otherwise have computed, and the
        // same environment the single-file compile builds: cl.exe gets
        // INCLUDE/LIB and its own bin directory, so F7 and Build Project agree
        // on the toolset instead of the project quietly compiling with the
        // IDE's MinGW.
        ensureMsvcToolchainDetected();
        if (!msvcToolchain_.isValid()) {
            outputPanel_->showChannel(OutputPanel::ChannelBuild);
            outputPanel_->appendBuildOutput(
                tr("No MSVC toolchain available: %1").arg(msvcToolchain_.problem));
            finishProjectBuild(false, -1);
            return;
        }
        pathParts.append(msvcToolchain_.binDir);
        // Set rather than appended: a stale environment inherited from a VS
        // developer prompt must not point the compiler at another toolset.
        env.insert(QStringLiteral("INCLUDE"),
                   msvcToolchain_.includeDirs.join(QLatin1Char(';')));
        env.insert(QStringLiteral("LIB"),
                   msvcToolchain_.libDirs.join(QLatin1Char(';')));
    }

    const QString kitBin = kitToolchainDirectory();
    if (!kitBin.isEmpty()) {
        pathParts.append(kitBin);
    }
    const QString buildBin = ToolchainPaths::mingwBin();
    if (!buildBin.isEmpty()) {
        pathParts.append(buildBin);
    }
    pathParts.append(env.value(QStringLiteral("PATH")));
    env.insert(QStringLiteral("PATH"), pathParts.join(QDir::listSeparator()));
    // Backend-supplied variables (a language page's build.env, GOOS/GOARCH)
    // are applied last so they win over inherited values.
    for (const QString& entry : step.environment) {
        const qsizetype equals = entry.indexOf(QLatin1Char('='));
        if (equals > 0) {
            env.insert(entry.left(equals), entry.mid(equals + 1));
        }
    }
    projectProcess_->setProcessEnvironment(env);
    projectProcess_->setWorkingDirectory(step.workingDirectory);
    projectProcess_->start(step.program, step.arguments);
}

void MainWindow::finishProjectBuild(bool succeeded, int exitCode)
{
    projectSteps_.clear();
    // "Build and Run Project" runs only when the build it asked for passed.
    // A failed build disarms it, so the next manual build cannot surprise the
    // user by starting a program.
    const bool runAfterBuild = succeeded && runAfterProjectBuild_;
    runAfterProjectBuild_ = false;
    const QString operationLabel =
        currentProjectOperation_ == ProjectOperation::Clean
            ? tr("clean")
            : currentProjectOperation_ == ProjectOperation::Rebuild
                  ? tr("rebuild")
                  : currentProjectOperation_ == ProjectOperation::Install
                        ? tr("install")
                        : currentProjectOperation_ == ProjectOperation::Deploy
                              ? tr("deploy")
                              : tr("build");
    if (succeeded) {
        outputPanel_->appendBuildOutput(
            tr("--- Project %1 succeeded ---").arg(operationLabel));
        // A clean removed the binary; there is nothing to run until the next
        // build, so do not re-resolve or advertise a target.
        if (currentProjectOperation_ != ProjectOperation::Clean) {
            // Resolve what to run. The build tree is the authority: the IDE may
            // not have been the one that produced the binary.
            if (hasPluginProject_) {
                lastProjectExe_ = pluginSummary_.outputPath;
                lastProjectBuildMs_ = QDateTime::currentMSecsSinceEpoch();
                if (pluginManager_ != nullptr) {
                    if (auto* backend = pluginManager_->backendFor(pluginSummary_.filePath)) {
                        const QString resolved =
                            backend->outputPath(currentBuildConfigurationName());
                        if (!resolved.isEmpty()) {
                            lastProjectExe_ = resolved;
                        }
                    }
                }
            }
            const QString runTarget = projectRunTarget();
            if (!runTarget.isEmpty()) {
                outputPanel_->appendBuildOutput(tr("Run Project will start: %1").arg(runTarget));
            }
        }
        // A successful build may have just written the project's compilation
        // database (G10): clangd reads that once at launch, so a server that
        // is still pointing at the previous state would keep reporting
        // unresolved includes for a project that now has them. Only restart
        // when the database actually appeared or changed — a plain rebuild
        // that touched nothing relevant must not cost a re-index.
        reloadLanguageServerForCompileDatabase();
    } else {
        outputPanel_->appendBuildOutput(
            tr("--- Project %1 failed (exit %2) ---")
                .arg(operationLabel)
                .arg(exitCode));
        // Failed builds jump the panel to the parsed problem list.
        if (!compilerProblems_.isEmpty()) {
            outputPanel_->showChannel(OutputPanel::ChannelProblemsCompiler);
        }
    }
    saveProjectBuildLog(operationLabel);
    updateProjectActions();
    if (runAfterBuild) {
        onRunProject();
    }
}

void MainWindow::saveProjectBuildLog(const QString& operation)
{
    if (settings_ == nullptr || outputPanel_ == nullptr) {
        return;
    }
    const LightCpp::Settings::BuildService build = settings_->preferences().build;
    if (!build.saveBuildLog) {
        return;
    }
    QString directory = build.buildLogDirectory.trimmed();
    if (directory.isEmpty()) {
        // The project folder, not the build tree: the App layer does not know
        // where a plugin's build tree is, and the project folder is always
        // writable next to the sources the build came from.
        directory = projectRootDirectory();
    }
    if (directory.isEmpty()) {
        return;  // a single-file build with no project has nowhere to go
    }
    // Only this build's share of the channel: the panel keeps the output of
    // every earlier build too, and a log that starts with yesterday's build is
    // not a log of this one.
    QString text = outputPanel_->buildOutputText();
    if (buildLogStartOffset_ > 0 && buildLogStartOffset_ < text.size()) {
        text = text.mid(buildLogStartOffset_);
    }
    QString stem = projectDisplayName();
    if (stem.isEmpty()) {
        stem = QStringLiteral("project");
    }
    if (!operation.isEmpty()) {
        stem += QLatin1Char('-') + operation;
    }
    const QString path = QDir(directory).filePath(
        LightCpp::Workbench::Build::buildLogFileName(
            stem, QDateTime::currentDateTime().toString(
                      QStringLiteral("yyyyMMdd-HHmmss"))));
    QString error;
    if (!LightCpp::Workbench::Build::writeBuildLog(path, text, &error)) {
        outputPanel_->appendBuildOutput(
            tr("Cannot write the build log to %1: %2")
                .arg(QDir::toNativeSeparators(path), error));
        return;
    }
    outputPanel_->appendBuildOutput(
        tr("Build log written to %1").arg(QDir::toNativeSeparators(path)));
}

void MainWindow::onShowCompileCommand()
{
    const QString file = activeEditorPath();
    if (file.isEmpty()) {
        QMessageBox::information(
            this, tr("Show Compile Command"),
            tr("Open a source file first: a compile command belongs to one "
               "translation unit."));
        return;
    }
    const QString root = projectRootDirectory();
    const QString directory =
        root.isEmpty()
            ? QString()
            : LightCpp::App::CompileDatabase::findProjectDirectory(root);
    if (directory.isEmpty()) {
        QMessageBox::information(
            this, tr("Show Compile Command"),
            tr("No compile_commands.json was found for %1. Configure the "
               "project: CMake writes the database while configuring.")
                .arg(QDir::toNativeSeparators(root)));
        return;
    }
    QFile database(QDir(directory).filePath(QStringLiteral("compile_commands.json")));
    if (!database.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(
            this, tr("Show Compile Command"),
            tr("Cannot read %1: %2")
                .arg(QDir::toNativeSeparators(database.fileName()),
                     database.errorString()));
        return;
    }
    const LightCpp::Workbench::Build::CompileCommandEntry entry =
        LightCpp::Workbench::Build::compileCommandFor(
            QString::fromUtf8(database.readAll()), file);
    if (!entry.valid) {
        QMessageBox::information(
            this, tr("Show Compile Command"),
            tr("%1 is not in the compilation database. Only files the build "
               "compiles have a command.")
                .arg(QFileInfo(file).fileName()));
        return;
    }
    auto* dialog = new CompileCommandDialog(
        file, entry.directory,
        LightCpp::Workbench::Build::compileCommandText(entry), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void MainWindow::reloadLanguageServerForCompileDatabase()
{
    if (lsp_ == nullptr) {
        return;
    }
    const QString root = projectRootDirectory();
    if (root.isEmpty()) {
        return;
    }
    const LightCpp::App::CompileDatabaseWatch::Stamp now =
        LightCpp::App::CompileDatabaseWatch::stampFor(root);
    if (!LightCpp::App::CompileDatabaseWatch::databaseChanged(lspDatabaseStamp_,
                                                              now)) {
        return;
    }
    lspDatabaseStamp_ = now;
    if (lsp_->isRunning()) {
        appendLanguageServerLog(
            now.directory.isEmpty()
                ? tr("Compilation database changed; restarting the language "
                     "server")
                : tr("Compilation database changed (%1); restarting the "
                     "language server")
                      .arg(now.directory));
        lsp_->stop();
    }
    // Recompute the whole launch now that the database exists: configure
    // reads the directory freshly, so the restart carries the new flag even
    // when nothing else about the project changed.
    configureLanguageServer();
    if (!lsp_->launch().isValid()) {
        return;
    }
    if (actSyntaxCheck_ != nullptr && actSyntaxCheck_->isChecked()
        && !lsp_->isRunning() && !lsp_->isStarting()) {
        lsp_->start();
    }
}

void MainWindow::syncLanguageServerForProjectChange(const QString& previousRoot)
{
    if (lsp_ == nullptr) {
        return;
    }
    const QString root = projectRootDirectory();
    // Which documents the server knows about: everything it was told to open
    // (including a stale session's), not just the tabs that are open now.
    // A tab that held a file from the previous project may still exist with
    // the same path, and the server still needs to let go of anything that
    // is outside the new root.
    QSet<QString> known;
    for (const QString& path : lsp_->openDocuments()) {
        known.insert(path);
    }
    known.unite(lspOpenDocuments_);
    const QSet<QString> outside =
        LightCpp::App::CompileDatabaseWatch::documentsOutsideProject(known, root);
    if (lsp_->isRunning()) {
        for (const QString& path : outside) {
            lsp_->closeDocument(path);
        }
    }
    for (const QString& path : outside) {
        lspOpenDocuments_.remove(path);
        // The old project's diagnostics were reported against a database the
        // server no longer speaks for; drop them with the document, or they
        // stay glued to a tab that is now seeing another project.
        if (diagnosticsByFile_.remove(path)) {
            rebuildProblems();
        }
    }
    if (!outside.isEmpty()) {
        // The markers are painted on the editors, not just listed in the
        // problem panel: clear them from the tabs whose document was closed
        // so an old file does not keep underlining errors the current
        // project never re-reported.
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                if (outside.contains(ed->lintPath())) {
                    ed->setDiagnostics({});
                }
            }
        }
    }
    if (lsp_->isRunning() || lsp_->isStarting()) {
        if (root != previousRoot || !outside.isEmpty()) {
            lsp_->stop();
        }
    }
    if (root.isEmpty()) {
        lspOpenDocuments_.clear();
        return;
    }
    // Re-derive the server for the new root: rootUri, the workspace it walks,
    // and the compilation database it reads all follow the project.
    configureLanguageServer();
    if (lsp_->launch().isValid()
        && (actSyntaxCheck_ != nullptr && actSyntaxCheck_->isChecked())
        && !lsp_->isRunning() && !lsp_->isStarting()) {
        lsp_->start();
    }
}

void MainWindow::refreshProjectTargets()
{
    if (projectTargetCombo_ == nullptr) {
        return;
    }
    QStringList targets;
    if (hasPluginProject_ && pluginManager_ != nullptr) {
        if (auto* backend = pluginManager_->backendFor(pluginSummary_.filePath)) {
            targets = backend->buildTargets();
        }
    }
    const QString previous = projectTarget_;
    const QSignalBlocker blocker(projectTargetCombo_);
    projectTargetCombo_->clear();
    projectTargetCombo_->addItem(tr("All targets"), QString());
    for (const QString& target : targets) {
        projectTargetCombo_->addItem(target, target);
    }
    const int index = projectTargetCombo_->findData(previous);
    projectTargetCombo_->setCurrentIndex(index >= 0 ? index : 0);
    projectTarget_ = projectTargetCombo_->currentData().toString();
    projectTargetCombo_->setEnabled(!targets.isEmpty());
}

void MainWindow::updateProjectActions()
{
    const bool hasProject = (projectKind_ != ProjectKind::None);
    // A library project (static/dynamic) has a build output but nothing to
    // run; a backend says so with producesExecutable, and Run stays off even
    // after the output appears on disk.
    const bool runnable = hasPluginProject_ && pluginSummary_.producesExecutable;
    const QString runTarget = projectRunTarget();
    const bool hasRunTarget = hasProject && runnable && !runTarget.isEmpty()
                              && QFileInfo::exists(runTarget);
    LightCpp::Plugin::ProjectBackend* backend =
        hasPluginProject_ && pluginManager_ != nullptr
            ? pluginManager_->backendFor(pluginSummary_.filePath)
            : nullptr;
    // Capability-driven actions: offered only when the loaded backend actually
    // answers with steps. An enabled action that does nothing is worse than a
    // greyed-out one.
    bool hasConfigure = false;
    bool hasClean = false;
    bool hasBuild = false;
    bool hasInstall = false;
    bool hasDeploy = false;
    if (backend != nullptr) {
        const LightCpp::Plugin::BuildRequest request = makeBuildRequest();
        hasConfigure = !backend->configureSteps(request).isEmpty();
        hasClean = !backend->cleanSteps(request).isEmpty();
        hasBuild = !backend->buildSteps(request).isEmpty();
        hasInstall = !backend->installSteps(request).isEmpty();
        hasDeploy = !backend->deploySteps(request).isEmpty();
    }
    if (actConfigureProject_ != nullptr) {
        actConfigureProject_->setEnabled(backend != nullptr && hasConfigure);
    }
    if (actBuildProject_ != nullptr) {
        actBuildProject_->setEnabled(hasProject);
    }
    if (actCleanProject_ != nullptr) {
        actCleanProject_->setEnabled(backend != nullptr && hasClean);
    }
    if (actRebuildProject_ != nullptr) {
        actRebuildProject_->setEnabled(backend != nullptr
                                       && (hasBuild || hasClean));
    }
    if (actInstallProject_ != nullptr) {
        actInstallProject_->setEnabled(backend != nullptr && hasInstall);
    }
    if (actDeployProject_ != nullptr) {
        actDeployProject_->setEnabled(backend != nullptr && hasDeploy);
    }
    if (actShowCompileCommand_ != nullptr) {
        // Not tied to the backend: any project whose generator wrote a
        // compilation database can answer, whatever plugin built it.
        actShowCompileCommand_->setEnabled(hasProject);
    }
    if (actRunConfig_ != nullptr) {
        actRunConfig_->setEnabled(hasProject);
    }
    if (actBuildRunProject_ != nullptr) {
        // Unlike Run, this one does not need an output yet: building it is
        // part of the action. Library projects still have nothing to start.
        actBuildRunProject_->setEnabled(hasProject && runnable);
    }
    if (actRunProject_ != nullptr) {
        actRunProject_->setEnabled(hasRunTarget);
    }
    if (actCloseProject_ != nullptr) {
        actCloseProject_->setEnabled(hasProject);
    }
    if (actFormatProject_ != nullptr) {
        // Project-wide formatting only applies to C/C++ projects: a Python or
        // Java project has no C/C++ files for clang-format to touch.
        actFormatProject_->setEnabled(hasProject && clangFormatEnabled_
                                      && projectSupportsCppFormatting());
    }
}

// ---------------------------------------------------------------------------
// Git
// ---------------------------------------------------------------------------
QString MainWindow::gitWorkingDirectory() const
{
    if (projectKind_ == ProjectKind::Plugin && hasPluginProject_
        && !pluginSummary_.projectDir.isEmpty()) {
        return pluginSummary_.projectDir;
    }
    // An open Explorer folder is the session's working set, and it wins
    // over a stray editor tab: after browsing to a non-repository folder
    // the git slot must go (bug report 2026-09-30: the branch of whatever
    // directory the process was started in stayed on).
    if (fileExplorer_ != nullptr) {
        const QString root = fileExplorer_->rootPath();
        if (!root.isEmpty() && QFileInfo::exists(root)) {
            return root;
        }
    }
    if (CodeEditor* ed = currentEditor(); ed != nullptr && !ed->filePath().isEmpty()) {
        return QFileInfo(ed->filePath()).absolutePath();
    }
    // Nothing open: no project, no folder, no file. The user's Explorer
    // shows "This PC" — there is no working set for git to describe, and
    // falling back to the process's start-up directory would drag in
    // whatever repository the IDE happened to be launched from (bug
    // report 2026-09-30: launched from dist, git reported LightCpp while
    // the Explorer showed "This PC"). An empty result means "no git".
    return {};
}

void MainWindow::syncGitWorkingDirectory()
{
    updateGitPanelState();
    if (git_ == nullptr) {
        return;
    }
    const QString dir = gitWorkingDirectory();
    if (dir.isEmpty()) {
        // No working set at all: drop the previous directory together with
        // the slot and the remembered status, so nothing from a repository
        // the IDE was launched from survives.
        if (!git_->workingDirectory().isEmpty()) {
            git_->setWorkingDirectory(QString());
            inRepository_ = false;
            gitStatus_ = {};
            statusBar()->removeWidget(statusGit_);
            gitSlotInserted_ = false;
            statusGit_->hide();
            statusGit_->setToolTip(QString());
            setGitActionsEnabled();
        }
        // A window left open on the previous project would keep running git
        // in that directory; close it instead of silently rebinding it.
        if (gitBranchDialog_) {
            gitBranchDialog_->close();
        }
        if (gitHistoryDialog_) {
            gitHistoryDialog_->close();
        }
        return;
    }
    if (git_->workingDirectory() == dir) {
        return;
    }
    git_->setWorkingDirectory(dir);
    if (gitBranchDialog_) {
        gitBranchDialog_->setWorkingDirectory(dir);
    }
    if (gitHistoryDialog_) {
        gitHistoryDialog_->setWorkingDirectory(dir);
    }
    git_->refreshStatus();
}

void MainWindow::onGitRefresh()
{
    syncGitWorkingDirectory();
    // An explicit refresh, so the answer includes every changed file. The
    // automatic ones stay to a single line to keep the pane readable.
    gitStatusWantsFileList_ = true;
    git_->refreshStatus();
}

void MainWindow::onGitStatusReady(const LightCpp::Project::GitStatusSummary& summary)
{
    // `git status` fails outside a repository, and the client reports that as
    // an empty summary rather than as an error to print — so "no branch and no
    // entries" means there is nothing to track here.
    inRepository_ = !summary.branch.isEmpty() || summary.detached
                    || !summary.entries.isEmpty();
    gitStatus_ = summary;

    setGitActionsEnabled();
    if (!inRepository_) {
        // Outside a repository the slot disappears entirely instead of sitting
        // there as an empty label — removeWidget, not just hide(): a hidden
        // widget keeps its separator line in the status bar.
        statusBar()->removeWidget(statusGit_);
        gitSlotInserted_ = false;
        statusGit_->hide();
        statusGit_->setToolTip(QString());
        if (gitStack_ != nullptr) {
            const QString dir = gitWorkingDirectory();
            if (dir.isEmpty()) {
                gitStack_->setCurrentWidget(gitNoFolderPage_);
            } else {
                if (gitNoRepoLabel_ != nullptr) {
                    gitNoRepoLabel_->setText(
                        tr("This folder is not a Git repository.\n%1")
                            .arg(QDir::toNativeSeparators(dir)));
                }
                gitStack_->setCurrentWidget(gitNoRepoPage_);
            }
        }
        if (gitStatusWantsFileList_) {
            outputPanel_->showChannel(OutputPanel::ChannelGit);
            outputPanel_->appendGitOutput(
                tr("--- %1 is not inside a git repository ---")
                    .arg(git_->workingDirectory()));
            outputPanel_->appendGitOutput(
                tr("Git > Initialise Repository creates one here."));
        }
        gitStatusWantsFileList_ = false;
        return;
    }

    // (Re-)insert the slot at the head of the permanent group — its place
    // before the language/cursor/encoding widgets — then bring it up.
    // Qt indexes the bar's TEMPORARY and PERMANENT widgets in one combined
    // list; statusFile_ (stretch 3) is the only temporary widget, so the
    // permanent group starts at combined index 1. insertPermanentWidget(0)
    // would land inside the temporary region: Qt warns "Index out of range"
    // and falls back to appending after the encoding combo. Never test
    // parentWidget() here — removeWidget() does not reparent, so it still
    // reports the status bar even when the slot is out of the item list.
    if (!gitSlotInserted_) {
        statusBar()->insertPermanentWidget(1, statusGit_);
        gitSlotInserted_ = true;
    }
    statusGit_->show();
    statusGit_->setText(summary.label());
    statusGit_->setToolTip(LightCpp::Project::describeGitStatus(summary));
    showGitStatus(summary, gitStatusWantsFileList_);
    gitStatusWantsFileList_ = false;
    if (gitStack_ != nullptr) {
        gitStack_->setCurrentWidget(gitRepoPage_);
        updateGitPanel(summary);
    }
}

void MainWindow::setGitActionsEnabled()
{
    if (actGitRefresh_ != nullptr) {
        actGitRefresh_->setEnabled(true);
    }
    if (actGitStageAll_ != nullptr) {
        actGitStageAll_->setEnabled(inRepository_);
    }
    if (actGitUnstageAll_ != nullptr) {
        actGitUnstageAll_->setEnabled(inRepository_ && gitStatus_.stagedCount() > 0);
    }
    if (actGitCommit_ != nullptr) {
        actGitCommit_->setEnabled(inRepository_ && gitStatus_.stagedCount() > 0);
    }
    if (actGitLog_ != nullptr) {
        actGitLog_->setEnabled(inRepository_);
    }
    updateGitDiffActionsState();
    if (actGitBranches_ != nullptr) {
        actGitBranches_->setEnabled(inRepository_);
    }
    if (actGitClone_ != nullptr) {
        actGitClone_->setEnabled(LightCpp::App::GitClient::isAvailable());
    }
    if (actGitInit_ != nullptr) {
        actGitInit_->setEnabled(!inRepository_);
    }
    updateGitCommitButton();
}

namespace {

/// True when `file` lies inside `dir` (both normalised absolute paths). A
/// file from outside the repository must not be passed to `git diff --`:
/// git rejects it with "is outside repository".
bool pathInsideDirectory(const QString& file, const QString& dir)
{
    if (file.isEmpty() || dir.isEmpty()) {
        return false;
    }
    const QString normalizedFile =
        QDir::cleanPath(QFileInfo(file).absoluteFilePath());
    const QString normalizedDir =
        QDir::cleanPath(QDir(dir).absolutePath());
#ifdef Q_OS_WIN
    constexpr Qt::CaseSensitivity kCase = Qt::CaseInsensitive;
#else
    constexpr Qt::CaseSensitivity kCase = Qt::CaseSensitive;
#endif
    if (normalizedFile.compare(normalizedDir, kCase) == 0) {
        return false;
    }
    const QString prefix = normalizedDir.endsWith(QLatin1Char('/'))
                               ? normalizedDir
                               : normalizedDir + QLatin1Char('/');
    return normalizedFile.startsWith(prefix, kCase);
}

}  // namespace

void MainWindow::updateGitDiffActionsState()
{
    if (actGitDiff_ == nullptr) {
        return;
    }
    const QString activeFile = activeEditorPath();
    // With no active file the diff covers the whole working tree, which is a
    // legitimate answer; with one, it must belong to the open repository.
    const bool fileAllowed =
        activeFile.isEmpty()
        || pathInsideDirectory(activeFile, gitWorkingDirectory());
    const bool canDiff = inRepository_ && fileAllowed;
    actGitDiff_->setEnabled(canDiff);
    if (actGitDiffStaged_ != nullptr) {
        actGitDiffStaged_->setEnabled(canDiff
                                      && gitStatus_.stagedCount() > 0);
    }
    if (!canDiff && !activeFile.isEmpty() && inRepository_) {
        actGitDiff_->setStatusTip(
            tr("The active file is outside the open Git repository"));
    } else {
        actGitDiff_->setStatusTip(
            tr("Show the unstaged changes of the active file"));
    }
}

void MainWindow::updateGitPanelState()
{
    if (gitStack_ == nullptr) {
        return;
    }
    const QString dir =
        fileExplorer_ != nullptr ? fileExplorer_->rootPath() : QString();
    if (dir.isEmpty()) {
        gitStack_->setCurrentWidget(gitNoFolderPage_);
        return;
    }

    const auto repository = LightCpp::Project::gitRepositoryRoot(dir);
    if (!repository.has_value()) {
        if (gitNoRepoLabel_ != nullptr) {
            gitNoRepoLabel_->setText(
                tr("This folder is not a Git repository.\n%1")
                    .arg(QDir::toNativeSeparators(dir)));
        }
        gitStack_->setCurrentWidget(gitNoRepoPage_);
        return;
    }

    if (gitPanelRepositoryRoot_ != *repository) {
        gitPanelRepositoryRoot_ = *repository;
        if (gitChangesTree_ != nullptr) {
            gitChangesTree_->clear();
        }
        if (gitBranchLabel_ != nullptr) {
            gitBranchLabel_->setText(tr("Loading..."));
        }
    }
    gitStack_->setCurrentWidget(gitRepoPage_);
}

void MainWindow::updateGitPanel(
    const LightCpp::Project::GitStatusSummary& summary)
{
    if (gitRepoPage_ == nullptr) {
        return;
    }
    gitPanelRepositoryRoot_ =
        LightCpp::Project::gitRepositoryRoot(gitWorkingDirectory())
            .value_or(gitWorkingDirectory());
    if (gitBranchLabel_ != nullptr) {
        gitBranchLabel_->setText(
            summary.label().isEmpty() ? tr("(no branch)") : summary.label());
    }
    if (gitCommitMessage_ != nullptr) {
        const QString branch = summary.branch.isEmpty() ? tr("HEAD")
                                                        : summary.branch;
        gitCommitMessage_->setPlaceholderText(
            tr("Message (Ctrl+Enter to commit on '%1')").arg(branch));
    }
    rebuildGitChangesTree(summary);
    updateGitCommitButton();
}

void MainWindow::rebuildGitChangesTree(
    const LightCpp::Project::GitStatusSummary& summary)
{
    if (gitChangesTree_ == nullptr) {
        return;
    }
    gitChangesTree_->clear();

    const auto absolutePath = [this](const QString& path) {
        return gitPanelRepositoryRoot_.isEmpty()
                   ? path
                   : QDir(gitPanelRepositoryRoot_).filePath(path);
    };

    const auto addGroup = [this](const QString& title, int count) {
        auto* group = new QTreeWidgetItem(gitChangesTree_);
        group->setText(0, QStringLiteral("%1 (%2)").arg(title).arg(count));
        group->setFirstColumnSpanned(true);
        group->setFlags(Qt::ItemIsEnabled);
        QFont font = group->font(0);
        font.setBold(true);
        group->setFont(0, font);
        group->setExpanded(true);
        return group;
    };

    const auto addEntry = [this, &absolutePath](QTreeWidgetItem* group,
                                                const LightCpp::Project::GitEntry& entry,
                                                bool staged) {
        const QString path = absolutePath(entry.path);
        auto* item = new QTreeWidgetItem(group);
        item->setText(0, entry.isUntracked() ? QStringLiteral("U")
                                             : entry.code());
        item->setText(1, entry.path);
        item->setToolTip(1, QDir::toNativeSeparators(path));
        if (!entry.originalPath.isEmpty()) {
            item->setToolTip(
                1, tr("%1 (was %2)")
                       .arg(QDir::toNativeSeparators(path),
                            QDir::toNativeSeparators(entry.originalPath)));
        }
        item->setData(0, Qt::UserRole, path);
        item->setData(0, Qt::UserRole + 1, staged);
        item->setData(0, Qt::UserRole + 2, entry.isUntracked());

        auto* action = new QToolButton(gitChangesTree_);
        action->setObjectName(QStringLiteral("gitFileActionButton"));
        action->setAutoRaise(true);
        action->setText(staged ? QStringLiteral("\u2212")
                               : QStringLiteral("+"));
        action->setToolTip(staged ? tr("Unstage") : tr("Stage"));
        connect(action, &QToolButton::clicked, this,
                [this, path, staged] { stageGitPath(path, !staged); });
        gitChangesTree_->setItemWidget(item, 2, action);
    };

    int stagedCount = 0;
    int changedCount = 0;
    for (const LightCpp::Project::GitEntry& entry : summary.entries) {
        if (entry.hasStagedChanges()) {
            ++stagedCount;
        }
        if (entry.hasUnstagedChanges() || entry.isUntracked()) {
            ++changedCount;
        }
    }

    if (stagedCount > 0) {
        auto* group = addGroup(tr("Staged Changes"), stagedCount);
        for (const LightCpp::Project::GitEntry& entry : summary.entries) {
            if (entry.hasStagedChanges()) {
                addEntry(group, entry, true);
            }
        }
    }
    if (changedCount > 0) {
        auto* group = addGroup(tr("Changes"), changedCount);
        for (const LightCpp::Project::GitEntry& entry : summary.entries) {
            if (entry.hasUnstagedChanges() || entry.isUntracked()) {
                addEntry(group, entry, false);
            }
        }
    }
    if (stagedCount == 0 && changedCount == 0) {
        auto* clean = new QTreeWidgetItem(gitChangesTree_);
        clean->setText(0, tr("No changes"));
        clean->setFlags(Qt::ItemIsEnabled);
        clean->setForeground(0, palette().brush(QPalette::Disabled,
                                               QPalette::Text));
    }
    gitChangesTree_->expandAll();
}

void MainWindow::stageGitPath(const QString& path, bool stage)
{
    if (git_ == nullptr || path.isEmpty()) {
        return;
    }
    const QString name = QFileInfo(path).fileName();
    if (stage) {
        git_->run({QStringLiteral("add"), QStringLiteral("--"), path},
                  tr("git add %1").arg(name));
    } else {
        git_->run({QStringLiteral("restore"), QStringLiteral("--staged"),
                   QStringLiteral("--"), path},
                  tr("git restore --staged %1").arg(name));
    }
}

void MainWindow::discardGitPath(const QString& path, bool untracked)
{
    if (git_ == nullptr || path.isEmpty()) {
        return;
    }
    const QString name = QFileInfo(path).fileName();
    const QString question =
        untracked
            ? tr("Delete the untracked file \"%1\"? This cannot be undone.")
                  .arg(name)
            : tr("Discard all changes in \"%1\"? This cannot be undone.")
                  .arg(name);
    if (QMessageBox::question(this, tr("Discard Changes"), question,
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }
    if (untracked) {
        if (!QFile::remove(path)) {
            outputPanel_->showChannel(OutputPanel::ChannelGit);
            outputPanel_->appendGitOutput(
                tr("Could not delete %1").arg(QDir::toNativeSeparators(path)));
        }
        git_->refreshStatus();
        return;
    }
    git_->run({QStringLiteral("checkout"), QStringLiteral("--"), path},
              tr("git checkout -- %1").arg(name));
}

void MainWindow::showGitDiffForPath(const QString& path, bool staged)
{
    if (git_ == nullptr || path.isEmpty()) {
        return;
    }
    QStringList args{QStringLiteral("diff")};
    if (staged) {
        args << QStringLiteral("--staged");
    }
    args << QStringLiteral("--") << path;
    git_->run(args, staged ? tr("git diff --staged") : tr("git diff"));
}

void MainWindow::onGitChangesContextMenu(const QPoint& pos)
{
    if (gitChangesTree_ == nullptr) {
        return;
    }
    QTreeWidgetItem* item = gitChangesTree_->itemAt(pos);
    if (item == nullptr || item->parent() == nullptr) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    const bool staged = item->data(0, Qt::UserRole + 1).toBool();
    const bool untracked = item->data(0, Qt::UserRole + 2).toBool();

    QMenu menu(this);
    QAction* openAction = menu.addAction(tr("Open File"));
    QAction* diffAction =
        menu.addAction(staged ? tr("Open Staged Changes") : tr("Open Changes"));
    menu.addSeparator();
    QAction* stageAction = menu.addAction(staged ? tr("Unstage") : tr("Stage"));
    QAction* discardAction = menu.addAction(tr("Discard Changes"));
    discardAction->setEnabled(!staged);

    QAction* chosen =
        menu.exec(gitChangesTree_->viewport()->mapToGlobal(pos));
    if (chosen == nullptr) {
        return;
    }
    if (chosen == openAction) {
        openFile(path);
    } else if (chosen == diffAction) {
        showGitDiffForPath(path, staged);
    } else if (chosen == stageAction) {
        stageGitPath(path, !staged);
    } else if (chosen == discardAction) {
        discardGitPath(path, untracked);
    }
}

void MainWindow::onGitChangesItemActivated(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column);
    if (item == nullptr || item->parent() == nullptr) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    if (!path.isEmpty()) {
        openFile(path);
    }
}

void MainWindow::onGitCreateRepository()
{
    // The Git panel's "Create Repository..." button and the menu's
    // "Initialise Repository" both open the same guided flow.
    onGitInit();
}

bool MainWindow::ensureSavedBeforeCommit()
{
    QStringList modifiedHtml;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        QWidget* page = tabWidget_->widget(i);
        if (page == nullptr) {
            continue;
        }
        bool isModified = false;
        if (LightCpp::Plugin::EditorHandle* handle = pluginEditors_.value(page);
            handle != nullptr) {
            isModified = handle->isModified();
        } else if (auto* editor = qobject_cast<CodeEditor*>(page);
                   editor != nullptr) {
            isModified = editor->document()->isModified();
        }
        if (isModified) {
            modifiedHtml.append(tabWidget_->tabText(i).toHtmlEscaped());
        }
    }
    if (modifiedHtml.isEmpty()) {
        return true;
    }

    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("Unsaved Changes"));
    box.setTextFormat(Qt::RichText);
    box.setText(tr("<p>These buffers have changes that are not on disk:</p>"
                   "<p>%1</p>"
                   "<p>A commit only records what Git can read from disk, so "
                   "unsaved edits would be left out.</p>")
                    .arg(modifiedHtml.join(QStringLiteral("<br/>"))));
    QPushButton* save = box.addButton(tr("Save All and Commit"),
                                      QMessageBox::AcceptRole);
    QPushButton* commitAnyway =
        box.addButton(tr("Commit Without Saving"), QMessageBox::DestructiveRole);
    QPushButton* cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(save);
    box.exec();

    if (box.clickedButton() == cancel) {
        return false;
    }
    if (box.clickedButton() == commitAnyway) {
        return true;
    }

    // Save through the ordinary Save path: it asks for a name when a buffer is
    // still Untitled, and it runs the same encoding checks as Ctrl+S.
    const int previous = tabWidget_->currentIndex();
    onSaveAll();
    if (previous >= 0 && previous < tabWidget_->count()) {
        tabWidget_->setCurrentIndex(previous);
    }
    // onSaveAll() returns silently when the user cancels a Save As: a commit
    // after that would knowingly leave the buffer out, so refuse it.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        QWidget* page = tabWidget_->widget(i);
        bool stillModified = false;
        if (LightCpp::Plugin::EditorHandle* handle = pluginEditors_.value(page);
            handle != nullptr) {
            stillModified = handle->isModified();
        } else if (auto* editor = qobject_cast<CodeEditor*>(page);
                   editor != nullptr) {
            stillModified = editor->document()->isModified();
        }
        if (stillModified) {
            return false;
        }
    }
    return true;
}

void MainWindow::onGitCommitFromPanel()
{
    if (git_ == nullptr || !inRepository_ || gitCommitMessage_ == nullptr) {
        return;
    }
    if (!ensureSavedBeforeCommit()) {
        return;
    }
    const QString message = gitCommitMessage_->toPlainText().trimmed();
    if (message.isEmpty()) {
        return;
    }
    // Like VS Code's commit box: when nothing is staged, stage everything
    // first so a message alone is enough to commit the visible changes.
    if (gitStatus_.stagedCount() == 0) {
        if (gitStatus_.isEmpty()) {
            return;
        }
        git_->run({QStringLiteral("add"), QStringLiteral("-A")},
                  QStringLiteral("git add -A"));
    }
    gitCommitFromPanel_ = true;
    git_->run(gitCommitArguments(message), QStringLiteral("git commit"));
}

QStringList MainWindow::gitCommitArguments(const QString& message) const
{
    QStringList arguments{QStringLiteral("commit")};
    if (gitSignCommit_ != nullptr && gitSignCommit_->isChecked()) {
        arguments << QStringLiteral("-S");
    }
    arguments << QStringLiteral("-m") << message;
    return arguments;
}

void MainWindow::updateGitCommitButton()
{
    if (gitCommitButton_ != nullptr) {
        const bool hasMessage =
            gitCommitMessage_ != nullptr
            && !gitCommitMessage_->toPlainText().trimmed().isEmpty();
        const bool hasChanges = !gitStatus_.isEmpty();
        gitCommitButton_->setEnabled(inRepository_ && hasMessage
                                     && hasChanges);
        gitCommitButton_->setToolTip(
            inRepository_ && hasMessage && gitStatus_.stagedCount() == 0
                ? tr("Stage all changes and commit")
                : tr("Commit staged changes"));
    }
    if (gitStageAllButton_ != nullptr) {
        gitStageAllButton_->setEnabled(inRepository_ && !gitStatus_.isEmpty());
    }
    if (gitUnstageAllButton_ != nullptr) {
        gitUnstageAllButton_->setEnabled(inRepository_
                                         && gitStatus_.stagedCount() > 0);
    }
}

void MainWindow::showGitStatus(const LightCpp::Project::GitStatusSummary& summary,
                               bool withFileList)
{
    outputPanel_->showChannel(OutputPanel::ChannelGit);
    outputPanel_->appendGitOutput(
        tr("--- %1 ---").arg(summary.label().isEmpty() ? tr("no branch")
                                                       : summary.label()));
    outputPanel_->appendGitOutput(LightCpp::Project::describeGitStatus(summary));
    if (!withFileList) {
        return;
    }
    for (const LightCpp::Project::GitEntry& entry : summary.entries) {
        QString line = QStringLiteral("%1  %2").arg(entry.code(), entry.path);
        if (!entry.originalPath.isEmpty()) {
            line += QStringLiteral("   (was %1)").arg(entry.originalPath);
        }
        outputPanel_->appendGitOutput(line);
    }
}

void MainWindow::onGitCommandFinished(const QString& title, const QString& text,
                                      int exitCode)
{
    outputPanel_->showChannel(OutputPanel::ChannelGit);
    outputPanel_->appendGitOutput(
        exitCode == 0 ? tr("--- %1 ---").arg(title)
                      : tr("--- %1 (exit %2) ---").arg(title).arg(exitCode));
    if (!text.isEmpty()) {
        outputPanel_->appendGitOutput(text);
    }

    if (gitCreateRepositoryButton_ != nullptr) {
        gitCreateRepositoryButton_->setEnabled(true);
    }

    if (!pendingCloneTarget_.isEmpty() && title == QStringLiteral("git clone")) {
        const QString target = pendingCloneTarget_;
        pendingCloneTarget_.clear();
        if (exitCode == 0) {
            openFolder(target);
        } else {
            // The wizard pointed git at the clone's parent; a failed clone
            // never calls openFolder(), so that pointer would stay and every
            // later Git menu action would keep running in the wrong folder.
            git_->setWorkingDirectory(gitWorkingDirectory());
            git_->refreshStatus();
        }
    }

    if (!pendingInitTarget_.isEmpty() && title == QStringLiteral("git init")) {
        const QString target = pendingInitTarget_;
        pendingInitTarget_.clear();
        if (exitCode == 0) {
            openFolder(target);
        } else {
            git_->setWorkingDirectory(gitWorkingDirectory());
            git_->refreshStatus();
        }
    }

    if (title == QStringLiteral("git commit") && gitCommitFromPanel_) {
        if (exitCode == 0 && gitCommitMessage_ != nullptr) {
            gitCommitMessage_->clear();
        }
        gitCommitFromPanel_ = false;
    }

    // Every command can change the branch, the index or the working tree, so
    // the status bar is re-read rather than guessed at.
    if (inRepository_ || exitCode == 0) {
        git_->refreshStatus();
    }
}

void MainWindow::onGitStageAll()
{
    git_->run({QStringLiteral("add"), QStringLiteral("--all")},
              QStringLiteral("git add --all"));
}

void MainWindow::onGitUnstageAll()
{
    // `git reset` with no paths is the documented way to clear the index; on a
    // branch with no commits yet it has nothing to reset to and says so, which
    // is a better outcome than silently doing nothing.
    git_->run({QStringLiteral("reset"), QStringLiteral("--quiet")},
              QStringLiteral("git reset"));
}

void MainWindow::onGitCommit()
{
    if (!inRepository_) {
        return;
    }
    if (!ensureSavedBeforeCommit()) {
        return;
    }
    bool accepted = false;
    const QString message = QInputDialog::getMultiLineText(
        this, tr("Commit"), tr("Commit message:"), QString(), &accepted);
    if (!accepted || message.trimmed().isEmpty()) {
        return;
    }
    git_->run(gitCommitArguments(message.trimmed()), QStringLiteral("git commit"));
}

void MainWindow::showGitWindow(QWidget* window)
{
    if (window == nullptr) {
        return;
    }
    window->show();
    window->raise();
    window->activateWindow();
}

void MainWindow::logGitWindowMessage(const QString& text)
{
    if (outputPanel_ == nullptr || text.isEmpty()) {
        return;
    }
    outputPanel_->showChannel(OutputPanel::ChannelGit);
    outputPanel_->appendGitOutput(text);
}

void MainWindow::onGitLog()
{
    if (git_ == nullptr) {
        return;
    }
    if (!inRepository_) {
        logGitWindowMessage(
            tr("Open a folder inside a Git repository to see its history."));
        return;
    }
    if (!gitHistoryDialog_) {
        gitHistoryDialog_ = new GitHistoryDialog(gitWorkingDirectory(), this);
        gitHistoryDialog_->setAttribute(Qt::WA_DeleteOnClose);
        connect(gitHistoryDialog_, &GitHistoryDialog::message, this,
                &MainWindow::logGitWindowMessage);
        connect(gitHistoryDialog_, &GitHistoryDialog::repositoryChanged, this,
                [this] {
                    if (git_ != nullptr) {
                        git_->refreshStatus();
                    }
                });
    } else {
        gitHistoryDialog_->setWorkingDirectory(gitWorkingDirectory());
    }
    showGitWindow(gitHistoryDialog_);
}

void MainWindow::onGitBranches()
{
    if (git_ == nullptr) {
        return;
    }
    if (!inRepository_) {
        logGitWindowMessage(
            tr("Open a folder inside a Git repository to manage its branches."));
        return;
    }
    if (!gitBranchDialog_) {
        gitBranchDialog_ = new GitBranchDialog(gitWorkingDirectory(), this);
        gitBranchDialog_->setAttribute(Qt::WA_DeleteOnClose);
        connect(gitBranchDialog_, &GitBranchDialog::message, this,
                &MainWindow::logGitWindowMessage);
        connect(gitBranchDialog_, &GitBranchDialog::repositoryChanged, this,
                [this] {
                    if (git_ != nullptr) {
                        git_->refreshStatus();
                    }
                });
        connect(gitBranchDialog_, &GitBranchDialog::openFileRequested, this,
                [this](const QString& path) { openFile(path); });
    } else {
        gitBranchDialog_->setWorkingDirectory(gitWorkingDirectory());
    }
    showGitWindow(gitBranchDialog_);
}

void MainWindow::onGitClone()
{
    startGitWizard(true);
}

void MainWindow::showGitDiff(bool staged)
{
    QStringList args{QStringLiteral("diff")};
    if (staged) {
        args << QStringLiteral("--staged");
    }
    // Narrowing to the active file is what makes the command useful from the
    // editor; with nothing open it shows the whole tree, which is still the
    // right answer to "what have I changed". Only narrow to a file that
    // actually belongs to the repository — `git diff -- <outside file>`
    // fails with "is outside repository".
    const QString activeFile = activeEditorPath();
    if (!activeFile.isEmpty()) {
        if (pathInsideDirectory(activeFile, gitWorkingDirectory())) {
            args << QStringLiteral("--")
                 << QDir::fromNativeSeparators(
                        QFileInfo(activeFile).absoluteFilePath());
        } else {
            outputPanel_->showChannel(OutputPanel::ChannelGit);
            outputPanel_->appendGitOutput(
                tr("The active file is outside the repository; showing the "
                   "whole working tree instead."));
        }
    }
    git_->run(args, staged ? tr("git diff --staged") : tr("git diff"));
}

void MainWindow::onGitInit()
{
    startGitWizard(false);
}

void MainWindow::startGitWizard(bool clonePreselected)
{
    if (git_ == nullptr) {
        return;
    }
    // "Initialise" on a folder that is already a repository used to return
    // without a word, which reads as a broken menu item. Say why instead.
    if (!clonePreselected && inRepository_) {
        QMessageBox::information(
            this, tr("Initialise Git Repository"),
            tr("This folder is already inside a Git repository:\n%1\n\n"
               "Use Git > Branches, Tags, Remotes, Stash... to manage it.")
                .arg(QDir::toNativeSeparators(gitWorkingDirectory())));
        return;
    }
    using LightCpp::App::GitInitResult;
    using LightCpp::App::GitInitWizard;
    // Guided flow: folder, local init vs clone, options, summary. The old
    // direct `git init` had no confirmation and, with no folder open, only
    // printed a line to the Git channel.
    GitInitWizard wizard(clonePreselected ? QString() : gitWorkingDirectory(), this);
    wizard.setCloneMode(clonePreselected);
    if (wizard.exec() != QDialog::Accepted) {
        return;
    }
    const GitInitResult result = wizard.result();
    if (result.directory.isEmpty()) {
        return;
    }

    if (result.mode == GitInitResult::Mode::CloneRemote) {
        if (result.remoteUrl.isEmpty()) {
            return;
        }
        const QFileInfo targetInfo(result.directory);
        const QString parent = targetInfo.absolutePath();
        QStringList args{QStringLiteral("clone")};
        if (!result.branch.isEmpty()) {
            args << QStringLiteral("-b") << result.branch;
        }
        args << result.remoteUrl << result.directory;
        pendingCloneTarget_ = result.directory;
        git_->setWorkingDirectory(QDir(parent).exists() ? parent
                                                        : QDir::homePath());
        git_->run(args, QStringLiteral("git clone"));
        if (gitCreateRepositoryButton_ != nullptr) {
            gitCreateRepositoryButton_->setEnabled(false);
        }
        return;
    }

    if (!QFileInfo(result.directory).isDir()) {
        QMessageBox::warning(this, tr("Initialise Git Repository"),
                             tr("The folder does not exist:\n%1")
                                 .arg(QDir::toNativeSeparators(result.directory)));
        return;
    }
    // Starter files are written before the queued git commands run.
    if (result.createReadme) {
        const QString path =
            QDir(result.directory).filePath(QStringLiteral("README.md"));
        if (!QFileInfo::exists(path)) {
            QFile file(path);
            if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
                file.write("# "
                           + QFileInfo(result.directory).fileName().toUtf8()
                           + "\n");
            }
        }
    }
    if (result.createGitignore) {
        const QString path =
            QDir(result.directory).filePath(QStringLiteral(".gitignore"));
        if (!QFileInfo::exists(path)) {
            QFile file(path);
            if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
                file.write("build/\n*.o\n*.obj\n");
            }
        }
    }

    pendingInitTarget_ = result.directory;
    git_->setWorkingDirectory(result.directory);
    QStringList initArgs{QStringLiteral("init")};
    if (!result.branch.isEmpty()) {
        initArgs << QStringLiteral("-b") << result.branch;
    }
    git_->run(initArgs, QStringLiteral("git init"));
    if (result.initialCommit) {
        git_->run({QStringLiteral("add"), QStringLiteral("-A")},
                  QStringLiteral("git add -A"));
        git_->run({QStringLiteral("commit"), QStringLiteral("--allow-empty"),
                   QStringLiteral("-m"), QStringLiteral("Initial commit")},
                  QStringLiteral("git commit"));
    }
    if (gitCreateRepositoryButton_ != nullptr) {
        gitCreateRepositoryButton_->setEnabled(false);
    }
}

void MainWindow::onLintTimerTimeout()
{
    auto* ed = pendingLintEditor_;
    if (!ed) return;
    pendingLintEditor_ = nullptr;
    if (!lsp_->isRunning()) return;
    // Untitled buffers use a virtual path (see onNewFile), so they are
    // linted too. changeDocument auto-opens on the first send.
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
        return;
    }
    lsp_->changeDocument(lintPath, ed->toPlainText());
    // The buffer just changed on the server side — refresh the outline in
    // the same round trip (cheap; clangd reuses the parsed AST).
    requestOutline();
}

void MainWindow::scheduleLint(CodeEditor* editor)
{
    pendingLintEditor_ = editor;
    lintDebounceTimer_->start();
}

bool MainWindow::usesLanguageServer(const QString& path) const
{
    // Ask the loaded plugins, not an extension table compiled into the IDE:
    // a Rust/Go/Zig/Python file gets an LSP session exactly when its plugin
    // registered a LanguageServerProvider for it.
    if (pluginManager_ == nullptr
        || pluginManager_->languageServerFor(path) == nullptr) {
        return false;
    }
    // The server speaks for the open project: its rootUri and compilation
    // database are the project's. A file outside that root would be analysed
    // with another project's flags — and a tab left over from the previous
    // project would be pulled back into the new session (G11). With no
    // project open the server serves any file, as before.
    const QString root = projectRootDirectory();
    if (root.isEmpty()) {
        return true;
    }
    return LightCpp::App::CompileDatabaseWatch::documentsOutsideProject(
               QSet<QString>{path}, root).isEmpty();
}

QString MainWindow::languageIdForFile(const QString& path) const
{
    if (pluginManager_ != nullptr) {
        if (LightCpp::Plugin::LanguageServerProvider* server =
                pluginManager_->languageServerFor(path)) {
            return server->languageId();
        }
    }
    return QStringLiteral("plaintext");
}

// ---------------------------------------------------------------------------
// Single-file build & run
// ---------------------------------------------------------------------------
MainWindow::BuildTarget MainWindow::resolveBuildTarget(CodeEditor* editor) const
{
    BuildTarget target;
    if (editor == nullptr) {
        return target;
    }
    if (!editor->filePath().isEmpty()) {
        target.srcPath = editor->filePath();
    } else {
        // An unsaved buffer still has to exist on disk for the compiler, so
        // it is built from a temp copy. The stem comes from the tab title
        // (minus the modification dot) so repeat builds overwrite each other
        // instead of littering one file per keystroke-free retry.
        const int idx = tabWidget_->indexOf(editor);
        QString stem = idx >= 0
                ? QFileInfo(tabWidget_->tabText(idx)).completeBaseName()
                : QStringLiteral("Untitled");
        stem.remove(QStringLiteral(" \u25CF"));
        if (stem.isEmpty()) {
            stem = QStringLiteral("Untitled");
        }
        target.tempSource = true;
        target.srcPath =
            QDir(QDir(QDir::tempPath())
                     .filePath(QStringLiteral("lightcpp-compile")))
                .filePath(stem + QStringLiteral(".cpp"));
    }
    // The binary sits next to its source unless build.singleFileOutputDirectory
    // names another folder. Build and Run both call this function, so Run looks
    // exactly where the last build wrote without having to remember anything.
#ifdef Q_OS_WIN
    const QString executableSuffix = QStringLiteral(".exe");
#else
    const QString executableSuffix;
#endif
    const QString sourceDir = QFileInfo(target.srcPath).absolutePath();
    QString outputDir = sourceDir;
    if (!singleFileOutputDir_.isEmpty()) {
        // A relative setting is relative to the source file's folder, not to
        // the IDE's working directory.
        outputDir = QDir::isAbsolutePath(singleFileOutputDir_)
                        ? singleFileOutputDir_
                        : QDir(sourceDir).filePath(singleFileOutputDir_);
        outputDir = QDir::cleanPath(outputDir);
    }
    target.exePath = QDir(outputDir)
                         .filePath(QFileInfo(target.srcPath).completeBaseName()
                                   + executableSuffix);
    return target;
}

QString MainWindow::systemConsoleCharset()
{
    static const QString charset = [] {
        // What a fresh console window decodes the program's narrow bytes
        // as: cmd — and so ConsolePauser and the standalone terminals —
        // starts at the OEM default code page (936, GBK, on zh-CN Windows).
#ifdef Q_OS_WIN
        UINT codePage = GetOEMCP();
        if (codePage == 0) {
            codePage = GetACP();
        }
        switch (codePage) {
        case 65001: return QStringLiteral("UTF-8");
        case 936:   return QStringLiteral("GBK");
        case 950:   return QStringLiteral("BIG5");
        case 932:   return QStringLiteral("SHIFT_JIS");
        case 949:   return QStringLiteral("UHC");
        default:    return QStringLiteral("CP%1").arg(codePage);
        }
#else
        // POSIX terminals use the user's locale; UTF-8 is the portable
        // default for the compiler's execution character set.
        return QStringLiteral("UTF-8");
#endif
    }();
    return charset;
}

QString MainWindow::requiredExecCharset() const
{
    // Captured Program Output decodes each line (UTF-8 vs local code page
    // probe), so any encoding displays — keep the compiler's default. Every
    // console-backed mode (Console Pauser, the terminals) shows the bytes
    // in a real console window, which expects the system's default code
    // page: the narrow string literals must be compiled for it.
    if (programOutputMode_ == QLatin1String("program")) {
        return {};
    }
    return systemConsoleCharset();
}

void MainWindow::onCompileCurrentFile()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No active file to compile."));
        runAfterBuild_ = false;
        return;
    }
    const BuildTarget target = resolveBuildTarget(ed);
    const QString& srcPath = target.srcPath;

    // The compiler needs real bytes on disk. For an unsaved Untitled buffer
    // write a temp .cpp file; for a saved file just flush the buffer to
    // its path so the compiler reads the latest content.
    if (target.tempSource) {
        QDir().mkpath(QFileInfo(srcPath).absolutePath());
        if (std::optional<QByteArray> payload = encodedSavePayload(ed);
            payload.has_value()) {
            if (const std::optional<LightCpp::Text::WriteFileError> error =
                    LightCpp::Text::writeFileAtomically(srcPath, *payload)) {
                outputPanel_->showChannel(OutputPanel::ChannelBuild);
                outputPanel_->appendBuildOutput(
                    tr("Cannot write temp file %1: %2")
                        .arg(srcPath,
                             QString::fromUtf8(
                                 LightCpp::Text::toString(*error))));
                runAfterBuild_ = false;
                return;
            }
        } else {
            runAfterBuild_ = false;
            return;  // encoding error already reported by the helper
        }
    } else if (ed->isModified()) {
        // Go through the shared save path rather than writing here. Besides
        // the atomic write, it records selfWriteMs_ — without that timestamp
        // the file watcher saw this write as an external change and reloaded
        // the buffer, so every F7 cleared the undo history and dropped
        // whatever had been typed since.
        if (!saveEditorToDisk(ed)) {
            // saveEditorToDisk() already explained the reason in the channel.
            outputPanel_->showChannel(OutputPanel::ChannelBuild);
            outputPanel_->appendBuildOutput(
                tr("Build aborted: %1 could not be saved.").arg(srcPath));
            runAfterBuild_ = false;
            return;
        }
    }

    // Pick the compiler from the active kit (the toolbar's Kit drop-down).
    // Headers compile as C++ by default. Without any kit the built-in MSYS2
    // GCC applies, exactly as before kits existed.
    const QString suf = QFileInfo(srcPath).suffix().toLower();
    const bool isC = (suf == "c");
    const QString outExe = target.exePath;
    const std::optional<LightCpp::Settings::Kit> kit = activeKit();

    QString compilerExe;
    QStringList args;
    QStringList linkFlags;  // appended after the source, for GNU-style
    QStringList toolDirs;   // prepended to the child's PATH
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();

    if (kit.has_value() && isMsvcKit(*kit)) {
        ensureMsvcToolchainDetected();
        if (!msvcToolchain_.isValid()) {
            outputPanel_->showChannel(OutputPanel::ChannelBuild);
            outputPanel_->appendBuildOutput(
                tr("No MSVC toolchain available: %1").arg(msvcToolchain_.problem));
            runAfterBuild_ = false;
            return;
        }
        compilerExe = kit->cppCompiler;
        toolDirs << msvcToolchain_.binDir;

        // cl always emits a .obj and there is no flag that suppresses it, so it
        // is sent to temp rather than left in the user's source tree. The .exe
        // must still land next to the source — "Run" looks there.
        const QString objDir = QDir(QDir::tempPath())
                                   .filePath(QStringLiteral("lightcpp-compile/msvc"));
        QDir().mkpath(objDir);
        const QString objPath = QDir(objDir).filePath(
            QFileInfo(srcPath).completeBaseName() + QStringLiteral(".obj"));

        // /nologo /W4 /EHsc are the usual notice-level settings; /MT links the
        // C runtime statically so the exe runs on its own, playing the same
        // role as -static-libgcc -static-libstdc++ on the MinGW side. No /std:
        // — the compiler's own default is what gets run.
        args = {QStringLiteral("/nologo"), QStringLiteral("/W4"),
                QStringLiteral("/EHsc"), QStringLiteral("/MT")};
        if (!isC) {
            // cl infers the language from the extension, so a .h would compile
            // as C. /TP forces C++, matching what the GCC path does by picking
            // g++ for headers.
            args << QStringLiteral("/TP");
        }
        // The kit's own Debug/Release definitions when it has any, else the
        // built-in table: Debug is /Od /Zi (/Zi gives cdb its PDB — without
        // it MSVC debugging starts but hits nothing), Release adds /O2
        // /DNDEBUG.
        bool kitDefinesConfig = false;
        for (const LightCpp::Settings::KitBuildConfiguration& config :
             kit->buildConfigurations) {
            if (config.name == currentBuildConfigurationName()) {
                kitDefinesConfig = true;
                break;
            }
        }
        if (kitDefinesConfig) {
            args += settings_
                        ->effectiveBuildConfig(*kit, currentBuildConfigurationName())
                        .compileFlags;
        } else {
            args += LightCpp::Project::flagsFor(buildConfiguration(),
                                                LightCpp::Project::CompilerFamily::Msvc);
        }
        // The kit's global flags come last, so they can override the base.
        args += kit->compileFlags;
        args << (QStringLiteral("/Fe") + QDir::toNativeSeparators(outExe))
             << (QStringLiteral("/Fo") + QDir::toNativeSeparators(objPath))
             << QDir::toNativeSeparators(srcPath);

        // cl.exe already emits narrow literals in the system ANSI code page
        // — exactly what a console expects — so no flag is needed; record
        // the charset so the run-mode rebuild check knows this binary
        // matches every run mode.
        lastBuildExecCharset_ = systemConsoleCharset();

        // Exactly what vcvarsall.bat would otherwise have computed. Set rather
        // than appended so a stale environment inherited from a VS dev prompt
        // cannot point the compiler at a different toolset.
        env.insert(QStringLiteral("INCLUDE"),
                   msvcToolchain_.includeDirs.join(QLatin1Char(';')));
        env.insert(QStringLiteral("LIB"),
                   msvcToolchain_.libDirs.join(QLatin1Char(';')));
    } else {
        // GNU-style: the kit's compilers, or the built-in MSYS2 GCC when no
        // kit is selected. The binary dir travels with the compiler: the
        // runtime DLLs it (and its output) need live next to it.
        const QString cppOnPath =
            QStandardPaths::findExecutable(QStringLiteral("g++"));
        const QString cOnPath =
            QStandardPaths::findExecutable(QStringLiteral("gcc"));
        const QString cppCompiler =
            kit.has_value() && !kit->cppCompiler.isEmpty()
                ? kit->cppCompiler
                : (cppOnPath.isEmpty() ? QStringLiteral("g++") : cppOnPath);
        const QString cCompiler =
            kit.has_value() && !kit->cCompiler.isEmpty()
                ? kit->cCompiler
                : (cOnPath.isEmpty() ? QStringLiteral("gcc") : cOnPath);
        compilerExe = isC ? cCompiler : cppCompiler;
        // Only add a directory when the compiler was resolved to a path.
        // QFileInfo("g++").absolutePath() is the current directory; adding
        // that for an unresolved bare command silently changes PATH semantics.
        if (QFileInfo(compilerExe).isAbsolute()
            || compilerExe.contains(QLatin1Char('/'))
            || compilerExe.contains(QLatin1Char('\\'))) {
            toolDirs << QFileInfo(compilerExe).absolutePath();
        }

        if (kit.has_value()) {
            // Compile flags and the C++ standard from the kit: the named
            // build configuration on top of the kit's own flags.
            const LightCpp::Settings::EffectiveBuildConfig effective =
                settings_->effectiveBuildConfig(*kit,
                                                currentBuildConfigurationName());
            args = effective.compileFlags;
            if (!effective.cppStandard.isEmpty()) {
                args << (QStringLiteral("-std=") + effective.cppStandard);
            }
            linkFlags = effective.linkFlags;
        } else {
            // -g for Debug, -O2 -DNDEBUG for Release; both are in the same
            // place the project builds read their flags from.
            args = {QStringLiteral("-Wall"), QStringLiteral("-Wextra")};
            args += LightCpp::Project::flagsFor(buildConfiguration(),
                                                LightCpp::Project::CompilerFamily::Gnu);
        }
        // Console-backed run modes show the program's bytes in a real
        // console, which speaks the system's default code page — not
        // MinGW's UTF-8 default. Compile the narrow string literals for
        // that charset; captured Program Output keeps the compiler default
        // (its decoder probes each line instead).
        //
        // clang (clang++/clang) only implements -fexec-charset for UTF-8 and
        // rejects any other value outright ("invalid value 'GBK'"), so the
        // flag is a GCC-only knob: skip it for the clang family and record
        // the charset the binary actually got. Claiming the required charset
        // in lastBuildExecCharset_ (instead of the real UTF-8) is deliberate:
        // a rebuild could not honour it either, and recording a mismatch
        // would make every console-backed run ask for a futile rebuild.
        const bool clangFamily = QFileInfo(compilerExe).fileName()
                                     .contains(QStringLiteral("clang"),
                                               Qt::CaseInsensitive);
        const QString execCharset = requiredExecCharset();
        lastBuildExecCharset_ = execCharset;
        if (!execCharset.isEmpty()) {
            if (clangFamily) {
                outputPanel_->appendBuildOutput(
                    tr("Note: clang has no -fexec-charset support for %1; "
                       "string literals stay UTF-8 (console output of "
                       "non-ASCII text may be garbled).")
                        .arg(execCharset));
            } else {
                args << (QStringLiteral("-fexec-charset=") + execCharset);
            }
        }
        args << srcPath << QStringLiteral("-o") << outExe;
        if (!linkFlags.isEmpty()) {
            args += linkFlags;
        }
    }

    // Lazily create the QProcess once and wire its handlers.
    if (compiler_ == nullptr) {
        compiler_ = new QProcess(this);
        compiler_->setProcessChannelMode(QProcess::MergedChannels);
        connect(compiler_, &QProcess::readyReadStandardOutput, this, [this] {
            if (compiler_ == nullptr) return;
            const QByteArray b = compiler_->readAllStandardOutput();
            // Probed decoding: MSVC speaks the local code page, MinGW UTF-8.
            const QString text = buildDecoder_.decode(b);
            if (!text.isEmpty()) {
                outputPanel_->appendBuildOutput(text);
                // A chunk can carry several log lines (and half of the next
                // one) — the splitter keeps the remainder for the next call.
                consumeCompilerLines(text, compilerLineTail_);
            }
        });
        connect(compiler_,
                QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus status) {
            const int rc = (status == QProcess::NormalExit) ? code : -1;
            const QString tail = buildDecoder_.flush();
            if (!tail.isEmpty()) {
                outputPanel_->appendBuildOutput(tail);
            }
            consumeCompilerLines(tail, compilerLineTail_);
            if (!compilerLineTail_.isEmpty()) {
                processCompilerLogLine(compilerLineTail_);
                compilerLineTail_.clear();
            }
            outputPanel_->appendBuildOutput(
                rc == 0 ? tr("--- Build succeeded (exit 0) ---")
                        : tr("--- Build failed (exit %1) ---").arg(rc));
            emitPluginEvent(
                QStringLiteral("build.finished"),
                QJsonObject{{QStringLiteral("success"), rc == 0},
                            {QStringLiteral("exitCode"), rc},
                            {QStringLiteral("executable"), lastBuildExe_}});
            // Failed compiles jump the panel to the parsed problem list.
            if (rc != 0 && !compilerProblems_.isEmpty()) {
                outputPanel_->showChannel(OutputPanel::ChannelProblemsCompiler);
            }
            updateRunActionStates();
            // "Compile & Run" only continues on a successful build.
            const bool runNow = runAfterBuild_;
            runAfterBuild_ = false;
            if (runNow) {
                if (rc == 0) {
                    startProgram(lastBuildExe_, QFileInfo(lastBuildExe_).absolutePath());
                } else {
                    outputPanel_->appendBuildOutput(
                        tr("Build failed — nothing was run."));
                }
            }
        });
        connect(compiler_, &QProcess::errorOccurred, this,
                [this](QProcess::ProcessError e) {
            if (e != QProcess::FailedToStart) return;
            // "Which compiler?" — the one that was asked for, or the shape
            // of the name that would have been used had one been found.
            const QString attempted =
                lastCompilerPath_.isEmpty()
                    ? tr("a compiler on PATH (gcc, g++, clang or clang++)")
                    : lastCompilerPath_;
            outputPanel_->appendBuildOutput(
                tr("Compiler failed to start. Check that %1 exists.")
                    .arg(attempted));
            runAfterBuild_ = false;
            updateRunActionStates();
        });
    }

    if (compiler_->state() != QProcess::NotRunning) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("A build is already running."));
        runAfterBuild_ = false;
        return;
    }

    // The configured output folder may not exist yet. Create it before the
    // compiler writes there, and tell the user when that fails.
    const QString outDir = QFileInfo(outExe).absolutePath();
    if (!outDir.isEmpty() && !QDir().mkpath(outDir)) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(
            tr("Cannot create output folder: %1").arg(outDir));
        runAfterBuild_ = false;
        updateRunActionStates();
        return;
    }

    // Each toolchain needs its own bin directory on the child's PATH: the
    // MinGW compilers and the binaries they produce both need the UCRT64
    // runtime DLLs, and cl.exe needs its own alongside it.
    if (!toolDirs.isEmpty()) {
        env.insert(QStringLiteral("PATH"),
                   toolDirs.join(QDir::listSeparator()) + QDir::listSeparator()
                       + env.value(QStringLiteral("PATH")));
    }
    compiler_->setProcessEnvironment(env);
    compiler_->setWorkingDirectory(QFileInfo(srcPath).absolutePath());
    // Compiler log lines may carry paths relative to this directory.
    currentBuildWorkingDir_ = QFileInfo(srcPath).absolutePath();

    // A fresh build starts from an empty problem list; the editors' compiler
    // markers go with it (LSP squiggles are restored from diagnosticsByFile_).
    clearCompilerProblems();
    compilerLineTail_.clear();

    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    // Name the toolset as well as the compiler: with more than one MSVC
    // installed, cl.exe alone does not say which one produced these errors.
    QString compilerBanner = QFileInfo(compilerExe).fileName();
    if (activeKitIsMsvc()) {
        compilerBanner += QStringLiteral(" [%1]").arg(msvcToolchain_.label);
    }
    outputPanel_->appendBuildOutput(
        tr("--- Compiling: %1 %2 ---")
            .arg(compilerBanner, args.join(QStringLiteral(" "))));
    lastBuildExe_ = outExe;
    lastSingleBuildMs_ = QDateTime::currentMSecsSinceEpoch();
    lastCompilerPath_ = compilerExe;
    compiler_->start(compilerExe, args);
    updateRunActionStates();
}

void MainWindow::onCompileAndRun()
{
    // While a debug session is paused, F5 means "continue" — the same
    // convention Visual Studio and other IDEs use.
    if (debugger_ != nullptr && debugger_->isRunning()) {
        debugger_->cont();
        return;
    }
    // The run step happens in the compiler's finished handler.
    runAfterBuild_ = true;
    onCompileCurrentFile();
}

void MainWindow::onRunCurrentFile()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        outputPanel_->showChannel(OutputPanel::ChannelProgram);
        outputPanel_->appendProgramOutput(tr("No active file to run."));
        return;
    }
    const BuildTarget target = resolveBuildTarget(ed);
    const QString exePath = target.exePath;
    outputPanel_->showChannel(OutputPanel::ChannelProgram);

    if (!QFileInfo::exists(exePath)) {
        // Nothing has been built yet — offer to build it instead of just
        // failing, which is what the user almost certainly wants.
        const QString label = target.tempSource
                ? tabWidget_->tabText(tabWidget_->indexOf(ed))
                : QFileInfo(exePath).fileName();
        outputPanel_->appendProgramOutput(
            tr("Nothing to run yet: %1 has not been compiled.").arg(exePath));
        const auto reply = QMessageBox::question(
            this, tr("Not Compiled"),
            tr("\"%1\" has not been compiled yet.\n\nCompile and run it now?")
                .arg(label),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (reply == QMessageBox::Yes) {
            onCompileAndRun();
        } else {
            outputPanel_->appendProgramOutput(
                tr("Hint: Tools > Compile & Run (F5) builds it first."));
        }
        return;
    }

    // The binary exists, but it may predate the current text. Running a stale
    // build is almost never what was meant, so ask instead of just noting it.
    const QFileInfo exeInfo(exePath);
    bool stale = ed->isModified();
    if (!stale && !target.tempSource) {
        stale = QFileInfo(target.srcPath).lastModified() > exeInfo.lastModified();
    }
    if (stale) {
        const auto reply = QMessageBox::question(
            this, tr("Source Changed"),
            tr("\"%1\" was built before the source was last changed.\n\n"
               "Rebuild it now?")
                .arg(exeInfo.fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (reply == QMessageBox::Yes) {
            onCompileAndRun();
            return;
        }
        outputPanel_->appendProgramOutput(
            tr("Running the existing %1 without rebuilding.")
                .arg(exeInfo.fileName()));
    }
    // A binary built while another run mode was selected may speak the
    // wrong encoding: console-backed modes must show the system code page,
    // so rebuild instead of printing mojibake into the console.
    const QString requiredCharset = requiredExecCharset();
    if (!requiredCharset.isEmpty()
        && lastBuildExecCharset_ != requiredCharset) {
        outputPanel_->appendProgramOutput(
            tr("Run output encoding changed — rebuilding with %1 string "
               "literals for the console.")
                .arg(requiredCharset));
        onCompileAndRun();
        return;
    }
    startProgram(exePath, QFileInfo(target.srcPath).absolutePath());
}

void MainWindow::onStopProgram()
{
    const bool programRunning = runner_ != nullptr
        && runner_->state() != QProcess::NotRunning;
    const bool terminalRunning = terminalRunner_ != nullptr
        && terminalRunner_->state() != QProcess::NotRunning;
    if (!programRunning && !terminalRunning) {
        return;
    }
    if (programRunning) {
        outputPanel_->showChannel(OutputPanel::ChannelProgram);
        outputPanel_->appendProgramOutput(tr("--- Stopping program ---"));
        // What the program started is not the program: kill() ends the one
        // process the runner owns, while a helper it spawned keeps running
        // and, if that helper is writing the same .exe, holds it against the
        // next build (R2-19).
        const QStringList stayed = LightCpp::App::stopProcessTree(
            LightCpp::App::snapshotProcesses(),
            static_cast<unsigned long>(runner_->processId()));
        if (!stayed.isEmpty()) {
            outputPanel_->appendProgramOutput(
                tr("Still running after the stop request: %1 — it may keep "
                   "the executable locked.")
                    .arg(stayed.join(QStringLiteral(", "))));
        }
        runner_->kill();
    }
    if (terminalRunning) {
        // Show the terminal page before reporting, or the stop message lands
        // in a channel nobody is looking at. terminalChannel_ is filled in
        // when the embedded session opens its channel; -1 means no session
        // ever opened one, in which case there is nothing to switch to.
        if (terminalChannel_ >= 0) {
            outputPanel_->showChannel(
                static_cast<OutputPanel::Channel>(terminalChannel_));
        }
        outputPanel_->appendTerminalOutput(tr("--- Stopping terminal ---\n"));
        // The order matters, and so does who gets killed: the shell started
        // the program, and terminating the shell does not touch it. Stopping
        // the tree first is what makes "stopped" true.
        stopTerminalProgram();
        terminalRunner_->kill();
    }
}

QProcess* MainWindow::ensureProgramRunner()
{
    if (runner_ == nullptr) {
        runner_ = new QProcess(this);
        runner_->setProcessChannelMode(QProcess::MergedChannels);
        connect(runner_, &QProcess::readyReadStandardOutput, this, [this] {
            if (runner_ == nullptr) return;
            // Probed decoding: an MSVC-built program speaks the local code
            // page, an MSYS2/MinGW-built one speaks UTF-8.
            const QString text = runDecoder_.decode(
                runner_->readAllStandardOutput());
            if (!text.isEmpty()) {
                outputPanel_->appendProgramOutput(text);
            }
        });
        // The program's stdin stays open while it runs: the input field in
        // the Program Output channel feeds it, so scanf()/getline() work.
        // Embedded terminal modes share this runner — the field drives the
        // shell the same way, so it enables for every captured run.
        connect(runner_, &QProcess::started, this, [this] {
            outputPanel_->setProgramInputEnabled(true);
        });
        connect(runner_, &QProcess::errorOccurred, this,
                [this](QProcess::ProcessError e) {
            if (runner_ == nullptr) return;
            if (e == QProcess::FailedToStart) {
                outputPanel_->appendProgramOutput(
                    tr("Failed to start the program. It probably needs the "
                       "MSYS2 runtime DLLs next to it (or on PATH)."));
                outputPanel_->setProgramInputEnabled(false);
            }
            updateRunActionStates();
        });
        connect(runner_,
                QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus status) {
            const QString tail = runDecoder_.flush();
            if (!tail.isEmpty()) {
                outputPanel_->appendProgramOutput(tail);
            }
            outputPanel_->appendProgramOutput(
                status == QProcess::NormalExit
                    ? tr("--- Program exited with code %1 ---").arg(code)
                    : tr("--- Program was killed ---"));
            emitPluginEvent(
                QStringLiteral("run.finished"),
                QJsonObject{
                    {QStringLiteral("exitCode"), code},
                    {QStringLiteral("crashed"),
                     status != QProcess::NormalExit}});
            outputPanel_->setProgramInputEnabled(false);
            updateRunActionStates();
        });
    }
    return runner_;
}

QProcess* MainWindow::ensureTerminalRunner()
{
    if (terminalRunner_ == nullptr) {
        terminalRunner_ = new QProcess(this);
        terminalRunner_->setProcessChannelMode(QProcess::MergedChannels);
        connect(terminalRunner_, &QProcess::readyReadStandardOutput, this,
                [this] {
            if (terminalRunner_ == nullptr) return;
            // Streaming decode, not a raw fromLocal8Bit per chunk (R2-41):
            // the probe decides UTF-8 vs local code page per line, and the
            // bytes at the seam are held back when they are the front of a
            // character — the panel otherwise decoded half a character as
            // itself and printed the replacement glyph. What a shell does
            // NOT wait for is a newline: a prompt has none for minutes, so
            // an unterminated tail goes out with this chunk.
            const QString text = terminalStreamDecoder_.decode(
                terminalRunner_->readAllStandardOutput());
            if (!text.isEmpty()) {
                outputPanel_->appendTerminalOutput(text);
            }
        });
        connect(terminalRunner_, &QProcess::started, this, [this] {
            outputPanel_->setTerminalInputEnabled(true);
        });
        connect(terminalRunner_, &QProcess::errorOccurred, this,
                [this](QProcess::ProcessError e) {
            if (terminalRunner_ == nullptr) return;
            if (e == QProcess::FailedToStart) {
                outputPanel_->appendTerminalOutput(
                    tr("Failed to start the terminal.\n"));
                outputPanel_->setTerminalInputEnabled(false);
            }
            updateRunActionStates();
        });
        connect(terminalRunner_,
                QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus status) {
            // Whatever the seam was still holding — a character whose
            // continuation never arrived, which is what a program killed
            // mid-character leaves behind.
            const QString tail = terminalStreamDecoder_.flush();
            if (!tail.isEmpty()) {
                outputPanel_->appendTerminalOutput(tail);
            }
            outputPanel_->appendTerminalOutput(
                status == QProcess::NormalExit
                    ? tr("--- Terminal exited with code %1 ---\n").arg(code)
                    : tr("--- Terminal was killed ---\n"));
            outputPanel_->setTerminalInputEnabled(false);
            updateRunActionStates();
        });
    }
    return terminalRunner_;
}

void MainWindow::startProgram(const QString& exePath, const QString& workDir,
                              const QStringList& arguments,
                              const QStringList& environment)
{
    if (exePath.isEmpty() || !QFileInfo::exists(exePath)) {
        outputPanel_->appendProgramOutput(
            tr("Cannot run: %1 does not exist.").arg(exePath));
        return;
    }
    // The settings decide where the program runs: captured in the IDE, in
    // its own console via ConsolePauser.exe, or inside a terminal from the
    // editable list (embedded: captured, non-embedded: its own console).
    if (programOutputMode_ == QLatin1String("consolePauser")) {
        startWithConsolePauser(exePath, workDir, arguments, environment);
        return;
    }
    if (programOutputMode_ != QLatin1String("program")) {
        startInTerminal(exePath, workDir, arguments, environment);
        return;
    }
    QProcess* runner = ensureProgramRunner();

    if (runner->state() != QProcess::NotRunning) {
        outputPanel_->showChannel(OutputPanel::ChannelProgram);
        outputPanel_->appendProgramOutput(tr("A program is already running."));
        return;
    }

    // The binary links against the toolchain's runtime DLLs (libstdc++-6,
    // libgcc_s, libwinpthread), so its bin directory must be on PATH — the
    // active kit's compiler directory when there is one.
    QString runtimeBinDir = ToolchainPaths::mingwBin();
    if (const auto kit = activeKit(); kit.has_value() && !isMsvcKit(*kit)) {
        const QString dir = QFileInfo(kit->cppCompiler).absolutePath();
        if (!dir.isEmpty()) {
            runtimeBinDir = dir;
        }
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    prependToPath(env, runtimeBinDir);
    for (const QString& entry : environment) {
        const qsizetype equals = entry.indexOf(QLatin1Char('='));
        if (equals > 0) {
            env.insert(entry.left(equals), entry.mid(equals + 1));
        }
    }
    runner_->setProcessEnvironment(env);
    runner_->setWorkingDirectory(workDir);

    outputPanel_->showChannel(OutputPanel::ChannelProgram);
    outputPanel_->appendProgramOutput(
        tr("--- Running: %1 ---").arg(QFileInfo(exePath).absoluteFilePath()));
    runner_->start(exePath, arguments);
    updateRunActionStates();
}
void MainWindow::startTerminalProgramWatch(const QString& exePath)
{
    terminalProgramImage_ = QFileInfo(exePath).fileName().toLower();
    terminalProgramPid_ = 0;
    // Assume alive during the grace window so the run actions do not
    // flicker; the first poll corrects this if the program never appears.
    terminalProgramRunning_ = true;
    terminalProgramLaunch_.start();
    if (terminalProgramTimer_ == nullptr) {
        terminalProgramTimer_ = new QTimer(this);
        terminalProgramTimer_->setInterval(300);
        connect(terminalProgramTimer_, &QTimer::timeout,
                this, &MainWindow::pollTerminalProgram);
    }
    terminalProgramTimer_->start();
}

void MainWindow::pollTerminalProgram()
{
    if (terminalProgramTimer_ == nullptr) {
        return;
    }
    if (terminalProgramImage_.isEmpty()) {
        terminalProgramTimer_->stop();
        terminalProgramRunning_ = false;
        updateRunActionStates();
        return;
    }
    const bool shellUp = terminalRunner_ != nullptr
        && terminalRunner_->state() != QProcess::NotRunning;
    const unsigned long shellPid =
        shellUp ? static_cast<unsigned long>(terminalRunner_->processId()) : 0;

    // Which pid is still running this program: the one already pinned, or a
    // fresh look below the shell. The decision lives in ProcessTree because
    // it is the one that was wrong — the shell going away is not the program
    // going away (R2-19).
    const unsigned long found = LightCpp::App::watchedProgramPid(
        LightCpp::App::snapshotProcesses(), terminalProgramPid_, shellPid,
        terminalProgramImage_);
    if (found != 0) {
        terminalProgramPid_ = found;
        terminalProgramRunning_ = true;
        updateRunActionStates();
        return;
    }
    // 0 means "gone" or "not seen yet". Gone — because a pid was pinned and
    // is no longer carrying the image — ends the watch. Not-yet-seen keeps
    // it going through the grace window, where a slow shell may still be
    // resolving the command; after that the run is over.
    const bool wasPinned = terminalProgramPid_ != 0;
    terminalProgramPid_ = 0;
    if (wasPinned || shellPid == 0
        || terminalProgramLaunch_.elapsed() > 2000) {
        terminalProgramRunning_ = false;
        terminalProgramTimer_->stop();
    }
    updateRunActionStates();
}

void MainWindow::stopTerminalProgram()
{
    if (terminalRunner_ == nullptr) {
        return;
    }
    const QStringList stayed = LightCpp::App::stopProcessTree(
        LightCpp::App::snapshotProcesses(),
        static_cast<unsigned long>(terminalRunner_->processId()));
    if (stayed.isEmpty()) {
        return;
    }
    // Silence here would be the original defect with a nicer message: the
    // user is told the terminal stopped, the leftover keeps writing to the
    // .exe, and the next build fails in the linker for no visible reason.
    outputPanel_->appendTerminalOutput(
        tr("Could not stop: %1. It is still running and may keep the "
           "executable locked, so the next build can fail to link it.\n")
            .arg(stayed.join(QStringLiteral(", "))));
}


bool MainWindow::startDetachedInNewConsole(const QString& program,
                                           const QStringList& args,
                                           const QString& workDir,
                                           const QProcessEnvironment& env)
{
    QProcess launcher;
#ifdef Q_OS_WIN
    // `start ""` — the empty quoted token is the window title placeholder;
    // without it start would mistake a quoted program path for the title.
    launcher.setProgram(QStringLiteral("cmd.exe"));
    QStringList cmdArgs{QStringLiteral("/c"), QStringLiteral("start"),
                        QString(), QDir::toNativeSeparators(program)};
    cmdArgs.append(args);
    launcher.setArguments(cmdArgs);
#else
    // POSIX has no cmd.exe or equivalent "new console" wrapper. Launch the
    // selected terminal directly; terminal emulators create their own window.
    launcher.setProgram(program);
    launcher.setArguments(args);
#endif
    launcher.setWorkingDirectory(workDir);
    launcher.setProcessEnvironment(env);
    return launcher.startDetached();
}

void MainWindow::startWithConsolePauser(const QString& exePath,
                                        const QString& workDir,
                                        const QStringList& arguments,
                                        const QStringList& environment)
{
    outputPanel_->showChannel(OutputPanel::ChannelProgram);
#ifndef Q_OS_WIN
    Q_UNUSED(exePath);
    Q_UNUSED(workDir);
    Q_UNUSED(arguments);
    Q_UNUSED(environment);
    outputPanel_->appendProgramOutput(
        tr("Console Pauser is only available on Windows. Select Program Output or a terminal instead."));
    return;
#else
    const QString pauser = resolveConsolePauser(exePath);
    if (pauser.isEmpty()) {
        outputPanel_->appendProgramOutput(
            tr("Console Pauser is selected, but ConsolePauser.exe was not "
               "found next to the program or next to the IDE."));
        return;
    }

    // Same PATH handling as the embedded runner: even in its own console the
    // program still needs its toolchain's runtime DLLs to load.
    QString runtimeBinDir = ToolchainPaths::mingwBin();
    if (const auto kit = activeKit(); kit.has_value() && !isMsvcKit(*kit)) {
        const QString dir = QFileInfo(kit->cppCompiler).absolutePath();
        if (!dir.isEmpty()) {
            runtimeBinDir = dir;
        }
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    prependToPath(env, runtimeBinDir);
    for (const QString& entry : environment) {
        const qsizetype equals = entry.indexOf(QLatin1Char('='));
        if (equals > 0) {
            env.insert(entry.left(equals), entry.mid(equals + 1));
        }
    }

    // ConsolePauser.exe <filename> <parameters> — the program itself comes
    // first, then its arguments. Launched via `cmd /c start`: the console
    // window is always brand new, never the terminal the IDE itself was
    // started from, and the IDE captures nothing. The window stays up after
    // the program exits (that is the pause the tool adds). The environment
    // (PATH with the toolchain's bin directory) travels through cmd into the
    // child.
    QStringList pauserArgs{exePath};
    pauserArgs.append(arguments);
    if (!startDetachedInNewConsole(pauser, pauserArgs, workDir, env)) {
        outputPanel_->appendProgramOutput(
            tr("Failed to start %1.").arg(QDir::toNativeSeparators(pauser)));
        return;
    }
    outputPanel_->appendProgramOutput(
        tr("--- Running in an external console (Console Pauser): %1 ---")
            .arg(QFileInfo(exePath).absoluteFilePath()));
    // Nothing is captured, so there is nothing to stop from the IDE.
    updateRunActionStates();
#endif
}

QString MainWindow::resolveConsolePauser(const QString& exePath) const
{
    const QString name = QStringLiteral("ConsolePauser.exe");
    const QString targetDir = QFileInfo(exePath).absolutePath();
    const QStringList candidates = {
        QDir(targetDir).filePath(name),
        QDir(QCoreApplication::applicationDirPath()).filePath(name),
    };
    QString found;
    for (const QString& candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.isFile() && info.isExecutable()) {
            found = candidate;
            break;
        }
    }
    if (found.isEmpty()) {
        return {};
    }
    // Console Pauser is a helper of the program being run: keep a copy next
    // to it, so the pairing survives the IDE being moved or reinstalled.
    if (QFileInfo(found).absolutePath() != targetDir) {
        const QString dest = QDir(targetDir).filePath(name);
        if (QFile::copy(found, dest)) {
            found = dest;
        }
    }
    return found;
}

void MainWindow::startInTerminal(const QString& exePath, const QString& workDir,
                                 const QStringList& arguments,
                                 const QStringList& environment)
{
    outputPanel_->showChannel(OutputPanel::ChannelProgram);

    // The selected terminal from the editable list. The command template is
    // launched as-is (it starts the shell, e.g. "cmd.exe /k"); the program's
    // absolute path is then fed to it as a line of user input.
    const QStringList tokens = QProcess::splitCommand(runTerminalCommand_);
    if (tokens.isEmpty()) {
        outputPanel_->appendProgramOutput(
            tr("Terminal \"%1\" has no command configured.")
                .arg(runTerminalName_));
        return;
    }
    QString program = QStandardPaths::findExecutable(tokens.first());
    if (program.isEmpty()) {
        program = tokens.first();
    }
    QStringList args = tokens.mid(1);

    // The program needs its toolchain's runtime DLLs wherever it ends up
    // running, so the active kit's compiler directory goes on PATH first.
    QString runtimeBinDir = ToolchainPaths::mingwBin();
    if (const auto kit = activeKit(); kit.has_value() && !isMsvcKit(*kit)) {
        const QString dir = QFileInfo(kit->cppCompiler).absolutePath();
        if (!dir.isEmpty()) {
            runtimeBinDir = dir;
        }
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    prependToPath(env, runtimeBinDir);
    for (const QString& entry : environment) {
        const qsizetype equals = entry.indexOf(QLatin1Char('='));
        if (equals > 0) {
            env.insert(entry.left(equals), entry.mid(equals + 1));
        }
    }

    const QString terminalLabel =
        runTerminalName_.isEmpty() ? program : runTerminalName_;
    if (runTerminalEmbedded_) {
        // Embedded, Windows Terminal style: every session opens its own
        // channel in the output drop-down, named after the selected
        // terminal. The shell's bytes land there raw — no decoding probes,
        // no line reassembly — so an unfinished prompt such as "D:\>" shows
        // up exactly the way a real console prints it, including the one
        // after the program exits.
        const bool shellUp = terminalRunner_ != nullptr
            && terminalRunner_->state() != QProcess::NotRunning;
        // Only a live *program* blocks a run: the shell (cmd /k, pwsh …)
        // intentionally outlives the program, and typing the program path
        // again into the same session is the natural rerun.
        if (shellUp && terminalProgramRunning_) {
            outputPanel_->appendTerminalOutput(
                tr("A program is already running in the terminal.\n"));
            return;
        }
        if (!shellUp) {
            terminalChannel_ = outputPanel_->openTerminalChannel(terminalLabel);
        } else {
            // Reusing the session: keep the previous output visible.
            terminalChannel_ = outputPanel_->openTerminalChannel(terminalLabel, false);
        }
        QProcess* runner = ensureTerminalRunner();
        // A PowerShell-style template ends in -Command/-c, which needs a
        // value; launch without it and use the call operator when typing.
        const QString terminalExecutable =
            QFileInfo(program).fileName().toLower();
        const bool isPowerShell =
            terminalExecutable == QLatin1String("pwsh")
            || terminalExecutable == QLatin1String("pwsh.exe")
            || terminalExecutable == QLatin1String("powershell")
            || terminalExecutable == QLatin1String("powershell.exe");
        bool needsCallOperator = false;
        if (isPowerShell && !args.isEmpty()
            && (args.last().compare(QLatin1String("-Command"),
                                    Qt::CaseInsensitive) == 0
                || args.last().compare(QLatin1String("-c"),
                                       Qt::CaseInsensitive) == 0)) {
            args.removeLast();
            needsCallOperator = true;
        }
        const QString firstInput =
            LightCpp::App::TerminalLaunch::programCommandLine(exePath, needsCallOperator,
                                                              arguments);
        runner->setProcessEnvironment(env);
        runner->setWorkingDirectory(workDir);
        outputPanel_->appendTerminalOutput(
            tr("--- Running in %1: %2 ---\n")
                .arg(terminalLabel, QFileInfo(exePath).absoluteFilePath()));
        startTerminalProgramWatch(exePath);
        if (shellUp) {
            // Session reuse: `started` already fired once, so type the
            // program path directly instead of waiting for the signal.
            runner->write(firstInput.toLocal8Bit() + QByteArray("\r\n"));
        } else {
            // One-shot: once the shell is up, type the program path into it.
            QObject::connect(runner, &QProcess::started, this,
                             [runner, firstInput] {
                                 if (runner->state() == QProcess::Running) {
                                     runner->write(firstInput.toLocal8Bit()
                                                   + QByteArray("\r\n"));
                                 }
                             },
                             static_cast<Qt::ConnectionType>(Qt::AutoConnection
                                                             | Qt::SingleShotConnection));
            runner->start(program, args);
        }
        updateRunActionStates();
        return;
    }

    // Non-embedded: the terminal opens its own console window and owns the
    // program's stdio; the IDE captures nothing. There the program path is
    // passed as a command-line argument (nothing can be typed into it from
    // the IDE), with the call operator for PowerShell-style templates. The
    // `cmd /c start` route keeps the window off the IDE's own terminal.
    QStringList externalArgs = args;
    const QString terminalExecutable = QFileInfo(program).fileName().toLower();
    const bool isPowerShell =
        terminalExecutable == QLatin1String("pwsh")
        || terminalExecutable == QLatin1String("pwsh.exe")
        || terminalExecutable == QLatin1String("powershell")
        || terminalExecutable == QLatin1String("powershell.exe");
    const bool isShellCommand =
        !externalArgs.isEmpty()
        && externalArgs.last().compare(QLatin1String("-c"),
                                       Qt::CaseInsensitive) == 0;
    const bool isPowerShellCommand =
        !externalArgs.isEmpty()
        && externalArgs.last().compare(QLatin1String("-Command"),
                                       Qt::CaseInsensitive) == 0;
    if (isPowerShell && (isPowerShellCommand || isShellCommand)) {
        externalArgs << LightCpp::App::TerminalLaunch::programCommandLine(
            exePath, true, arguments);
    } else if (!isPowerShell && isShellCommand) {
        externalArgs << LightCpp::App::TerminalLaunch::programCommandLine(
            exePath, false, arguments);
    } else {
        externalArgs << exePath;
        externalArgs.append(arguments);
    }
    if (!startDetachedInNewConsole(program, externalArgs, workDir, env)) {
        outputPanel_->appendProgramOutput(
            tr("Failed to start %1.").arg(QDir::toNativeSeparators(program)));
        return;
    }
    outputPanel_->appendProgramOutput(
        tr("--- Running in %1 (external console): %2 ---")
            .arg(terminalLabel, QFileInfo(exePath).absoluteFilePath()));
}

void MainWindow::updateRunActionStates()
{
    const bool building = compiler_ != nullptr
                          && compiler_->state() != QProcess::NotRunning;
    const bool runnerAlive = runner_ != nullptr
                             && runner_->state() != QProcess::NotRunning;
    const bool terminalAlive = terminalRunner_ != nullptr
                               && terminalRunner_->state()
                                      != QProcess::NotRunning;
    // Terminal modes: the shell (cmd /k, pwsh …) intentionally outlives the
    // program it ran, so what blocks a rerun is the program's own lifetime —
    // the pid the Toolhelp32 poll pinned it to, which keeps answering after
    // the shell is gone. Reading the shell instead is how the Run action came
    // back on while the program was still holding the executable (R2-19).
    const bool runningForRerun = runnerAlive || terminalProgramRunning_;
    const bool running = runnerAlive || terminalAlive;
    const bool debugging = debugger_ != nullptr && debugger_->isRunning();
    if (actCompile_)    actCompile_->setEnabled(!building);
    if (actCompileRun_) actCompileRun_->setEnabled(!building && !runningForRerun);
    if (actRun_)        actRun_->setEnabled(!building && !runningForRerun);
    if (actStopRun_)    actStopRun_->setEnabled(running);
    if (actDebugStart_) actDebugStart_->setEnabled(!debugging && !running);
    // Attaching needs nothing built and nothing running from us — that is the
    // whole point of attaching.
    if (actDebugAttach_) actDebugAttach_->setEnabled(!debugging);
    if (actDebugStop_)  actDebugStop_->setEnabled(debugging);
    // Continue means "the target is stopped, let it go"; Pause means the
    // opposite. Offering both at once is how a toolbar lies about state.
    const bool paused = debugging && debugger_->isPaused();
    if (actDebugContinue_) actDebugContinue_->setEnabled(paused);
    if (actDebugPause_)    actDebugPause_->setEnabled(debugging && !paused);
    // Stepping is only legal while the target is stopped. Enabling these on
    // "debugging" alone sent a step command to a target that was running at
    // full speed, which the debugger rejects.
    if (actDebugStepOver_) actDebugStepOver_->setEnabled(paused);
    if (actDebugStepInto_) actDebugStepInto_->setEnabled(paused);
    if (actDebugStepOut_)  actDebugStepOut_->setEnabled(paused);
}

// ---------------------------------------------------------------------------
// Debugging
// ---------------------------------------------------------------------------

void MainWindow::onToggleBreakpoint()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        return;
    }
    const int line = ed->textCursor().blockNumber();
    const QString path = QDir::fromNativeSeparators(ed->lintPath());
    const QString key = LightCpp::App::Debug::lineBreakpointKey(path, line);
    if (key.isEmpty()) {
        // An unsaved buffer has no path a debugger could stop in. The old
        // code built a bare ":<line>" key, which every untitled tab shared.
        statusBar()->showMessage(
            tr("Save the file before setting a breakpoint"), 4000);
        return;
    }
    if (breakpointKeys_.contains(key)) {
        breakpointKeys_.remove(key);
        if (debugger_ != nullptr) {
            debugger_->removeBreakpoint({path, line});
        }
    } else {
        breakpointKeys_.insert(key);
        if (debugger_ != nullptr) {
            debugger_->addBreakpoint({path, line});
        }
    }
    syncBreakpointMarkers();
}

void MainWindow::syncBreakpointMarkers()
{
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (ed == nullptr) {
            continue;
        }
        const QString path = QDir::fromNativeSeparators(ed->lintPath());
        // Skip unsaved buffers: an empty path would make prefix ":" match
        // every other path-less buffer and paint its markers across tabs.
        if (path.isEmpty()) {
            ed->setBreakpointLines({});
            continue;
        }
        const QString prefix = path + QLatin1Char(':');
        QSet<int> lines;
        for (const QString& key : std::as_const(breakpointKeys_)) {
            if (key.startsWith(prefix)) {
                lines.insert(key.mid(prefix.size()).toInt());
            }
        }
        ed->setBreakpointLines(lines);
    }
}

void MainWindow::onStartDebugging()
{
    if (debugger_ == nullptr || debugger_->isRunning()) {
        return;
    }
    // Prefer an explicit target picked from Debug > Select Debug Target,
    // else whichever executable the IDE built most recently: a single-file
    // compile after a project build must debug that file's output, not the
    // project binary from yesterday.
    QString exe = debugTargetOverride_;
    if (!exe.isEmpty() && !QFileInfo::exists(exe)) {
        debugTargetOverride_.clear();
        exe.clear();
    }
    if (exe.isEmpty()) {
        const bool projectHasExe = !lastProjectExe_.isEmpty();
        const bool singleHasExe = !lastBuildExe_.isEmpty();
        if (projectHasExe && singleHasExe) {
            exe = lastSingleBuildMs_ > lastProjectBuildMs_ ? lastBuildExe_
                                                           : lastProjectExe_;
        } else if (projectHasExe) {
            exe = lastProjectExe_;
        } else {
            exe = lastBuildExe_;
        }
    }
    if (exe.isEmpty() || !QFileInfo::exists(exe)) {
        outputPanel_->appendDebugOutput(
            tr("Nothing to debug yet — compile first (F7)."));
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        return;
    }
    const QString debugger = resolveDebuggerPath();
    if (debugger.isEmpty()) {
        outputPanel_->appendDebugOutput(
            tr("No debugger found. Set one in the active kit or install "
               "GDB/LLDB (or cdb / the VS Code C++ extension's vsdbg for "
               "MSVC kits)."));
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        return;
    }
    debugger_->setDebuggerPath(debugger);
    // How to start it is the plugin's answer, not the host's: gdb needs MI
    // mode, cdb needs -lines, lldb needs neither, and that table belongs with
    // whoever claims to support debuggers.
    debugger_->setLaunchArguments(debuggerLaunchArguments(debugger));
    // Which dialect is set from the profile the selected binary belongs to,
    // not from the file name again: identifyDebugger() is the plugin's answer.
    const QString profileId =
        pluginManager_ != nullptr ? pluginManager_->identifyDebugger(debugger)
                                  : QString();
    applyDebuggerProtocol(profileId);
    // After the protocol: a DAP adapter must not inherit gdb's arguments, and
    // the settings block is keyed by the final backend.
    applyDebuggerUserSettings();
    reportSymbolLayer();
    inspector_->setDialect(
        pluginManager_ != nullptr && !profileId.isEmpty()
            ? pluginManager_->debuggerDialectFor(profileId)
            : nullptr);
    if (debugView_ != nullptr) {
        debugView_->clearSession();
        debugView_->setNotice(inspector_->hasDialect()
                                  ? QString()
                                  : tr("This debugger's plugin has no "
                                       "inspection dialect: variables, stack "
                                       "and registers are unavailable."));
    }
    inspector_->setCurrentThread(0);
    inspector_->setCurrentFrame(-1);

    QList<LightCpp::App::DebugBreakpoint> breakpoints;
    breakpoints.reserve(breakpointKeys_.size());
    for (const QString& key : std::as_const(breakpointKeys_)) {
        const qsizetype sep = key.lastIndexOf(QLatin1Char(':'));
        if (sep > 0) {
            breakpoints.append({key.left(sep), key.mid(sep + 1).toInt()});
        }
    }
    debugger_->start(exe, QFileInfo(exe).absolutePath(), breakpoints);
    updateRunActionStates();
}

void MainWindow::showDebugLogWindow()
{
    if (debugLogWindow_ == nullptr) {
        debugLogWindow_ = new LightCpp::App::DebugLogWindow(this);
        // Saving is a window-manager-ish policy, so the window asks and the
        // main window answers: it owns the file dialogs and the status bar.
        connect(debugLogWindow_, &LightCpp::App::DebugLogWindow::saveRequested,
                this, [this] {
                    const QString suggested =
                        QDir(QDir::homePath())
                            .filePath(QStringLiteral("lightcpp-debug.log"));
                    const QString path = QFileDialog::getSaveFileName(
                        this, tr("Save Debug Console"), suggested,
                        tr("Log files (*.log *.txt);;All files (*)"));
                    if (path.isEmpty()) {
                        return;
                    }
                    QFile file(path);
                    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                        outputPanel_->appendDebugOutput(
                            tr("Cannot write %1").arg(QDir::toNativeSeparators(path)));
                        return;
                    }
                    QTextStream out(&file);
                    out << debugLogWindow_->allText() << Qt::endl;
                    // The visible filter is a view choice, not a save choice:
                    // the file gets everything, so a filter typed to find one
                    // line does not silently truncate the log.
                    outputPanel_->appendDebugOutput(
                        tr("Debug console saved to %1")
                            .arg(QDir::toNativeSeparators(path)));
                });
        // Existing lines (a session may already be running) are copied in.
        if (debugger_ != nullptr) {
            debugLogWindow_->appendLog(
                tr("--- Debug console opened; earlier session lines are in the "
                   "Debug output channel ---"));
        }
    }
    debugLogWindow_->show();
    debugLogWindow_->raise();
    debugLogWindow_->activateWindow();
}

void MainWindow::onAttachDebugging()
{
    if (debugger_ == nullptr || debugger_->isRunning()) {
        return;
    }
    const QString path = resolveDebuggerPath();
    if (path.isEmpty()) {
        outputPanel_->appendDebugOutput(
            tr("No debugger found. Set one in the active kit or install "
               "GDB/LLDB (or cdb / the VS Code C++ extension's vsdbg for "
               "MSVC kits)."));
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        return;
    }
    const QString profileId =
        pluginManager_ != nullptr ? pluginManager_->identifyDebugger(path)
                                  : QString();
    if (profileId.isEmpty()) {
        outputPanel_->appendDebugOutput(
            tr("%1 is not a debugger any loaded plugin knows.")
                .arg(QDir::toNativeSeparators(path)));
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        return;
    }

    LightCpp::App::AttachDialog dialog(this);
    // Pre-fill with whatever was last built: attaching to our own program is
    // the common case, and a Core usually sits next to its binary.
    const QString lastExe =
        lastProjectExe_.isEmpty() ? lastBuildExe_ : lastProjectExe_;
    if (!lastExe.isEmpty()) {
        dialog.setExecutable(lastExe);
    }
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    LightCpp::Plugin::DebuggerDialect::AttachRequest request;
    switch (dialog.kind()) {
    case LightCpp::App::AttachDialog::Kind::Process:
        request.kind = LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Process;
        break;
    case LightCpp::App::AttachDialog::Kind::Core:
        request.kind = LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Core;
        break;
    case LightCpp::App::AttachDialog::Kind::Remote:
        request.kind = LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Remote;
        break;
    }
    request.target = dialog.target();
    request.executable = dialog.executable();

    const LightCpp::Plugin::DebugProtocolKind protocolKind =
        pluginManager_ != nullptr
            ? pluginManager_->debuggerProtocolKind(profileId)
            : LightCpp::Plugin::DebugProtocolKind::GdbMi;
    LightCpp::Plugin::DebuggerDialect::AttachPlan plan;
    if (protocolKind != LightCpp::Plugin::DebugProtocolKind::Dap) {
        // A DAP attach has no console command list; asking the dialect for
        // one would always answer "cannot attach".
        plan = pluginManager_->debuggerAttachPlan(profileId, request);
        if (plan.startCommands.isEmpty()) {
            outputPanel_->appendDebugOutput(
                tr("Cannot attach: %1")
                    .arg(plan.reason.isEmpty() ? tr("no plan from the plugin")
                                               : plan.reason));
            outputPanel_->showChannel(OutputPanel::ChannelDebug);
            return;
        }
    }

    debugger_->setDebuggerPath(path);
    debugger_->setLaunchArguments(debuggerLaunchArguments(path));
    applyDebuggerProtocol(profileId);
    // Same settings as a fresh start: attaching to a core is exactly the case
    // where the build machine's source paths differ from this one's.
    applyDebuggerUserSettings();
    reportSymbolLayer();
    inspector_->setDialect(pluginManager_->debuggerDialectFor(profileId));
    inspector_->setCurrentThread(0);
    inspector_->setCurrentFrame(-1);
    if (debugView_ != nullptr) {
        debugView_->clearSession();
    }

    // A core has nothing to resume; a live process should keep running once
    // attached, which is what the user expects after "attach".
    const bool resume = request.kind != LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Core;
    const QString workDir = request.executable.isEmpty()
                                ? QString()
                                : QFileInfo(request.executable).absolutePath();
    const QString exe = request.executable.isEmpty() ? request.target
                                                     : request.executable;
    outputPanel_->appendDebugOutput(
        tr("--- attaching with %1 ---").arg(debugger_->backendName()));
    if (protocolKind == LightCpp::Plugin::DebugProtocolKind::Dap) {
        // DAP spells attach as one JSON request; the console AttachPlan is
        // empty by construction, so it must not be what gates this path.
        QJsonObject arguments;
        if (!request.executable.isEmpty()) {
            arguments.insert(QStringLiteral("program"), request.executable);
        }
        switch (request.kind) {
        case LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Process: {
            bool ok = false;
            const int pid = request.target.toInt(&ok);
            if (ok) {
                arguments.insert(QStringLiteral("processId"), pid);
            } else {
                arguments.insert(QStringLiteral("processId"), request.target);
            }
            break;
        }
        case LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Core:
            arguments.insert(QStringLiteral("coreFile"), request.target);
            break;
        case LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Remote: {
            const qsizetype colon = request.target.lastIndexOf(QLatin1Char(':'));
            if (colon > 0) {
                arguments.insert(QStringLiteral("host"),
                                 request.target.left(colon));
                arguments.insert(QStringLiteral("port"),
                                 request.target.mid(colon + 1).toInt());
            } else {
                arguments.insert(QStringLiteral("host"), request.target);
            }
            break;
        }
        }
        debugger_->startDap(request.executable, workDir, arguments, true, {});
        updateRunActionStates();
        return;
    }
    debugger_->startAttached(exe, workDir, plan.startCommands, resume);
    updateRunActionStates();
}

void MainWindow::onStopDebugging()
{
    if (debugger_ != nullptr) {
        debugger_->stop();
    }
    updateRunActionStates();
}

void MainWindow::onDebuggerStopped()
{
    updateRunActionStates();
    if (debugView_ != nullptr) {
        // The values on screen belong to a process that no longer exists;
        // leaving them there would read as "still paused here".
        debugView_->clearSession();
    }
}

void MainWindow::refreshDebugInspection()
{
    if (inspector_ == nullptr || debugger_ == nullptr
        || !debugger_->isRunning()) {
        return;
    }
    if (!inspector_->hasDialect()) {
        // A debugger plugin without a dialect is still usable — stepping and
        // breakpoints work — it just has nothing to say about the target.
        return;
    }
    // Locals carry the stack in the same answer, so one round trip refreshes
    // two tabs. Registers and threads are asked right after: the inspector
    // serialises them, so each question waits for its own answer instead of
    // interleaving with the previous one.
    inspector_->requestLocals();
}

void MainWindow::onDebugPaused(const QString& file, int line)
{
    outputPanel_->appendDebugOutput(
        file.isEmpty()
            ? tr("Target paused.")
            : tr("Target paused at %1:%2").arg(file).arg(line + 1));
    if (!file.isEmpty() && line >= 0) {
        jumpToLocation(file, line, 0);
    }
    // Pause/step states re-enable the stepping actions implicitly — they are
    // enabled for the whole session and the debugger itself ignores stepping
    // while the target runs.
}

QString MainWindow::resolveDebuggerPath() const
{
    // 1) The active kit's debugger field. An explicit path is the user's
    // decision, so it outranks anything discovered.
    if (const auto kit = activeKit(); kit.has_value()
        && !kit->debugger.isEmpty()) {
        const QFileInfo debuggerInfo(kit->debugger);
        if (debuggerInfo.isFile() && debuggerInfo.isExecutable()) {
            return debuggerInfo.absoluteFilePath();
        }
    }

    // 2) Discovery is the cpp-base plugin's job: which debuggers exist, what
    // they are called, and where to look. The host only supplies the
    // directories it knows about — the kit's bin folder, the clang that is
    // already configured, the IDE's own directory — and lets the plugin pick.
    if (pluginManager_ != nullptr) {
        QStringList directories;
        if (const auto kit = activeKit(); kit.has_value()
            && !kit->cppCompiler.isEmpty()) {
            // MSYS2 / MinGW: gdb.exe lives next to g++.exe.
            directories << QFileInfo(kit->cppCompiler).absolutePath();
        }
        const QString clangdPath = settings_->clangdPath();
        if (!clangdPath.isEmpty()) {
            directories << QFileInfo(clangdPath).absolutePath();
        }
        directories << QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
        // MSVC kits: the Windows SDK debuggers, read from the same KitsRoot10
        // registry value the MSVC toolchain detection uses.
        QSettings kitsRoot(
            QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots"),
            QSettings::NativeFormat);
        const QString kitsDir =
            kitsRoot.value(QStringLiteral("KitsRoot10")).toString();
        if (!kitsDir.isEmpty()) {
            directories << QDir(kitsDir).filePath(QStringLiteral("Debuggers/x64"));
        }
#endif
        if (activeKitIsMsvc()) {
            // cdb and vsdbg both read MSVC symbols; an unrelated GDB would
            // open the binary and report nothing useful. cdb ships with the
            // Windows SDK debuggers and vsdbg with the VS Code extensions, so
            // either one is a valid MSVC debugger on a machine that has only
            // that one installed.
            const QString cdb =
                pluginManager_->resolveDebugger(QStringLiteral("cdb"),
                                                directories);
            return cdb.isEmpty()
                       ? pluginManager_->resolveDebugger(QStringLiteral("vs"),
                                                         directories)
                       : cdb;
        }
        for (const LightCpp::Plugin::DebuggerProfile& profile :
             pluginManager_->debuggerProfiles()) {
            const QString found =
                pluginManager_->resolveDebugger(profile.id, directories);
            if (!found.isEmpty()) {
                return found;
            }
        }
    }

    // No plugin, no debugger: "debug support ships with cpp-base" is only
    // true if disabling that plugin actually removes the capability.
    return QString();
}

QStringList MainWindow::debuggerLaunchArguments(const QString& program) const
{
    if (pluginManager_ == nullptr || program.isEmpty()) {
        return {};
    }
    const QString id = pluginManager_->identifyDebugger(program);
    if (id.isEmpty()) {
        return {};
    }
    for (const LightCpp::Plugin::DebuggerProfile& profile :
         pluginManager_->debuggerProfiles()) {
        if (profile.id.compare(id, Qt::CaseInsensitive) == 0) {
            return profile.launchArguments;
        }
    }
    return {};
}

void MainWindow::applyDebuggerUserSettings()
{
    if (debugger_ == nullptr || settings_ == nullptr) {
        return;
    }
    // preferences() returns a copy; the two calls below both read from it, so
    // keep it in a local rather than making two temporaries.
    const LightCpp::Settings::Preferences prefs = settings_->preferences();
    // Per backend first: the Debugger page's arguments, environment,
    // pretty-printing flag and symbol search paths.
    LightCpp::App::Debug::applyDebuggerSettings(prefs.debugger, *debugger_);
    // Then the global document, which owns what that block does not: source
    // mappings, natvis files, extra symbol files and the display switches.
    debugger_->setSymbolSettings(LightCpp::App::mergeSymbolSettings(
        debugger_->symbolSettings(), prefs.debugSymbols));
}

void MainWindow::reportSymbolLayer()
{
    if (debugger_ == nullptr || outputPanel_ == nullptr) {
        return;
    }
    outputPanel_->appendDebugOutput(
        tr("Symbol layer: %1")
            .arg(LightCpp::Workbench::Debug::describe(
                debugger_->symbolSettings())));
}

void MainWindow::applyDebuggerProtocol(const QString& profileId)
{
    if (debugger_ == nullptr) {
        return;
    }
    const LightCpp::Plugin::DebugProtocolKind kind =
        pluginManager_ != nullptr && !profileId.isEmpty()
            ? pluginManager_->debuggerProtocolKind(profileId)
            : LightCpp::Plugin::DebugProtocolKind::GdbMi;
    debugger_->setProtocolKind(kind);
    debugger_->setDapAdapterId(profileId);
    debugger_->setDapLaunchDefaults(
        pluginManager_ != nullptr && !profileId.isEmpty()
            ? pluginManager_->debuggerLaunchDefaults(profileId)
            : QJsonObject());
    if (kind == LightCpp::Plugin::DebugProtocolKind::Dap) {
        const LightCpp::Plugin::DebugAdapterTransport transport =
            pluginManager_ != nullptr
                ? pluginManager_->debuggerTransport(profileId)
                : LightCpp::Plugin::DebugAdapterTransport::Stdio;
        debugger_->setDapTransport(
            transport == LightCpp::Plugin::DebugAdapterTransport::Tcp
                ? LightCpp::App::DebuggerController::DapTransport::Tcp
                : LightCpp::App::DebuggerController::DapTransport::Stdio);
    }
    debugger_->setProtocolAdapter(
        kind == LightCpp::Plugin::DebugProtocolKind::Dap && pluginManager_ != nullptr
            ? pluginManager_->createDebugProtocolAdapter(profileId)
            : nullptr);
}

void MainWindow::onMsvcDetected(const LightCpp::App::Msvc::Toolchain& toolchain)
{
    // A build may have waited for the answer and applied it already; the
    // queued copy of the same result then must not log or restart anything
    // a second time.
    if (msvcDetectionApplied_) {
        msvcToolchain_ = toolchain;
        return;
    }
    msvcDetectionApplied_ = true;
    msvcToolchain_ = toolchain;

    // Say what was found (or why nothing was): this runs in the background
    // now, so unlike the old inline detect() the outcome would otherwise
    // never reach the user until a build failed.
    // Off Windows the detector can only answer "only on Windows"; reporting
    // that at every start is noise. A valid result is always worth a line.
#if defined(Q_OS_WIN)
    outputPanel_->appendBuildOutput(
        toolchain.isValid()
            ? tr("MSVC toolchain: %1").arg(toolchain.label)
            : tr("No MSVC toolchain: %1").arg(toolchain.problem));
#else
    if (toolchain.isValid()) {
        outputPanel_->appendBuildOutput(
            tr("MSVC toolchain: %1").arg(toolchain.label));
    }
#endif

    // clangd needs the MSVC headers to parse against; when the server is
    // already up, applyToolchainHeaders() restarts it, which is exactly the
    // path a late-arriving toolchain needs.
    applyToolchainHeaders();
}

void MainWindow::applyToolchainHeaders()
{
    // Only MSVC needs saying: the server's own defaults already are the MSYS2
    // GCC headers, which is what both MinGW toolchains compile against.
    LightCpp::App::ToolchainHeaders headers;
    if (activeKitIsMsvc() && msvcToolchain_.isValid()) {
        headers = LightCpp::App::Msvc::clangdHeaders(msvcToolchain_);
    }
    if (headers == toolchainHeaders_) {
        return;  // GCC and Clang both mean "leave the server alone"
    }
    toolchainHeaders_ = headers;

    // The libclang engine parses in-process: give it the same include
    // paths as a compile_flags.txt would carry (-target, -isystem, extra
    // flags). Cheap to keep up to date here — libclang re-reads the args
    // on every request.
    if (libClang_ != nullptr) {
        QStringList args;
        if (!headers.target.isEmpty()) {
            args << QStringLiteral("-target") << headers.target;
        }
        for (const QString& dir : headers.includeDirs) {
            args << QStringLiteral("-isystem") << dir;
        }
        args.append(headers.extraFlags);
        libClang_->setCompilerArgs(args);
    }

    // The server reads its include paths once, when it starts, so one that is
    // already up keeps answering from the old ones until it is restarted.
    // Re-derive the launch first: the flags that carry these headers are the
    // plugin's, and they change together with the headers.
    configureLanguageServer();
    if (!lsp_->isRunning()) {
        return;
    }
    lsp_->stop();
    lsp_->start();
    appendLanguageServerLog(
        headers.isEmpty()
            ? tr("Restarting the language server with its own headers")
            : tr("Restarting the language server for %1").arg(msvcToolchain_.label));
}

// ---------------------------------------------------------------------------
// Code-completion backends
// ---------------------------------------------------------------------------

void MainWindow::requestCompletionFor(CodeEditor* ed, int line, int column,
                                      const QString& triggerChar)
{
    if (ed == nullptr || !clangdCompletionEnabled_) {
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !usesLanguageServer(lintPath)) {
        return;
    }
    // Remember the request so a failure can be retried at the same spot.
    lastCompletion_ = PendingCompletion{ed, lintPath, line, column, triggerChar,
                                        ++completionGeneration_};
    completionAttempts_ = 0;

    if (completionBackend_ == QStringLiteral("libclang")) {
        if (libClang_ == nullptr || !libClang_->isLoaded()) {
            // Never loaded (path missing): fall through to clangd rather
            // than pretending completion is unavailable.
            appendLanguageServerLog(
                tr("libclang unavailable; completion request went to the "
                   "language server"));
        } else {
            deliverLibClangCompletion();
            return;
        }
    }

    // --- language-server backends (clangd / ccls) -------------------------
    if (lsp_ == nullptr) {
        return;
    }
    if (lsp_->isRunning()) {
        requestLspCompletion(ed);
        return;
    }
    // The server is down or still hand-shaking, so there is nothing to ask yet.
    // Do not test isRunning() here and give up: start() is an asynchronous
    // handshake, isRunning() stays false until the initialize response lands,
    // and the request itself would be dropped by the client in the meantime
    // (R2-08 — that is why the first Ctrl+Space after a clangd restart used to
    // do nothing at all). Hand it to the ready edge instead.
    //
    // When the user turned syntax check off, respect that: completion has
    // always required the server to be up, so the request is just dropped.
    if (actSyntaxCheck_ == nullptr || !actSyntaxCheck_->isChecked()) {
        return;
    }
    // A launch without a program means the language server is not installed.
    // Starting it on every keystroke only repeats the same failure into the
    // output channel; configureLanguageServer() already reported it once.
    if (!lsp_->isStarting() && !lsp_->isRunning()) {
        if (!lsp_->launch().isValid()) {
            return;
        }
        lsp_->start();
    }
    const quint64 generation = lastCompletion_.generation;
    const QPointer<CodeEditor> editor(ed);
    lsp_->whenReady([this, editor, generation] {
        // A newer request (the user typed on) or a closed tab makes this one
        // stale: it must not ask on behalf of a popup it no longer owns.
        if (editor.isNull() || generation != lastCompletion_.generation) {
            return;
        }
        if (lsp_->isRunning()) {
            requestLspCompletion(editor.data());
        }
    });
}

void MainWindow::requestLspCompletion(CodeEditor* ed)
{
    if (ed == nullptr || lsp_ == nullptr) {
        return;
    }
    // Push the current text first: the lint didChange is debounced (300ms), so
    // without this the completion request would arrive while the server still
    // has stale content and return nothing (or results for the wrong prefix).
    lsp_->changeDocument(lastCompletion_.lintPath, ed->toPlainText());
    const int reqId = lsp_->requestCompletion(lastCompletion_.lintPath,
                                              lastCompletion_.line,
                                              lastCompletion_.column,
                                              lastCompletion_.triggerChar);
    if (reqId > 0) {
        latestCompletionId_ = reqId;
        pendingCompletions_[reqId] = ed;
    }
}

void MainWindow::deliverLibClangCompletion()
{
    CodeEditor* ed = lastCompletion_.editor.data();
    if (ed == nullptr || libClang_ == nullptr) {
        return;
    }
    // The parse reads every included header, so it goes to the completer's
    // worker thread; completed() routes the answer back to the popup. Running
    // it inline froze the whole IDE whenever the disk was busy.
    libclangToken_ = ++libclangTokenCounter_;
    libClang_->completeAsync({lastCompletion_.lintPath, ed->toPlainText(),
                               lastCompletion_.line, lastCompletion_.column},
                              libclangToken_);
}

void MainWindow::onLibClangCompleted(
    quint64 token, const QList<LightCpp::App::LspCompletionItem>& items,
    const QString& error)
{
    // A later keystroke already asked again: this answer describes text the
    // caret has moved past, so it must not touch the popup.
    if (token != libclangToken_) {
        return;
    }
    CodeEditor* ed = lastCompletion_.editor.data();
    if (ed == nullptr) {
        return;
    }
    if (items.isEmpty() && !error.isEmpty()) {
        appendLanguageServerLog(error);
        if (scheduleCompletionRetry()) {
            return;  // the retry timer will call back into this
        }
    }
    ed->presentPopup(items);
}

bool MainWindow::scheduleCompletionRetry()
{
    if (completionRetryCount_ <= 0
        || completionAttempts_ >= completionRetryCount_) {
        // Out of budget. Say so when the reason we were retrying is still
        // there — a server that never came back up. An empty popup with no
        // explanation is the other half of R2-08.
        if (lsp_ != nullptr && completionBackend_ != QStringLiteral("libclang")
            && lsp_->launch().isValid() && !lsp_->isRunning()
            && !lsp_->isStarting()) {
            statusBar()->showMessage(
                tr("Completion unavailable: the language server is not "
                   "running"),
                5000);
        }
        return false;  // budget spent — let the empty result stand
    }
    ++completionAttempts_;
    // A QPointer, not a raw pointer: if the tab closes within the retry
    // delay a raw pointer would dangle (and never read as nullptr).
    const QPointer<CodeEditor> ed = lastCompletion_.editor.data();
    if (ed == nullptr) {
        return false;
    }
    const quint64 generation = lastCompletion_.generation;
    QTimer::singleShot(400, this, [this, ed, generation] {
        // Superseded (the user typed on and owns a newer request) or the tab is
        // gone: asking now would spend the newer request's budget on a position
        // nobody is looking at.
        if (ed.isNull() || generation != lastCompletion_.generation) {
            return;
        }
        CodeEditor* editor = ed.data();
        if (completionBackend_ == QStringLiteral("libclang")) {
            deliverLibClangCompletion();
            return;
        }
        if (lsp_ == nullptr) {
            return;
        }
        // The toggle may have been switched off during these 400 ms, and the
        // toggle is what decides whether a server runs (R2-23): restarting it
        // now would leave an engine running behind an unchecked menu entry,
        // which is the same lie in the other direction.
        if (actSyntaxCheck_ == nullptr || !actSyntaxCheck_->isChecked()) {
            return;
        }
        // Bring the server back up if it is gone — but leave a process that is
        // already hand-shaking alone, or start() would tear it down and begin
        // again. A launch without a program means the language server is not
        // installed: configureLanguageServer() already reported that once, so
        // do not call start() again on every keystroke and do not claim the
        // server is starting.
        if (!lsp_->isStarting() && lsp_->launch().isValid()) {
            lsp_->start();
        }
        if (lsp_->isRunning()) {
            requestLspCompletion(editor);
            return;
        }
        if (!lsp_->isStarting()) {
            return;  // no server configured, or start() failed
        }
        // Still hand-shaking. This is where the old code gave up: it tested
        // isRunning() straight after start(), which is false for the whole
        // asynchronous handshake, and returned — so the retry burned an attempt
        // and the server was never asked, leaving an empty popup and no
        // explanation (R2-08). Wait for the ready edge instead.
        statusBar()->showMessage(
            tr("Waiting for the language server to finish starting"), 3000);
        const QPointer<CodeEditor> editorPtr(editor);
        lsp_->whenReady([this, editorPtr, generation] {
            if (editorPtr.isNull() || generation != lastCompletion_.generation) {
                return;
            }
            if (lsp_->isRunning()) {
                requestLspCompletion(editorPtr.data());
            }
        });
    });
    return true;
}

QString MainWindow::languageServerToolPath(const QString& engine) const
{
    // clangd keeps its existing resolution: whatever defaults.clangdPath
    // names (or the built-in fallback the settings store computes).
    const QString clangdPath = settings_->clangdPath();
    if (engine.compare(QLatin1String("ccls"), Qt::CaseInsensitive) != 0) {
        return clangdPath;
    }
    // ccls is usually installed into the same bin directory as clangd — that
    // is how the LLVM/LLVM-MinGW packs ship — so look there before giving up.
    const QStringList names = {QStringLiteral("ccls"),
                               QStringLiteral("ccls.exe")};
    if (!clangdPath.isEmpty()) {
        const QDir bin = QFileInfo(clangdPath).absoluteDir();
        for (const QString& name : names) {
            const QString candidate = bin.filePath(name);
            if (QFileInfo(candidate).isExecutable()) {
                return candidate;
            }
        }
    }
    for (const QString& name : names) {
        const QString candidate =
            QDir(QCoreApplication::applicationDirPath()).filePath(name);
        if (QFileInfo(candidate).isExecutable()) {
            return candidate;
        }
    }
    // Nothing configured and nothing adjacent. Returning empty (rather than a
    // bare "ccls") hands the PATH search to the plugin, which is where the
    // engine's own default belongs.
    return {};
}

bool MainWindow::configureLanguageServer()
{
    if (pluginManager_ == nullptr) {
        // Plugins load after the first applyPreferences(); nothing to ask yet.
        return false;
    }
    // libclang is an in-process engine, not a language server: when it answers
    // completion, syntax checking still runs on clangd, which is the default.
    const QString engine =
        completionBackend_.compare(QLatin1String("ccls"),
                                   Qt::CaseInsensitive) == 0
            ? QStringLiteral("ccls")
            : QStringLiteral("clangd");

    // Route by the file the user is looking at. With no tab open the path has
    // no extension, so no plugin claims it: the core no longer assumes a
    // language. Opening a file re-runs this through the tab switch handler.
    QString path = activeEditorPath();
    if (path.isEmpty()) {
        path = QStringLiteral("untitled");
    }

    // The root the server is started against: the open project, else the
    // process's working directory. Needed even when no engine claims the file.
    QString rootPath = projectRootDirectory();
    if (rootPath.isEmpty()) {
        rootPath = QDir::currentPath();
    }

    LightCpp::Plugin::LanguageServerContext context;
    context.rootPath = rootPath;
    context.filePath = path;
    context.projectDatabaseDirectory =
        LightCpp::App::CompileDatabase::findProjectDirectory(rootPath);
    // The same headers libclang gets: the toolchain's own flags, in the order
    // a compiler wants them. The plugin decides how to pass them on (clangd: a
    // generated flags file; ccls: --init JSON).
    QStringList arguments;
    if (!toolchainHeaders_.target.isEmpty()) {
        arguments << QStringLiteral("-target") << toolchainHeaders_.target;
    }
    for (const QString& include : toolchainHeaders_.includeDirs) {
        arguments << QStringLiteral("-isystem") << include;
    }
    arguments.append(toolchainHeaders_.extraFlags);
    context.toolchainArguments = arguments;
    if (!clangdFallbackStyle_.isEmpty()) {
        context.settings.insert(QStringLiteral("fallbackStyle"),
                                clangdFallbackStyle_);
    }
    // The plugin's own switches travel as plain settings rather than as host
    // flags: clangd's flags are the plugin's business, and ccls would ignore
    // this key entirely.
    context.settings.insert(QStringLiteral("tidy"),
                            pluginPrefsSnapshot().clangd.tidy);

    // Only the C/C++ engines consume the configured clangd/ccls path. Handing
    // that path to every provider made Python/Go/Rust/... launch clangd
    // instead of their own server (their launch() prefers a non-empty
    // context.toolPath). A provider that does not name a C/C++ engine gets an
    // empty toolPath so it resolves its own executable, and a scratch
    // directory keyed by its own id so two languages never share one.
    const auto toolPathFor = [this](const QString& providerId) -> QString {
        if (providerId.compare(QLatin1String("clangd"), Qt::CaseInsensitive) == 0) {
            return languageServerToolPath(QStringLiteral("clangd"));
        }
        if (providerId.compare(QLatin1String("ccls"), Qt::CaseInsensitive) == 0) {
            return languageServerToolPath(QStringLiteral("ccls"));
        }
        return {};
    };
    const auto contextFor = [&context, &toolPathFor](
                                const QString& providerId) {
        LightCpp::Plugin::LanguageServerContext scoped = context;
        scoped.toolPath = toolPathFor(providerId);
        // The settings object holds clangd's own switches; a non-C/C++ server
        // must not be sent them as if they were its configuration.
        if (providerId.compare(QLatin1String("clangd"), Qt::CaseInsensitive) != 0
            && providerId.compare(QLatin1String("ccls"), Qt::CaseInsensitive) != 0) {
            scoped.settings = QJsonObject();
        }
        const QString scratchId =
            providerId.isEmpty() ? QStringLiteral("server") : providerId;
        scoped.scratchDirectory =
            QDir(QDir::tempPath())
                .filePath(QStringLiteral("lightcpp-lsp/%1").arg(scratchId));
        return scoped;
    };

    LightCpp::Plugin::LanguageServerLaunch launch;
    LightCpp::Plugin::LanguageServerProvider* provider =
        pluginManager_->languageServerFor(path, engine);
    if (provider != nullptr) {
        launch = provider->launch(contextFor(provider->id()));
        // The preferred engine's plugin can be loaded while its executable is
        // not installed (ccls is optional). Asking again without a preference
        // returns an engine whose isAvailable() is true, so the fallback is a
        // real substitution rather than "pick the same plugin once more".
        if (!launch.isValid()
            && provider->id().compare(engine, Qt::CaseInsensitive) == 0) {
            if (LightCpp::Plugin::LanguageServerProvider* fallback =
                    pluginManager_->languageServerFor(path, QString());
                fallback != nullptr && fallback != provider) {
                LightCpp::Plugin::LanguageServerLaunch candidate =
                    fallback->launch(contextFor(fallback->id()));
                if (candidate.isValid()) {
                    launch = candidate;
                }
            }
        }
    }

    // The output channel follows the server actually chosen, not a fixed
    // "Clangd Output" label: a Python/Go session must not file its log under
    // clangd's name.
    if (outputPanel_ != nullptr) {
        const bool isCppEngine =
            launch.id.compare(QLatin1String("clangd"), Qt::CaseInsensitive) == 0
            || launch.id.compare(QLatin1String("ccls"), Qt::CaseInsensitive) == 0
            || launch.id.isEmpty();
        outputPanel_->setServerChannelTitle(
            isCppEngine ? tr("Clangd Output")
                        : QStringLiteral("%1 Output").arg(launch.id));
    }

    // No usable language server: tell the user once, with a route to the
    // C/C++ plugin's settings page and to the vendor's download page. The
    // prompt lives bottom-right like every other plugin notification.
    const QString suffix = QFileInfo(path).suffix().toLower();
    const bool cppFamily = suffix == QLatin1String("cpp")
                           || suffix == QLatin1String("cc")
                           || suffix == QLatin1String("cxx")
                           || suffix == QLatin1String("h")
                           || suffix == QLatin1String("hpp")
                           || suffix == QLatin1String("c");
    const QString missingKey = cppFamily ? QStringLiteral("cpp") : suffix;
    if (!launch.isValid() && !lspMissingNotified_.contains(missingKey)) {
        lspMissingNotified_.insert(missingKey);
        LightCpp::Plugin::Notification notification;
        if (cppFamily) {
            notification.id = QStringLiteral("missing-language-server");
            notification.title = tr("No C/C++ language server found");
            notification.message =
                tr("clangd could not be located. Pick an installed clangd in "
                   "the C/C++ toolchain settings, or download it.");
            LightCpp::Plugin::NotificationAction settings;
            settings.label = tr("Locate clangd...");
            settings.kind = LightCpp::Plugin::NotificationAction::Kind::Settings;
            settings.payload = QStringLiteral("cpp-toolchain");
            notification.actions.append(settings);
            LightCpp::Plugin::NotificationAction download;
            download.label = tr("Download clangd...");
            download.kind = LightCpp::Plugin::NotificationAction::Kind::Url;
            download.payload =
                QStringLiteral("https://github.com/clangd/clangd/releases");
            download.confirmation =
                tr("Open the clangd releases page in your browser?");
            notification.actions.append(download);
            showNotification(QStringLiteral("clang-core"), notification);
        } else {
            // Every language gets the same one-per-session explanation: a
            // missing Python/Go/Rust server used to be silent here, leaving
            // only the raw error lines and a stuck "Waiting for the language
            // server" hint.
            notification.id =
                QStringLiteral("missing-language-server.%1").arg(missingKey);
            notification.title =
                tr("No language server for .%1 files found").arg(suffix);
            notification.message =
                tr("Install the .%1 language server or configure it in the "
                   "plugin's settings. Syntax checking stays off until one is "
                   "available.")
                    .arg(suffix);
            showNotification(QStringLiteral("language-server"), notification);
        }
    }

    const LightCpp::Plugin::LanguageServerLaunch previous = lsp_->launch();
    const bool rootChanged = lsp_->rootPath() != rootPath;
    const bool changed = rootChanged || previous.id != launch.id
                         || previous.program != launch.program
                         || previous.arguments != launch.arguments
                         || previous.initializationOptions
                                != launch.initializationOptions
                         || previous.settings != launch.settings;
    lsp_->setLaunch(launch);
    lsp_->setRootPath(rootPath);
    // Remember what the server is being launched against so a later build
    // can tell whether the database it reads has changed underneath it.
    lspDatabaseStamp_ = LightCpp::App::CompileDatabaseWatch::stampFor(rootPath);

    // The plugin's notes explain the launch without the host having to know
    // what a flag means: which .clang-format was found, whether tidy is on.
    // Only on a real change — this runs on every preference application.
    if (changed) {
        for (const QString& note : launch.notes) {
            appendLanguageServerLog(note);
        }
    }
    updateNavigationActions();
    return changed;
}

QStringList MainWindow::resolveLibClangPaths() const
{
    QStringList searchDirs;
    const auto addDir = [&searchDirs](const QString& path) {
        if (!path.isEmpty() && QFileInfo(path).isDir()) {
            const QString absolute = QDir(path).absolutePath();
            if (!searchDirs.contains(absolute)) searchDirs.append(absolute);
        }
    };
    addDir(ToolchainPaths::mingwBin());
    const QString clangdPath = settings_->clangdPath();
    if (!clangdPath.isEmpty()) addDir(QFileInfo(clangdPath).absolutePath());
    addDir(QCoreApplication::applicationDirPath());

    // LLVM distributions commonly keep executables in bin/ and libclang in
    // a sibling lib/ or lib64/. Search both layouts without assuming a
    // Windows DLL suffix or a fixed package-manager prefix.
    const QStringList roots = searchDirs;
    for (const QString& root : roots) {
        const QDir dir(root);
        addDir(dir.filePath(QStringLiteral("../lib")));
        addDir(dir.filePath(QStringLiteral("../lib64")));
    }
    const QString llvmRoot = qEnvironmentVariable("LLVM_ROOT");
    if (!llvmRoot.isEmpty()) {
        addDir(QDir(llvmRoot).filePath(QStringLiteral("lib")));
        addDir(QDir(llvmRoot).filePath(QStringLiteral("lib64")));
    }

    QStringList paths;
    const QString explicitLibrary = qEnvironmentVariable("LIBCLANG_PATH");
    if (QFileInfo(explicitLibrary).isFile() && QLibrary::isLibrary(explicitLibrary)) {
        paths.append(QFileInfo(explicitLibrary).absoluteFilePath());
    }

    const QStringList filters = {
        QStringLiteral("libclang.dll"),
        QStringLiteral("libclang.so"),
        QStringLiteral("libclang.so.*"),
        QStringLiteral("libclang.dylib")
    };
    for (const QString& dir : std::as_const(searchDirs)) {
        for (const QString& name : QDir(dir).entryList(filters, QDir::Files)) {
            const QString candidate = QDir(dir).filePath(name);
            if (QLibrary::isLibrary(candidate) && !paths.contains(candidate)) {
                paths.append(candidate);
            }
        }
    }
    return paths;
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
void MainWindow::loadSettings()
{
    // Compiled-in locations back the settings up: with no config files at
    // all, the IDE behaves exactly as it did before they existed.
    settings_->setFallbackToolPaths(ToolchainPaths::clangdPath(),
                                    ToolchainPaths::clangFormatPath(),
                                    ToolchainPaths::gitPath());

    // First run: write starter configuration to the selected writable base
    // directory (portable beside the executable when possible, otherwise in
    // the per-user config location). Existing files are never overwritten.
    const QString baseDir =
        LightCpp::Settings::SettingsStore::baseConfigDirectory();
    const auto result =
        LightCpp::App::DefaultSettings::ensureDefaultConfigFiles(baseDir);
    for (const QString& path : result.written) {
        outputPanel_->appendBuildOutput(
            tr("Settings: wrote starter config %1").arg(path));
    }

    settings_->reload();
    for (const QString& error : settings_->lastErrors()) {
        outputPanel_->appendBuildOutput(tr("Settings: %1").arg(error));
    }
}

void MainWindow::applyFormatterProviders(const QString& filePath)
{
    auto* provider = pluginManager_ != nullptr
                         ? pluginManager_->formatterFor(filePath)
                         : nullptr;
    // Both objects may not exist yet (Format is created on first use); the
    // callers create them before calling this, and the null checks keep the
    // early applyPreferences() during construction harmless.
    if (formatter_ != nullptr) {
        formatter_->setCommandProvider(provider);
        formatter_->setFormatOptions(formatterOptionsFor(provider));
    }
    if (batchFormatter_ != nullptr) {
        // Folder and project formatting run one provider over a whole tree,
        // so they keep the C/C++ one regardless of the active tab.
        auto* batchProvider =
            pluginManager_ != nullptr
                ? pluginManager_->formatterFor(kCppFormatterProbe)
                : nullptr;
        batchFormatter_->setCommandProvider(batchProvider);
        batchFormatter_->setFormatOptions(formatterOptionsFor(batchProvider));
    }
}

LightCpp::Plugin::FormatOptions MainWindow::formatterOptionsFor(
    const LightCpp::Plugin::DocumentFormatter* provider) const
{
    LightCpp::Plugin::FormatOptions options;
    // The clang-format path and style are clang-core's settings. A language
    // plugin resolves its own executable (its settings page owns that key), so
    // handing it clang-format's path would make it run the wrong tool.
    if (provider == nullptr || provider->languageId() != QLatin1String("cpp")) {
        return options;
    }
    if (settings_ != nullptr) {
        options.toolPath = settings_->clangFormatPath();
    }
    options.fallbackStyle = clangFormatFallbackStyle_;
    return options;
}

bool MainWindow::formattingAvailable(const QString& filePath) const
{
    if (pluginManager_ == nullptr || filePath.isEmpty()) {
        return false;
    }
    auto* provider = pluginManager_->formatterFor(filePath);
    if (provider == nullptr) {
        return false;
    }
    return provider->isAvailable(formatterOptionsFor(provider));
}

bool MainWindow::formattingEnabledFor(const QString& filePath) const
{
    if (pluginManager_ == nullptr || filePath.isEmpty()) {
        return false;
    }
    auto* provider = pluginManager_->formatterFor(filePath);
    if (provider == nullptr) {
        return false;
    }
    // The clang-format switch is clang-core's own setting, so it speaks for
    // C/C++ only: switching it off must not disable gofmt for a Go buffer.
    if (provider->languageId() == QLatin1String("cpp")) {
        return clangFormatEnabled_;
    }
    return true;
}

bool MainWindow::formatOnSaveAppliesTo(const QString& filePath) const
{
    if (!formatOnSave_ || !formattingEnabledFor(filePath)) {
        return false;
    }
    auto* provider = pluginManager_->formatterFor(filePath);
    return provider != nullptr && provider->supportsFormatOnSave();
}

void MainWindow::updateFormatActions()
{
    if (actFormat_ == nullptr) {
        return;
    }
    const CodeEditor* ed = currentEditor();
    actFormat_->setEnabled(ed != nullptr
                           && formattingEnabledFor(formatterProbePath(ed)));
}

void MainWindow::configureTestExplorer()
{
    if (testExplorer_ == nullptr || pluginManager_ == nullptr) {
        return;
    }
    QList<QPair<QString, QString>> frameworks;
    for (const LightCpp::Plugin::TestFrameworkProvider* provider :
         pluginManager_->testFrameworks()) {
        frameworks.append({provider->id(), provider->label()});
    }
    testExplorer_->setFrameworks(frameworks);

    // Read from the same place the rest of the IDE's state lives: the
    // portable config directory. QSettings would put this in
    // ~/.config/LightCpp instead, which is neither where the output panel
    // says settings live nor where a user editing config by hand would look.
    //
    // restoreSetup() is one call on purpose: restoring field by field used
    // to persist the not-yet-restored executable (an empty string) over the
    // value being read, so the path survived only until the next launch.
    const QJsonObject saved = readTestSetup();
    testExplorer_->restoreSetup(
        saved.value(QStringLiteral("framework")).toString(),
        saved.value(QStringLiteral("executable")).toString(),
        saved.value(QStringLiteral("timeoutMs")).toInt(120000));
    reloadTestPresets();
    applyTestSetup();

    if (frameworks.isEmpty()) {
        testExplorer_->appendLog(
            tr("(no test framework adapter is loaded — install gtest, catch2, "
               "boost-test or ctest from the Plugins panel)"));
        return;
    }
    testExplorer_->appendLog(
        tr("(%1 test framework adapter(s) available)").arg(frameworks.size()));
}

void MainWindow::applyTestSetup()
{
    if (testController_ == nullptr || testExplorer_ == nullptr) {
        return;
    }
    const LightCpp::Plugin::TestFrameworkProvider* provider = nullptr;
    if (pluginManager_ != nullptr) {
        provider = pluginManager_->testFramework(testExplorer_->currentFramework());
    }
    testController_->setProvider(provider);
    testController_->setExecutable(testExplorer_->executable());
    testController_->setWorkingDirectory(testExplorer_->workingDirectory());
    testController_->setTimeoutMs(testExplorer_->timeoutMs());

    // The preset supplies what the file's authors chose; the job spin box
    // overrides it, because "run this once on four cores" is a per-run
    // decision the file cannot know about.
    LightCpp::Testing::CtestPreset preset;
    const QString presetName = testExplorer_->currentPreset();
    for (const LightCpp::Testing::CtestPreset& candidate : testPresets_) {
        if (!presetName.isEmpty() && candidate.name == presetName) {
            preset = candidate;
            break;
        }
    }
    const int jobs = testExplorer_->parallelJobs() > 0 ? testExplorer_->parallelJobs()
                                                       : preset.parallelJobs;
    testController_->setRunOptions(jobs, preset.timeoutSec,
                                   preset.labels.join(QLatin1Char('|')),
                                   preset.environment);
}

void MainWindow::reloadTestPresets()
{
    if (testExplorer_ == nullptr) {
        return;
    }
    // The panel's executable field holds the build directory for CTest, which
    // is exactly where CMake writes CTestPresets.json; for the other three it
    // is a binary path and the load finds nothing, which is not an error.
    QString error;
    testPresets_ = LightCpp::Testing::loadCtestPresets(testExplorer_->executable(),
                                                       &error);
    QStringList names;
    names.reserve(testPresets_.size());
    for (const LightCpp::Testing::CtestPreset& preset : testPresets_) {
        names.append(preset.name);
    }
    testExplorer_->setRunPresets(names);
    if (!error.isEmpty()) {
        testExplorer_->appendLog(tr("(test presets: %1)").arg(error));
    }
}

void MainWindow::showTestsPanel()
{
    if (sideTabs_ != nullptr && testExplorer_ != nullptr) {
        sideTabs_->setCurrentWidget(testExplorer_);
    }
}

void MainWindow::loadCoverageReport()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open a coverage report"), QString(),
        tr("Coverage reports (*.info *.gcov *.txt);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        outputPanel_->appendBuildOutput(
            tr("Cannot read %1: %2").arg(path, file.errorString()));
        return;
    }
    const QString text = QString::fromUtf8(file.readAll());
    if (pluginManager_ == nullptr) {
        return;
    }
    // The reader is chosen by the file's syntax, not its name: a .gcov file
    // is named after its source and an lcov report is whatever the caller
    // called it.
    const LightCpp::Plugin::CoverageProvider* provider =
        pluginManager_->coverageProviderFor(text);
    if (provider == nullptr) {
        testExplorer_->appendLog(
            tr("(no loaded plugin recognises the coverage format of %1)")
                .arg(QDir::toNativeSeparators(path)));
        return;
    }
    const LightCpp::Plugin::CoverageReport report = provider->parse(text);
    testExplorer_->setCoverage(report);
    if (report.isEmpty()) {
        testExplorer_->appendLog(
            tr("(%1 produced no line coverage — was it built with "
               "--coverage?)")
                .arg(QDir::toNativeSeparators(path)));
        return;
    }
    testExplorer_->appendLog(
        tr("(%1: %2% of %3 lines covered in %4 file(s), format %5)")
            .arg(QDir::toNativeSeparators(path))
            .arg(report.percent(), 0, 'f', 1)
            .arg(report.totalLines)
            .arg(report.files.size())
            .arg(report.format));
}

QHash<QString, QString> MainWindow::pluginSemanticValues() const
{
    QHash<QString, QString> values;
    if (pluginManager_ == nullptr) {
        return values;
    }
    const QString root =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("plugins"));
    for (const LightCpp::Plugin::PluginSettingsSchema& schema :
         pluginManager_->settingsSchemas()) {
        if (schema.pluginId.isEmpty()) {
            continue;
        }
        const LightCpp::Plugin::PluginStorage storage(root, schema.pluginId);
        const QJsonObject stored = storage.readJson(schema.fileName);
        for (const LightCpp::Plugin::PluginSettingGroup& group : schema.groups) {
            for (const LightCpp::Plugin::PluginSettingField& field :
                 group.fields) {
                if (field.semantic.isEmpty()
                    || values.contains(field.semantic)
                    || !stored.contains(field.key)) {
                    // Absent keys keep the core's current value: the plugin
                    // page has not been saved yet, and its defaults must not
                    // silently overwrite a preference the user already set.
                    continue;  // first loaded plugin wins the slot
                }
                values.insert(field.semantic,
                              LightCpp::Plugin::settingValue(stored, field));
            }
        }
    }
    return values;
}

void MainWindow::applyPreferences()
{
    LightCpp::Settings::Preferences prefs = settings_->preferences();
    // Plugin-declared semantics override the core document: the plugin page
    // is where these settings now live, and the core must not need to know
    // which plugin supplied them.
    const QHash<QString, QString> semantics = pluginSemanticValues();
    const auto semanticOn = [&semantics](const char* slot, bool fallback) {
        const auto it = semantics.constFind(QString::fromLatin1(slot));
        if (it == semantics.constEnd()) {
            return fallback;
        }
        return it.value() == QLatin1String("on")
               || it.value() == QLatin1String("true")
               || it.value() == QLatin1String("1");
    };
    const auto semanticText = [&semantics](const char* slot,
                                           const QString& fallback) {
        const auto it = semantics.constFind(QString::fromLatin1(slot));
        return it == semantics.constEnd() || it.value().isEmpty() ? fallback
                                                                  : it.value();
    };
    namespace Semantics = LightCpp::Plugin::Semantics;
    prefs.clangd.enabledByDefault = semanticOn(
        Semantics::LanguageServerEnabled, prefs.clangd.enabledByDefault);
    prefs.clangd.completion = semanticOn(Semantics::LanguageServerCompletion,
                                         prefs.clangd.completion);
    prefs.clangd.diagnostics = semanticOn(Semantics::LanguageServerDiagnostics,
                                          prefs.clangd.diagnostics);
    prefs.clangd.indexing = semanticOn(Semantics::LanguageServerIndexing,
                                       prefs.clangd.indexing);
    prefs.clangd.tidy = semanticOn(Semantics::LanguageServerTidy,
                                   prefs.clangd.tidy);
    prefs.completion.backend = semanticText(Semantics::LanguageServerBackend,
                                            prefs.completion.backend);
    prefs.clangFormat.enabled = semanticOn(Semantics::FormatterEnabled,
                                           prefs.clangFormat.enabled);
    prefs.clangFormat.formatOnSave = semanticOn(Semantics::FormatterOnSave,
                                                prefs.clangFormat.formatOnSave);
    prefs.clangFormat.style = semanticText(Semantics::FormatterStyle,
                                           prefs.clangFormat.style);
    // The two C/C++ shortcuts moved to the plugin's page; an empty value
    // means "no shortcut", so absent and empty are kept distinct here.
    prefs.shortcutClangd = [&semantics, &prefs] {
        const auto it = semantics.constFind(
            QString::fromLatin1(Semantics::ShortcutSyntaxCheck));
        return it == semantics.constEnd() ? prefs.shortcutClangd : it.value();
    }();
    prefs.shortcutClangFormat = [&semantics, &prefs] {
        const auto it = semantics.constFind(
            QString::fromLatin1(Semantics::ShortcutFormatDocument));
        return it == semantics.constEnd() ? prefs.shortcutClangFormat
                                          : it.value();
    }();

    // --- fonts ---------------------------------------------------------
    // The toolbar font is the application font: menus, toolbars and every
    // widget without its own font follow it, while the editor and the
    // output panel override it with their own settings below.
    if (prefs.toolbarFont.isValid()) {
        QFont font(prefs.toolbarFont.family);
        font.setPointSizeF(prefs.toolbarFont.size);
        QApplication::setFont(font);
    } else {
        // "(built-in default)": putting the captured application font back
        // is the only way a previously chosen toolbar font un-applies —
        // QApplication keeps the last setFont otherwise.
        QApplication::setFont(defaultAppFont_);
    }
    if (prefs.editorFont.isValid()) {
        QFont font(prefs.editorFont.family);
        font.setPointSizeF(prefs.editorFont.size);
        font.setStyleHint(QFont::Monospace);
        editorFont_ = font;
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                ed->setEditorFont(font);
            }
        }
    } else {
        // An empty QFont has no explicit settings, so setFont() falls back
        // to the inherited application font — the built-in default. Without
        // this branch the previously chosen editor font stayed until restart.
        editorFont_ = QFont();
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                ed->setEditorFont(editorFont_);
            }
        }
    }
    if (prefs.outputFont.isValid()) {
        QFont font(prefs.outputFont.family);
        font.setPointSizeF(prefs.outputFont.size);
        outputPanel_->setOutputFont(font);
    } else {
        outputPanel_->setOutputFont(QFont());
    }

    // --- files ----------------------------------------------------------
    const auto parsedEncoding =
        LightCpp::Text::fromName(prefs.defaultEncoding.toUtf8());
    defaultEncodingName_ = parsedEncoding.has_value()
        ? QString::fromLatin1(LightCpp::Text::toName(*parsedEncoding))
        : QStringLiteral("UTF-8");
    lineEndingForSaving_ = settings_->lineEndingForSaving();
    defaultFileType_ = prefs.defaultFileType.isEmpty()
                           ? QStringLiteral("plaintext")
                           : prefs.defaultFileType;

    // files.longLineMode: "scroll" (one row per line, sideways scroll) or
    // "wrap" (break at the editor edge). Applied to every open buffer, not
    // just new ones, so the setting takes effect without a restart.
    const bool wrapLongLines = prefs.longLineMode == QLatin1String("wrap");
    longLinesWrap_ = wrapLongLines;
    editorsShowWhitespaces_ = prefs.showWhitespaces;
    editorsShowIndentGuides_ = prefs.showIndentGuides;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            ed->setLongLinesWrap(wrapLongLines);
            ed->setShowWhitespaces(prefs.showWhitespaces);
            ed->setShowIndentGuides(prefs.showIndentGuides);
        }
    }

    // --- build -------------------------------------------------------------
    singleFileOutputDir_ = prefs.singleFileOutputDirectory.trimmed();

    // --- performance ------------------------------------------------------
    largeFileHighlightMB_ = prefs.largeFile.syntaxHighlightDisabledAboveMB;
    largeFileIndexMB_ = prefs.largeFile.indexDisabledAboveMB;
    largeFileParseMB_ = prefs.largeFile.parseDisabledAboveMB;

    // --- auto save ---------------------------------------------------------
    if (prefs.autoSave && prefs.autoSaveSeconds > 0) {
        autoSaveTimer_->start(qBound(5, prefs.autoSaveSeconds, 3600) * 1000);
    } else {
        autoSaveTimer_->stop();
    }

    // --- language service: clangd ----------------------------------------
    clangdEnabledByDefault_ = prefs.clangd.enabledByDefault;
    clangdCompletionEnabled_ = prefs.clangd.completion;
    clangdDiagnosticsEnabled_ = prefs.clangd.diagnostics;
    clangdNavigationEnabled_ = prefs.clangd.indexing;
    // A kit's own clangdFallbackStyle wins over the global preference.
    QString clangdStyle = prefs.clangd.fallbackStyle;
    if (const auto kit = activeKit();
        kit.has_value() && !kit->clangdFallbackStyle.isEmpty()) {
        clangdStyle = kit->clangdFallbackStyle;
    }
    // Recorded, not applied to the client: the client no longer knows what a
    // fallback style is. configureLanguageServer() hands it to the plugin,
    // which decides whether it becomes --fallback-style or nothing at all.
    // Deferred to the backend section below, where the engine choice is known.
    clangdFallbackStyle_ = clangdStyle;

    // --- run ----------------------------------------------------------------
    // run.output: "consolePauser" runs the program in its own console via
    // ConsolePauser.exe, a terminal id selects an entry from the editable
    // terminal list, and anything else (and the default) is "program",
    // captured in the embedded Program Output channel. Unknown ids fall
    // back to "program".
    programOutputMode_ = QStringLiteral("program");
    runTerminalName_.clear();
    runTerminalCommand_.clear();
    runTerminalEmbedded_ = true;
#ifdef Q_OS_WIN
    if (prefs.programOutput == QLatin1String("consolePauser")) {
        programOutputMode_ = prefs.programOutput;
    } else
#endif
    if (prefs.programOutput != QLatin1String("program")
        && prefs.programOutput != QLatin1String("consolePauser")) {
        // A legacy Windows-only Console Pauser preference on POSIX falls
        // back to captured Program Output instead of selecting an unusable mode.
        for (const auto& terminal : prefs.terminals) {
            if (terminal.id != prefs.programOutput
                || terminal.command.trimmed().isEmpty()) {
                continue;
            }
            const QStringList commandParts =
                QProcess::splitCommand(terminal.command);
            if (commandParts.isEmpty()) {
                continue;
            }
            const QString executable = commandParts.first();
            if (!QFileInfo(executable).isExecutable()
                && QStandardPaths::findExecutable(executable).isEmpty()) {
                // A persisted terminal from another OS (for example cmd.exe
                // in an old Windows profile) must not become the active run
                // mode on this host. Keep the safe captured-output default.
                continue;
            }
            programOutputMode_ = terminal.id;
            runTerminalName_ = terminal.name;
            runTerminalCommand_ = terminal.command;
            runTerminalEmbedded_ = terminal.embedded;
            break;
        }
    }
    // Only the captured Program Output mode uses the Program channel's
    // stdin field. Embedded terminals got their own channel with its own
    // input row (titled after the selected terminal); Console Pauser and
    // non-embedded terminals (their own console window) capture nothing.
    outputPanel_->setProgramInputVisible(
        programOutputMode_ == QLatin1String("program"));

    // --- language service: completion backend -----------------------------
    // Captured before the new value lands, not after: comparing the setting
    // with itself is how the "backend changed" receipt below never fired.
    const QString previousBackend = completionBackend_;
    completionBackend_ = prefs.completion.backend.isEmpty()
        ? QStringLiteral("clangd") : prefs.completion.backend;
    completionRetryCount_ = qMax(0, prefs.completion.retryCount);
    completionAttempts_ = 0;
    if (completionBackend_ == QStringLiteral("libclang")
        && libClang_ != nullptr && !libClang_->isLoaded()) {
        // Try every candidate until one loads: existence alone is not
        // enough, because a libclang built by a different toolchain than the
        // IDE resolves its runtime imports against the already-loaded
        // libstdc++ and fails with ERROR_PROC_NOT_FOUND.
        const QStringList candidates = resolveLibClangPaths();
        for (const QString& candidate : candidates) {
            if (libClang_->load(candidate)) {
                break;
            }
        }
        if (!libClang_->isLoaded()) {
            appendLanguageServerLog(
                tr("no loadable libclang shared library was found in the toolchain, "
                   "next to clangd or next to the executable; completion "
                   "stays on clangd"));
            completionBackend_ = QStringLiteral("clangd");
        }
    }
    if (completionBackend_ != QStringLiteral("libclang")) {
        // clangd (the default) or ccls — both are language servers.
        if (completionBackend_ != QStringLiteral("clangd")
            && completionBackend_ != QStringLiteral("ccls")) {
            completionBackend_ = QStringLiteral("clangd");
        }
        // The plugin names the server (executable, flags, init options); this
        // call only collects the host's half of the context. It returns
        // whether the answer differs from what the client already holds —
        // that difference, not a path comparison, is what says a restart is
        // needed, because a flag-only change (a new fallback style) is just
        // as real as a new executable.
        const bool serverChanged = configureLanguageServer();
        // With no tab open there is no language to serve: configuring for the
        // placeholder path must neither start a server nor report "No clang
        // language server is available" before the user has opened anything.
        const QString activePath = activeEditorPath();
        const bool hasServerTarget =
            !activePath.isEmpty() && pluginManager_ != nullptr
            && pluginManager_->languageServerFor(activePath) != nullptr;
        // A language-server backend is useless while the process is down —
        // most visibly when coming back from libclang with syntax check off,
        // which left completion silently answering nothing. Bring it up (and
        // restart it, so the switch takes effect at once when it is already
        // running the previous server).
        if (actSyntaxCheck_ != nullptr && actSyntaxCheck_->isChecked()
            && hasServerTarget) {
            if (lsp_->isRunning() && serverChanged) {
                lsp_->stop();
            }
            if (!lsp_->isRunning() && lsp_->launch().isValid()) {
                lsp_->start();
            }
        }
        if (serverChanged && hasServerTarget) {
            const QString program = lsp_->launch().program;
            if (!program.isEmpty()) {
                appendServerProcessLog(tr("Language server: %1")
                                           .arg(QDir::toNativeSeparators(
                                               program)));
            }
            // No "unavailable" line here: this also runs while the plugin set
            // is still being wired up, and the next refresh after a file gets
            // focus can still find the server. A genuine miss is reported by
            // configureLanguageServer()'s notification and by start().
        }
    }

    if (completionBackend_ != previousBackend) {
        appendLanguageServerLog(
            tr("Completion backend: %1").arg(completionBackend_));
    }

    // --- language service: clang-format ----------------------------------
    clangFormatEnabled_ = prefs.clangFormat.enabled;
    formatOnSave_ = prefs.clangFormat.formatOnSave;
    clangFormatFallbackStyle_ = resolvedClangFormatFallbackStyle();
    // Format Document follows the active buffer's language, so its enabled
    // state does too; Format Folder/Project stay C/C++ and keep the switch.
    updateFormatActions();
    actFormatFolder_->setEnabled(clangFormatEnabled_);
    // Closing the project disables this action; applyPreferences() must not
    // turn it back on while no project is open, or clicking it formats an
    // empty folder path.
    actFormatProject_->setEnabled(clangFormatEnabled_
                                  && projectKind_ != ProjectKind::None
                                  && projectSupportsCppFormatting());
    applyFormatterProviders(formatterProbePath(currentEditor()));

    // --- tool paths --------------------------------------------------------
    git_->setToolPath(resolvedGitPath());

    // --- debugger: the symbol layer ----------------------------------------
    // A live session keeps the commands it started with; the controller gets
    // the new ones now so the next start does not wait for it.
    applyDebuggerUserSettings();

    // --- shortcuts ----------------------------------------------------------
    // An empty setting means "no shortcut" for clangd's toggle (it had none
    // before) and "keep the built-ins" for clang-format (it always had two).
    actSyntaxCheck_->setShortcut(QKeySequence(prefs.shortcutClangd));
    if (prefs.shortcutClangFormat.isEmpty()) {
        actFormat_->setShortcuts({QKeySequence(QStringLiteral("Shift+Alt+F")),
                                  QKeySequence(QStringLiteral("Ctrl+Shift+I"))});
    } else {
        actFormat_->setShortcut(QKeySequence(prefs.shortcutClangFormat));
    }

    // --- window chrome ----------------------------------------------------
    // The custom (frameless) title bar follows the theme store, so toggling
    // it in Settings applies at once instead of on the next plugin reload.
    bool wantsFrameless = LightCpp::App::Theme::loadStore().useCustomTitleBar;
    if (pluginManager_ != nullptr) {
        if (auto* titleProvider = pluginManager_->titleBarContent()) {
            if (titleProvider->prefersFramelessTitleBar()) {
                wantsFrameless = true;
            }
        }
    }
    updateCustomTitleBarChrome(wantsFrameless);
    updateWindowTitle();
}

QString MainWindow::resolvedClangFormatFallbackStyle() const
{
    // Precedence: the active kit's style, then the clangFormat service
    // style, then the global formatting style. "file" (or empty) means the
    // built-in default applies — the formatter resolves that itself.
    QString style;
    if (const auto kit = activeKit(); kit.has_value()) {
        style = kit->clangFormatStyle;
    }
    const LightCpp::Settings::Preferences prefs = settings_->preferences();
    if (style.isEmpty()) {
        style = prefs.clangFormat.style;
    }
    if (style.isEmpty()) {
        style = prefs.globalStyle;
    }
    return style;
}

QString MainWindow::resolvedGitPath() const
{
    // The global default first; an active kit's own git.path fills in when
    // no default is configured (a per-kit git is a fallback, not an
    // override — one repository should not change git binaries behind the
    // user's back).
    QString path = settings_->gitPath();
    if (path.isEmpty()) {
        if (const auto kit = activeKit(); kit.has_value()) {
            path = kit->gitPath;
        }
    }
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return LightCpp::App::GitClient::defaultToolPath();
    }
    return path;
}

void MainWindow::reportPendingLanguageChange()
{
    if (settings_ == nullptr) {
        return;
    }
    QString wanted = settings_->preferences().language;
    if (wanted.isEmpty()) {
        wanted = QStringLiteral("system");
    }
    if (wanted != LightCpp::App::I18n::current()) {
        statusBar()->showMessage(
            tr("Language change takes effect after the next restart."), 8000);
    }
}

void MainWindow::onReloadSettings()
{
    settings_->reload();
    applyPreferences();
    // The theme repaints immediately; the language waits for the next start
    // so the open window is never left half-translated.
    LightCpp::App::Theme::applyStored(
        qobject_cast<QApplication*>(QApplication::instance()));
    reportPendingLanguageChange();
    syncKitUi();
    applyToolchainHeaders();
    outputPanel_->appendBuildOutput(
        tr("Settings reloaded from %1")
            .arg(QDir::toNativeSeparators(
                LightCpp::Settings::SettingsStore::baseConfigDirectory())));
    for (const QString& error : settings_->lastErrors()) {
        outputPanel_->appendBuildOutput(tr("Settings: %1").arg(error));
    }
}

void MainWindow::onSettings()
{
    openSettingsPage(QString());
}

void MainWindow::openSettingsPage(const QString& pageTitle)
{
    LightCpp::App::SettingsDialog dialog(this);
    // Populate the new-file type list before the base layer is read so the
    // stored id selects the matching plugin entry.
    dialog.setFileTypeChoices(fileTypeChoices());
    dialog.setBaseDirectory(
        LightCpp::Settings::SettingsStore::baseConfigDirectory());
    const QString overlay = overlayConfigDirectory();
    if (!overlay.isEmpty()) {
        dialog.setOverlayDirectory(overlay);
    }
    std::vector<std::unique_ptr<LightCpp::Plugin::SettingsPageProvider>>
        luaPageAdapters;
    QList<LightCpp::Plugin::SettingsPageProvider*> pageProviders;
    QList<LightCpp::Plugin::PluginSettingsSchema> schemas;
    if (pluginManager_ != nullptr) {
        pageProviders = pluginManager_->settingsPageProviders();
        schemas = pluginManager_->settingsSchemas();
    }
    for (auto it = pluginWidgets_.cbegin(); it != pluginWidgets_.cend(); ++it) {
        const PluginWidgetRecord& record = it.value();
        if (record.kind != QLatin1String("settings")) {
            continue;
        }
        auto factory = [this, spec = record.spec,
                        onEvent = record.onEvent]() -> QWidget* {
            return buildPluginWidget(spec, onEvent);
        };
        auto adapter = std::make_unique<DeclarativeSettingsPageProvider>(
            record.title, std::move(factory));
        pageProviders.append(adapter.get());
        luaPageAdapters.push_back(std::move(adapter));
    }
    for (auto it = pluginSettingsSchemasJson_.cbegin();
         it != pluginSettingsSchemasJson_.cend(); ++it) {
        const QJsonObject object = it.value();
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.pluginId = it.key();
        schema.title = object.value(QStringLiteral("title")).toString(it.key());
        schema.category = object.value(QStringLiteral("category")).toString();
        schema.order = object.value(QStringLiteral("order")).toInt(100);
        schema.replaces = object.value(QStringLiteral("replaces")).toString();
        schema.ownsToolchains =
            object.value(QStringLiteral("ownsToolchains")).toBool(false);
        schema.fileName = object.value(QStringLiteral("fileName"))
                              .toString(QStringLiteral("settings.json"));
        const QJsonArray groups =
            object.value(QStringLiteral("groups")).toArray();
        for (const QJsonValue& groupValue : groups) {
            const QJsonObject groupObject = groupValue.toObject();
            LightCpp::Plugin::PluginSettingGroup group;
            group.title = groupObject.value(QStringLiteral("title")).toString();
            group.description =
                groupObject.value(QStringLiteral("description")).toString();
            const QJsonArray fields =
                groupObject.value(QStringLiteral("fields")).toArray();
            for (const QJsonValue& fieldValue : fields) {
                const QJsonObject fieldObject = fieldValue.toObject();
                LightCpp::Plugin::PluginSettingField field;
                field.key = fieldObject.value(QStringLiteral("key")).toString();
                field.label = fieldObject.value(QStringLiteral("label"))
                                  .toString(field.key);
                field.kind = fieldObject.value(QStringLiteral("kind"))
                                 .toString(QStringLiteral("text"));
                field.defaultValue =
                    pluginCellText(fieldObject.value(QStringLiteral("defaultValue")));
                const QJsonArray options =
                    fieldObject.value(QStringLiteral("options")).toArray();
                for (const QJsonValue& option : options) {
                    field.options.append(pluginCellText(option));
                }
                field.tooltip =
                    fieldObject.value(QStringLiteral("tooltip")).toString();
                field.placeholder =
                    fieldObject.value(QStringLiteral("placeholder")).toString();
                field.toolRole =
                    fieldObject.value(QStringLiteral("toolRole")).toString();
                field.toolGroup =
                    fieldObject.value(QStringLiteral("toolGroup")).toString();
                field.downloadUrl =
                    fieldObject.value(QStringLiteral("downloadUrl")).toString();
                field.semantic =
                    fieldObject.value(QStringLiteral("semantic")).toString();
                if (!field.key.isEmpty()) {
                    group.fields.append(field);
                }
            }
            if (!group.fields.isEmpty()) {
                schema.groups.append(group);
            }
        }
        if (!schema.isEmpty()) {
            schemas.append(schema);
        }
    }
    dialog.setPluginPageProviders(pageProviders);
    dialog.setPluginSettingsSchemas(schemas);
    dialog.setDownloadHandler([this](const QString& url,
                                     const QString& fileName) {
        // The handler is the same one notifications use: ask, then save to
        // tools/ by default with a user-changeable path.
        downloadTool(url, fileName, nullptr);
    });
    if (!pageTitle.isEmpty()) {
        dialog.selectPageByTitle(pageTitle);
    }
    // Apply writes the files but leaves the dialog open — without this the
    // changes would sit on disk inert until the next OK or restart.
    connect(&dialog, &LightCpp::App::SettingsDialog::settingsApplied, this,
            &MainWindow::onReloadSettings);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    // The dialog wrote config files: re-read + re-apply, which is exactly
    // what Reload Settings does (and reports the same way).
    onReloadSettings();
}

void MainWindow::syncSettingsOverlays()
{
    // The workspace's own config directory overlays the executable's —
    // VSCode-style folder settings, but keyed the same way as the base.
    const QString overlay = overlayConfigDirectory();
    QStringList overlayDirs;
    if (!overlay.isEmpty()) {
        overlayDirs.append(overlay);
    }
    settings_->setOverlayDirectories(overlayDirs);
    settings_->reload();
    applyPreferences();
    syncKitUi();
    applyToolchainHeaders();
    if (!overlayDirs.isEmpty()) {
        outputPanel_->appendBuildOutput(
            tr("Settings overlay: %1").arg(overlayDirs.join(QStringLiteral(", "))));
    }
    for (const QString& error : settings_->lastErrors()) {
        outputPanel_->appendBuildOutput(tr("Settings: %1").arg(error));
    }
}

QString MainWindow::overlayConfigDirectory() const
{
    const QString root = projectRootDirectory();
    if (root.isEmpty()) {
        return {};
    }
    return QDir(root).filePath(QStringLiteral("config"));
}

bool MainWindow::fileExceeds(const QString& path, int limitMB) const
{
    if (limitMB <= 0) {
        return false;  // no limit configured
    }
    return QFileInfo(path).size() > qint64(limitMB) * 1024 * 1024;
}

void MainWindow::noteLargeFile(const QString& path, const QString& feature)
{
    // Once per file and feature per session — this runs on hot paths
    // (opening, every debounced lint), so the log must not fill up either.
    const QString key = QFileInfo(path).absoluteFilePath() + QLatin1Char('|')
                        + feature;
    if (largeFileNoted_.contains(key)) {
        return;
    }
    largeFileNoted_.insert(key);
    appendLanguageServerLog(
        tr("Large file: %1 — %2 disabled by settings.")
            .arg(QFileInfo(path).fileName(), feature));
}

void MainWindow::showCommandPalette()
{
    // A popup (for example the View drop-down that launched this action) must
    // not stay open behind the palette: two popups grab the keyboard at once.
    if (QWidget* popup = QApplication::activePopupWidget()) {
        popup->close();
    }
    QList<QAction*> collected;
    QSet<QAction*> seen;
    const auto visit = [&](auto&& self, QMenu* menu) -> void {
        if (menu == nullptr) {
            return;
        }
        for (QAction* act : menu->actions()) {
            if (act == nullptr || act->isSeparator()) {
                continue;
            }
            if (QMenu* sub = act->menu()) {
                self(self, sub);
            } else if (!act->text().isEmpty() && !seen.contains(act)) {
                seen.insert(act);
                collected.append(act);
            }
        }
    };
    if (hostMenuBar_ != nullptr) {
        for (QAction* top : hostMenuBar_->actions()) {
            visit(visit, top->menu());
        }
    }
    CommandPalette palette(collected, this);
    if (palette.exec() == QDialog::Accepted) {
        if (QAction* chosen = palette.chosenAction()) {
            chosen->trigger();
        }
    }
}

void MainWindow::showMarkdownPreview()
{
    CodeEditor* editor = currentEditor();
    if (editor == nullptr) {
        statusBar()->showMessage(
            tr("Open a Markdown file before previewing it"), 4000);
        return;
    }
    // The preview only means something for a Markdown document; opening a
    // .cpp file in the Markdown renderer just drew its source as prose.
    const QString suffix = QFileInfo(editor->filePath()).suffix().toLower();
    const bool isMarkdown =
        suffix == QLatin1String("md") || suffix == QLatin1String("markdown")
        || suffix == QLatin1String("mdown") || suffix == QLatin1String("mkd")
        || suffix == QLatin1String("mkdn");
    if (!isMarkdown) {
        statusBar()->showMessage(
            tr("Markdown Preview needs a Markdown file (.md, .markdown)"),
            4000);
        return;
    }
    const bool darkBackground = palette().color(QPalette::Window).lightnessF() < 0.5;
    if (markdownPreviewDialog_ != nullptr) {
        markdownPreviewDialog_->close();
        markdownPreviewDialog_->deleteLater();
        markdownPreviewDialog_ = nullptr;
    }
    markdownPreviewDialog_ = new MarkdownPreviewDialog(
        editor->filePath(), editor->toPlainText(), darkBackground, this);
    markdownPreviewDialog_->setAttribute(Qt::WA_DeleteOnClose);
    connect(markdownPreviewDialog_, &QObject::destroyed, this, [this] {
        markdownPreviewDialog_ = nullptr;
    });
    markdownPreviewDialog_->show();
    markdownPreviewDialog_->raise();
    markdownPreviewDialog_->activateWindow();
}

void MainWindow::showAnalysisPanel()
{
    if (analysisDialog_ == nullptr) {
        analysisDialog_ = new QDialog(this);
        analysisDialog_->setWindowTitle(tr("Static Analysis"));
        analysisDialog_->resize(920, 620);
        auto* layout = new QVBoxLayout(analysisDialog_);
        layout->setContentsMargins(0, 0, 0, 0);
        analysisPanel_ = new AnalysisPanel(analysisDialog_);
        layout->addWidget(analysisPanel_);
        connect(analysisPanel_, &AnalysisPanel::findingActivated, this,
                [this](const QString& file, int line) {
                    jumpToLocation(file, qMax(0, line - 1), 0, false);
                });
        connect(analysisPanel_, &AnalysisPanel::message, this,
                [this](const QString& text) {
                    if (outputPanel_ != nullptr) {
                        outputPanel_->appendProgramOutput(text);
                    }
                });
    }
    const QString root = projectRootDirectory();
    QStringList files;
    if (tabWidget_ != nullptr) {
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                if (!ed->filePath().isEmpty()) {
                    files.append(ed->filePath());
                }
            }
        }
    }
    const QString buildDir =
        root.isEmpty() ? QString() : QDir(root).filePath(QStringLiteral("build"));
    analysisPanel_->setProject(root, buildDir, files);
    analysisDialog_->show();
    analysisDialog_->raise();
    analysisDialog_->activateWindow();
}

void MainWindow::showTerminalPanel()
{
    if (terminalDialog_ == nullptr) {
        terminalDialog_ = new QDialog(this);
        terminalDialog_->setWindowTitle(tr("Embedded Terminal"));
        terminalDialog_->resize(860, 500);
        auto* layout = new QVBoxLayout(terminalDialog_);
        layout->setContentsMargins(0, 0, 0, 0);
        terminalWidget_ = new TerminalWidget(tr("Terminal"), terminalDialog_);
        layout->addWidget(terminalWidget_, 1);

        // Explicit buttons: a shell that exits (or fails to start) must leave
        // a visible way to get a new one and to close the panel.
        auto* buttons = new QHBoxLayout();
        buttons->setContentsMargins(6, 4, 6, 4);
        auto* restartButton = new QPushButton(tr("Restart Shell"), terminalDialog_);
        restartButton->setObjectName(QStringLiteral("terminalRestartButton"));
        auto* closeButton = new QPushButton(tr("Close"), terminalDialog_);
        closeButton->setObjectName(QStringLiteral("terminalCloseButton"));
        buttons->addStretch(1);
        buttons->addWidget(restartButton);
        buttons->addWidget(closeButton);
        layout->addLayout(buttons);

        // A real pseudo-terminal: the shell sees a tty, so it prints a prompt,
        // echoes input, runs full-screen programs and delivers Ctrl+C to the
        // foreground process. Without it the child sits in a pipe with no
        // prompt and no response to typed input. Where the platform has no pty
        // implementation the pipe fallback below keeps the old behaviour and
        // says that it is a fallback.
        if (LightCpp::Workbench::Terminal::PtyProcess::isSupported()) {
            terminalPty_ =
                std::make_unique<LightCpp::Workbench::Terminal::PtyProcess>();
            terminalPty_->setDataHandler([this](const QByteArray& bytes) {
                if (terminalWidget_ != nullptr) {
                    terminalWidget_->feed(bytes);
                }
            });
            terminalPty_->setFinishHandler([this](int exitCode) {
                if (terminalWidget_ != nullptr) {
                    terminalWidget_->setExited(exitCode);
                }
            });
            terminalPty_->setFailureHandler([this](const QString& reason) {
                if (terminalWidget_ != nullptr) {
                    terminalWidget_->setExitedWithError(reason);
                }
            });
            connect(terminalWidget_, &TerminalWidget::gridResized, this,
                    [this](int columns, int rows) {
                        if (terminalPty_ != nullptr && terminalPty_->isRunning()) {
                            terminalPty_->resize(columns, rows);
                        }
                    });
        } else {
            terminalProcess_ = new QProcess(terminalDialog_);
            connect(terminalProcess_, &QProcess::readyReadStandardOutput,
                    this, [this] {
                        if (terminalWidget_ != nullptr
                            && terminalProcess_ != nullptr) {
                            terminalWidget_->feed(
                                terminalProcess_->readAllStandardOutput());
                        }
                    });
            connect(terminalProcess_, &QProcess::readyReadStandardError, this,
                    [this] {
                        if (terminalWidget_ != nullptr
                            && terminalProcess_ != nullptr) {
                            terminalWidget_->feed(
                                terminalProcess_->readAllStandardError());
                        }
                    });
            connect(terminalProcess_,
                    qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                    this, [this](int exitCode, QProcess::ExitStatus) {
                        if (terminalWidget_ != nullptr) {
                            terminalWidget_->setExited(exitCode);
                        }
                    });
            connect(terminalProcess_, &QProcess::errorOccurred, this,
                    [this](QProcess::ProcessError) {
                        if (terminalWidget_ != nullptr
                            && terminalProcess_ != nullptr) {
                            terminalWidget_->setExitedWithError(
                                terminalProcess_->errorString());
                        }
                    });
        }

        connect(terminalWidget_, &TerminalWidget::bytesTyped, this,
                [this](const QByteArray& bytes) {
                    if (terminalPty_ != nullptr && terminalPty_->isRunning()) {
                        terminalPty_->write(bytes);
                        return;
                    }
                    if (terminalProcess_ != nullptr
                        && terminalProcess_->state() == QProcess::Running) {
                        terminalProcess_->write(bytes);
                    }
                });
        connect(restartButton, &QPushButton::clicked, this, [this] {
            if (terminalPty_ != nullptr && terminalPty_->isRunning()) {
                terminalPty_->stop();
            }
            if (terminalProcess_ != nullptr
                && terminalProcess_->state() != QProcess::NotRunning) {
                terminalProcess_->kill();
            }
            startEmbeddedTerminal();
        });
        connect(closeButton, &QPushButton::clicked, terminalDialog_,
                &QDialog::reject);
        connect(terminalDialog_, &QDialog::finished, this, [this] {
            if (terminalPty_ != nullptr) {
                terminalPty_->stop();
            }
            if (terminalProcess_ != nullptr
                && terminalProcess_->state() != QProcess::NotRunning) {
                terminalProcess_->terminate();
                if (!terminalProcess_->waitForFinished(300)) {
                    terminalProcess_->kill();
                }
            }
        });
    }
    const bool running = terminalPty_ != nullptr && terminalPty_->isRunning();
    if (!running
        && (terminalProcess_ == nullptr
            || terminalProcess_->state() == QProcess::NotRunning)) {
        startEmbeddedTerminal();
    }
    terminalDialog_->show();
    terminalDialog_->raise();
    terminalDialog_->activateWindow();
}

void MainWindow::startEmbeddedTerminal()
{
    if (terminalWidget_ == nullptr) {
        return;
    }
    terminalWidget_->resetSession();
    const QString workDir = projectRootDirectory().isEmpty()
                                ? QDir::homePath()
                                : projectRootDirectory();
#ifdef Q_OS_WIN
    const bool windowsHost = true;
#else
    const bool windowsHost = false;
#endif
    const QStringList shells = LightCpp::Workbench::Terminal::candidateShells(
        windowsHost, qgetenv("SHELL"));
    if (terminalPty_ != nullptr) {
        if (shells.isEmpty()) {
            terminalWidget_->setExitedWithError(tr("No shell was found."));
            return;
        }
        const LightCpp::Workbench::Terminal::PtyCommand command =
            LightCpp::Workbench::Terminal::shellCommand(shells.first(), false,
                                                       workDir);
        const QSize grid = terminalWidget_->gridSize();
        if (!terminalPty_->start(command, std::max(1, grid.width()),
                                 std::max(1, grid.height()))) {
            terminalWidget_->setExitedWithError(terminalPty_->lastError());
        }
        return;
    }
    if (terminalProcess_ == nullptr) {
        return;
    }
    terminalProcess_->setWorkingDirectory(workDir);
    QString shell = shells.isEmpty() ? QString() : shells.first();
    if (shell.isEmpty()) {
        terminalWidget_->setExitedWithError(tr("No shell was found."));
        return;
    }
    if (!QFileInfo(shell).isAbsolute()) {
        shell = QStandardPaths::findExecutable(shell);
    }
    if (shell.isEmpty()) {
        terminalWidget_->setExitedWithError(tr("No shell was found."));
        return;
    }
    const LightCpp::Workbench::Terminal::PtyCommand command =
        LightCpp::Workbench::Terminal::shellCommand(shell, false, workDir);
    terminalProcess_->start(command.program, command.arguments);
}

void MainWindow::showTestRunnerPanel()
{
    if (testRunnerDialog_ == nullptr) {
        testRunnerDialog_ = new QDialog(this);
        testRunnerDialog_->setWindowTitle(tr("Test Runner & Coverage"));
        testRunnerDialog_->resize(920, 620);
        auto* layout = new QVBoxLayout(testRunnerDialog_);
        layout->setContentsMargins(0, 0, 0, 0);
        testRunnerPanel_ = new TestExplorerPanel(testRunnerDialog_);
        layout->addWidget(testRunnerPanel_);
        connect(testRunnerPanel_, &TestExplorerPanel::failureActivated, this,
                [this](const QString& file, int line) {
                    jumpToLocation(file, qMax(0, line - 1), 0, false);
                });
        connect(testRunnerPanel_, &TestExplorerPanel::logLine, this,
                [this](const QString& text) {
                    if (outputPanel_ != nullptr) {
                        outputPanel_->appendProgramOutput(text);
                    }
                });
    }
    const QString root = projectRootDirectory();
    const QString buildDir =
        root.isEmpty() ? QString() : QDir(root).filePath(QStringLiteral("build"));
    testRunnerPanel_->setProject(projectPath_, buildDir);
    testRunnerDialog_->show();
    testRunnerDialog_->raise();
    testRunnerDialog_->activateWindow();
}

void MainWindow::showDebugViewsPanel()
{
    if (debugViewsDialog_ == nullptr) {
        debugViewsModel_ = new LightCpp::App::Debug::DebugViewsModel(this);
        debugBreakpointModel_ = new LightCpp::App::Debug::BreakpointModel();
        debugViewsModel_->setCommandSink([this](const QString& cmd) {
            if (debugger_ != nullptr && debugger_->isRunning()) {
                debugger_->writeCommand(cmd);
            }
        });
        if (debugger_ != nullptr) {
            connect(debugger_, &LightCpp::App::DebuggerController::rawLine, this,
                    [this](const QString& line) {
                        if (debugViewsModel_ != nullptr
                            && debugger_->backend()
                                   == LightCpp::App::DebuggerController::Backend::Gdb) {
                            debugViewsModel_->observeLine(line);
                        }
                    });
            connect(debugger_, &LightCpp::App::DebuggerController::logLine, this,
                    [this](const QString& line) {
                        if (debugViewsModel_ != nullptr
                            && debugger_->backend()
                                   != LightCpp::App::DebuggerController::Backend::Gdb) {
                            debugViewsModel_->observeLine(line);
                        }
                    });
        }
        debugViewsDialog_ = new QDialog(this);
        debugViewsDialog_->setWindowTitle(tr("Debug Inspection Views"));
        debugViewsDialog_->resize(960, 620);
        auto* layout = new QVBoxLayout(debugViewsDialog_);
        layout->setContentsMargins(0, 0, 0, 0);
        debugViewsPanel_ = new DebugViewsPanel(
            debugger_, debugViewsModel_, debugBreakpointModel_, debugViewsDialog_);
        layout->addWidget(debugViewsPanel_);
        connect(debugViewsPanel_, &DebugViewsPanel::locationActivated, this,
                [this](const QString& file, int line) {
                    jumpToLocation(file, qMax(0, line - 1), 0, false);
                });
        connect(debugViewsPanel_, &DebugViewsPanel::message, this,
                [this](const QString& text) {
                    if (outputPanel_ != nullptr) {
                        outputPanel_->appendDebugOutput(text);
                    }
                });
    }
    if (debugger_ != nullptr) {
        const auto b = debugger_->backend();
        debugViewsModel_->setBackend(
            b == LightCpp::App::DebuggerController::Backend::Gdb
                ? LightCpp::App::Debug::Backend::Gdb
            : b == LightCpp::App::DebuggerController::Backend::Lldb
                ? LightCpp::App::Debug::Backend::Lldb
            : b == LightCpp::App::DebuggerController::Backend::Cdb
                ? LightCpp::App::Debug::Backend::Cdb
                : LightCpp::App::Debug::Backend::Unknown);
        if (debugger_->isRunning()) {
            debugViewsPanel_->sessionStarted();
        }
    }
    debugViewsPanel_->refreshBreakpoints();
    debugViewsDialog_->show();
    debugViewsDialog_->raise();
    debugViewsDialog_->activateWindow();
}
