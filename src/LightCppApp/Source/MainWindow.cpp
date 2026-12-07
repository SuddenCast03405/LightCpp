// MainWindow — IDE shell implementation.

#include "LightCpp/App/MainWindow.hpp"
#include "LightCpp/App/AnalysisPanel.hpp"
#include "LightCpp/App/BatchFormatter.hpp"
#include "LightCpp/App/CodeEditor.hpp"
#include "LightCpp/App/CompileDatabase.hpp"
#include "LightCpp/App/CppSyntaxHighlighter.hpp"
#include "LightCpp/App/CodeFormatter.hpp"
#include "LightCpp/App/CommandPalette.hpp"
#include "LightCpp/App/ConsoleDecoder.hpp"
#include "LightCpp/App/DefaultSettings.hpp"
#include "LightCpp/App/FileExplorer.hpp"
#include "LightCpp/App/FindBar.hpp"
#include "LightCpp/App/GitBranchDialog.hpp"
#include "LightCpp/App/GitClient.hpp"
#include "LightCpp/App/OutputPanel.hpp"
#include "LightCpp/App/LspLocationsDialog.hpp"
#include "LightCpp/App/MarkdownPreviewDialog.hpp"
#include "LightCpp/App/ProjectSearchDialog.hpp"
#include "LightCpp/App/LanguageServerClient.hpp"
#include "LightCpp/App/LibClangCompleter.hpp"
#include "LightCpp/App/MsvcToolchain.hpp"
#include "LightCpp/App/SettingsDialog.hpp"
#include "LightCpp/App/StartupPage.hpp"
#include "LightCpp/App/TerminalLaunch.hpp"
#include "LightCpp/App/TestExplorerPanel.hpp"
#include "LightCpp/App/TextColumns.hpp"
#include "LightCpp/App/ToolchainPaths.hpp"
#include "LightCpp/Plugin/PluginPaths.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"
#include "LightCpp/Project/CompilerDiagnostics.hpp"

#include "LightCpp/Text/Converter.hpp"
#include "LightCpp/Text/Encoding.hpp"
#include "LightCpp/Settings/SettingsJson.hpp"
#include "LightCpp/Text/TextFile.hpp"

#include "LightCpp/Lua/LuaPluginHost.hpp"

#include "LightCpp/Project/FolderContents.hpp"

#include <algorithm>
#include <functional>


#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QGroupBox>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QScrollArea>
#include <QToolButton>
#include <QFileDialog>
#include <QFormLayout>
#include <QDir>
#include <QDirIterator>
#include <QDateTime>
#include <QFileInfo>
#include <QLibrary>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QMenu>
#include <QUrl>
#include <QImageReader>
#include <QInputDialog>
#include <QLabel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QDockWidget>
#include <QMenuBar>
#include <QMetaType>
#include <QMessageBox>
#include <QPushButton>
#include <QPair>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QSet>
#include <QSplitter>
#include <QStandardPaths>
#include <QSpinBox>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTabBar>
#include <QTextEdit>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextCursor>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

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
    const QString bin = ToolchainPaths::mingwBin();
    if (bin.isEmpty()) {
        // No toolchain was found at all, so there is no "next to the
        // compilers" to speak of.
        return QCoreApplication::translate(
            "MainWindow", "clang-format was not found on PATH.");
    }
    return QCoreApplication::translate(
               "MainWindow",
               "clang-format was not found next to the compilers (%1) or on "
               "PATH.")
        .arg(bin);
}

/// How long the editor stays idle before the new text is pushed to the
/// language server (ms). 300ms keeps up with fast typing without spamming
/// clangd on every keystroke.
constexpr int kLintDebounceMs = 300;

/// How long a single child process may hold up a window close (ms). The four
/// processes are killed at once, so this is the whole sweep's budget, not a
/// per-process cost that adds up (see App::stopProcesses).
constexpr int kChildProcessShutdownMs = 2000;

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

/// Determine a human-readable language label from the file extension.
QString languageFromSuffix(const QString& path)
{
    const QString suf = QFileInfo(path).suffix().toLower();
    static const QHash<QString, QString> map = {
        {"cpp", "C++"}, {"cc", "C++"}, {"cxx", "C++"}, {"hpp", "C++"},
        {"h", "C/C++ Header"}, {"c", "C"},   {"ui", "Qt UI"},
        {"pro", "QMake"},      {"txt", "Text"}, {"md", "Markdown"},
        {"cmake", "CMake"},    {"py", "Python"}, {"lua", "Lua"},
        {"json", "JSON"},      {"xml", "XML"},
    };
    return map.value(suf, suf.isEmpty() ? QStringLiteral("Plain") : suf.toUpper());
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
    // Slot 1: local ANSI code page, displayed as "ANSI (<name>)".
    list.append({localAnsiDisplayName(), localAnsiEncoding()});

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
        if (e == list[1].encoding) continue;
        tail.append({QString::fromLatin1(toName(e)), e});
    }
    std::sort(tail.begin(), tail.end(),
              [](const ComboEntry& a, const ComboEntry& b) {
                  return a.display.compare(b.display, Qt::CaseInsensitive) < 0;
              });
    list.append(tail);
    return list;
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
    , outputPanel_(new OutputPanel(this))
    , encodingCombo_(new QComboBox(this))
    , statusCursor_(new QLabel(this))
    , statusLanguage_(new QLabel(this))
    , statusFile_(new QLabel(this))
    , statusGit_(new QLabel(this))
    , lsp_(new LightCpp::App::LanguageServerClient(
          ToolchainPaths::clangdPath(),
          QDir(QDir::currentPath()).absolutePath(), this))
    , lintDebounceTimer_(new QTimer(this))
{
    setWindowTitle(QStringLiteral("LightC++"));
    setWindowIcon(QIcon::fromTheme(QStringLiteral("accessories-text-editor")));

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

    // The left-most activity bar, VSCode style: vertical tabs on the west
    // edge, one page each for the Explorer, Git and plugin management.
    sideTabs_ = new QTabWidget(this);
    sideTabs_->setObjectName(QStringLiteral("sideTabs"));
    sideTabs_->setTabPosition(QTabWidget::West);
    sideTabs_->setDocumentMode(true);
    // Every page gets a stable objectName: plugins address panels by
    // `side.<objectName>` (see IdeServices::setPanelVisible), and a page
    // without one could never be addressed at all.
    sideTabs_->addTab(fileExplorer_, tr("Explorer"));
    sideTabs_->widget(sideTabs_->count() - 1)
        ->setObjectName(QStringLiteral("explorer"));
    sideTabs_->addTab(createGitPlaceholder(), tr("Git"));  // names itself
    sideTabs_->addTab(createOutlinePanel(), tr("Outline"));
    sideTabs_->widget(sideTabs_->count() - 1)
        ->setObjectName(QStringLiteral("outline"));
    sideTabs_->addTab(createPluginPanel(), tr("Plugins"));  // names itself

    mainSplitter_ = new QSplitter(Qt::Horizontal, this);
    QSplitter* mainSplitter = mainSplitter_;
    mainSplitter->setChildrenCollapsible(false);  // panels can't be dragged shut

    // The editor area wraps the tab pages plus the find/replace bar, so the
    // bar can slide in under the tabs without moving the splitters.
    auto* editorArea = new QWidget(this);
    auto* editorLayout = new QVBoxLayout(editorArea);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(0);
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

    mainSplitter->addWidget(sideTabs_);
    mainSplitter->addWidget(editorArea);
    mainSplitter->setStretchFactor(0, 0);
    mainSplitter->setStretchFactor(1, 1);
    mainSplitter->setSizes({260, 1020});

    outerSplitter_ = new QSplitter(Qt::Vertical, this);
    QSplitter* outerSplitter = outerSplitter_;
    outerSplitter->setChildrenCollapsible(false);
    outerSplitter->addWidget(mainSplitter);
    outerSplitter->addWidget(outputPanel_);
    outerSplitter->setStretchFactor(0, 1);
    outerSplitter->setStretchFactor(1, 0);
    outerSplitter->setSizes({600, 190});

    fileExplorer_->setMinimumWidth(160);
    sideTabs_->setMinimumWidth(160);
    outputPanel_->setMinimumHeight(80);

    setCentralWidget(outerSplitter);

    createActions();
    createMenuBar();
    createToolBar();
    createStatusBar();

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
        // Open the documents that are already in tabs. Use lintPath so
        // unsaved (untitled) buffers get their virtual path pushed too.
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                const QString lintPath = ed->lintPath();
                if (isCppLikeFile(lintPath)) {
                    lsp_->openDocument(lintPath, languageIdForFile(lintPath),
                                       ed->toPlainText());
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
    connect(lsp_, &LightCpp::App::LanguageServerClient::rawResponseReady,
            this, [this](int requestId, const QString& method,
                         const QJsonValue& result) {
        if (method == QLatin1String("textDocument/semanticTokens/full")) {
            if (requestId != latestSemanticTokensRequestId_) {
                return;  // a newer request is already in flight
            }
            applySemanticTokens(semanticTokensFilePath_, result);
            return;
        }
        if (method == QLatin1String("textDocument/documentSymbol")) {
            if (requestId != classBrowserRequestId_
                || classBrowserDock_ == nullptr || !classBrowserDock_->isVisible()) {
                return;
            }
            applyClassBrowser(classBrowserFilePath_, result);
            return;
        }
        if (method == QLatin1String("textDocument/hover")) {
            const auto pendingIt = pendingHovers_.find(requestId);
            if (pendingIt == pendingHovers_.end()) {
                return;  // a request we never made, or one already retired
            }
            const PendingHover target = pendingIt.value();
            pendingHovers_.erase(pendingIt);
            if (target.editor.isNull()) {
                return;  // the tab that asked is gone
            }
            const LightCpp::Workbench::Lsp::HoverInfo hover =
                LightCpp::Workbench::Lsp::parseHover(result);
            if (hover.isEmpty()) {
                return;  // nothing to say here is not an error
            }
            target.editor->showHoverInfo(target.position, formatHoverTooltip(hover));
        }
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
    connect(lsp_, &LightCpp::App::LanguageServerClient::serverFailed,
            this, [this](const QString& message) {
        appendServerProcessLog(tr("language server error: %1").arg(message));
        // Surface the reason instead of leaving the user with a silent pane.
        outputPanel_->showChannel(serverProcessLogChannel());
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
    // The view model taps the same byte stream and issues its own queries;
    // tokens come from the controller so the two numbering sequences cannot
    // collide inside one session.
    debugViews_ = new LightCpp::App::Debug::DebugViewsModel(this);
    debugViews_->setCommandSink([this](const QString& command) {
        debugger_->writeCommand(command);
    });
    debugPanel_ = new DebugViewsPanel(debugger_, debugViews_, &breakpoints_, this);
    // The activity bar keeps its order: Explorer, Git, Outline, Plugins, Debug.
    sideTabs_->addTab(debugPanel_, tr("Debug"));
    sideTabs_->widget(sideTabs_->count() - 1)
        ->setObjectName(QStringLiteral("debug"));
    connect(debugger_, &LightCpp::App::DebuggerController::rawLine,
            debugViews_, &LightCpp::App::Debug::DebugViewsModel::observeLine);
    connect(debugPanel_, &DebugViewsPanel::locationActivated,
            this, [this](const QString& file, int line) {
        jumpToLocation(file, line, 0);
    });
    connect(debugPanel_, &DebugViewsPanel::message, this, [this](const QString& text) {
        outputPanel_->appendDebugOutput(text);
    });
    connect(debugger_, &LightCpp::App::DebuggerController::logLine,
            outputPanel_, &OutputPanel::appendDebugOutput);
    connect(debugger_, &LightCpp::App::DebuggerController::targetOutput,
            outputPanel_, &OutputPanel::appendDebugOutput);
    connect(debugger_, &LightCpp::App::DebuggerController::started, this, [this] {
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        outputPanel_->setDebuggerInputEnabled(true);
        const auto backend =
            debugger_->backend() == LightCpp::App::DebuggerController::Backend::Gdb
                ? LightCpp::App::Debug::Backend::Gdb
                : debugger_->backend() == LightCpp::App::DebuggerController::Backend::Lldb
                      ? LightCpp::App::Debug::Backend::Lldb
                      : LightCpp::App::Debug::Backend::Cdb;
        debugViews_->setBackend(backend);
        debugViews_->setTokenAllocator([this] { return debugger_->allocateMiToken(); });
        debugPanel_->sessionStarted();
        applySymbolSettings();
        updateRunActionStates();
    });
    connect(debugger_, &LightCpp::App::DebuggerController::paused,
            this, &MainWindow::onDebugPaused);
    connect(debugger_, &LightCpp::App::DebuggerController::stopped, this, [this] {
        outputPanel_->setDebuggerInputEnabled(false);
        onDebuggerStopped();
    });

    // --- test explorer (§十) ---
    // It lives beside the debugger because both watch a build product run:
    // the panel owns the QProcess, the library owns every parser.
    testPanel_ = new TestExplorerPanel(this);
    sideTabs_->addTab(testPanel_, tr("Tests"));
    sideTabs_->widget(sideTabs_->count() - 1)
        ->setObjectName(QStringLiteral("tests"));
    connect(testPanel_, &TestExplorerPanel::failureActivated,
            this, [this](const QString& file, int line) {
        jumpToLocation(file, line, 0);
    });
    connect(testPanel_, &TestExplorerPanel::logLine, this, [this](const QString& text) {
        outputPanel_->appendBuildOutput(text);
    });

    // --- static analysis (§七) ---
    analysisPanel_ = new AnalysisPanel(this);
    sideTabs_->addTab(analysisPanel_, tr("Analysis"));
    sideTabs_->widget(sideTabs_->count() - 1)
        ->setObjectName(QStringLiteral("analysis"));
    connect(analysisPanel_, &AnalysisPanel::findingActivated,
            this, [this](const QString& file, int line) {
        jumpToLocation(file, line, 0);
    });
    connect(analysisPanel_, &AnalysisPanel::message, this, [this](const QString& text) {
        outputPanel_->appendBuildOutput(text);
    });

    // --- connections ---
    connect(tabWidget_, &QTabWidget::tabCloseRequested,
            this, &MainWindow::onCloseTab);
    connect(fileExplorer_, &FileExplorer::fileActivated,
            this, &MainWindow::onFileActivated);
    // Right-click "Format This Folder" in the Explorer.
    connect(fileExplorer_, &FileExplorer::formatFolderRequested,
            this, &MainWindow::formatFolder);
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
        if (ptySessionRunning()) {
            ptySession_->write(text.toLocal8Bit() + QByteArray("\r\n"));
            return;
        }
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
            statusLanguage_->setText(languageFromSuffix(ed->filePath()));
            statusFile_->setText(ed->filePath().isEmpty()
                                 ? QStringLiteral("Untitled") : ed->filePath());
            updateEncodingCombo(ed);
            updateEolCombo(ed);
            onCursorPositionChanged();
            requestOutline();  // outline follows the active tab
            // The class browser describes one document, so it has to follow
            // the tab too — otherwise it silently keeps showing the classes
            // of the file you just left.
            if (classBrowserDock_ != nullptr && classBrowserDock_->isVisible()) {
                requestClassBrowser(ed->lintPath());
            }
        } else {
            statusLanguage_->clear();
            statusFile_->clear();
            statusCursor_->clear();
            updateEolCombo(nullptr);
        }
        updateEditActions();
    });

    resize(1280, 800);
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

    // Syntax checking follows languageService.clangd.enabledByDefault; the
    // Tools menu entry stays checkable so it can still be switched off.
    actSyntaxCheck_->setChecked(clangdEnabledByDefault_);

    // Load C++ plugins and Lua scripts once, before the window shows: they
    // may customize menus (the zh-cn language pack does) and they fill the
    // plugin management panel.
    loadPlugins();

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
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Missing compilers"),
        tr("The default kit's compiler(s) cannot be found:\n%1\n\n"
           "Open the settings to change it?")
            .arg(missing.join(QLatin1Char('\n'))),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (answer == QMessageBox::Yes) {
        onSettings();
    }
}

MainWindow::~MainWindow()
{
    // Plugins may hold state tied to the window (Lua states with callbacks,
    // cached widget pointers): shut them down while every widget is alive,
    // not from inside the QObject teardown.
    if (pluginManager_ != nullptr) {
        pluginManager_->shutdownPlugins();
    }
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
                                    const QStringList& pendingDeletes)
{
    const QString path =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("preferences.json"));
    // Surgical update: read the document, replace only the "plugins" key of
    // the preferences document, leave everything else exactly as it is.
    // The file may be a single document or an array of documents.
    const QJsonDocument doc = QJsonDocument::fromJson(readDocumentBytes(path));
    const auto apply = [](const QJsonObject& obj, const QStringList& dis,
                          const QStringList& pend) {
        QJsonArray disabledArr;
        for (const QString& p : dis) {
            disabledArr.append(p);
        }
        QJsonArray pendingArr;
        for (const QString& p : pend) {
            pendingArr.append(p);
        }
        QJsonObject plugins;
        plugins.insert(QStringLiteral("disabled"), disabledArr);
        plugins.insert(QStringLiteral("pendingDeletes"), pendingArr);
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
                arr[i] = apply(obj, disabled, pendingDeletes);
            }
        }
        return save(QJsonDocument(arr));
    }
    if (doc.isObject()) {
        return save(QJsonDocument(apply(doc.object(), disabled,
                                        pendingDeletes)));
    }
    // No usable document yet: create a minimal preferences document.
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("preferences"));
    return save(QJsonDocument(apply(obj, disabled, pendingDeletes)));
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
    StartupPage* page = startupTab_;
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

    const QString sessionPath =
        LightCpp::Settings::SettingsStore::baseConfigDirectory()
        + QStringLiteral("/session.json");
    QDir().mkpath(
        LightCpp::Settings::SettingsStore::baseConfigDirectory());
    LightCpp::Settings::SettingsStore::writeDocument(
        sessionPath, QJsonDocument(obj));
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

bool MainWindow::isProjectDescriptorPath(const QString& path)
{
    const QFileInfo info(path);
    if (info.fileName().compare(QStringLiteral("CMakeLists.txt"),
                                Qt::CaseInsensitive) == 0) {
        return true;
    }
    // In step with FolderContents' descriptor search: the formats the
    // project-backend plugins claim.
    const QString suffix = info.suffix().toLower();
    return suffix == QLatin1String("dev") || suffix == QLatin1String("vcxproj")
        || suffix == QLatin1String("vcproj") || suffix == QLatin1String("dsw")
        || suffix == QLatin1String("dsp");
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


bool MainWindow::persistPreferenceSection(const QString& key,
                                          const QJsonValue& section)
{
    const QString path =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("preferences.json"));
    const QJsonDocument doc = QJsonDocument::fromJson(readDocumentBytes(path));
    const auto apply = [&key, &section](const QJsonObject& obj) {
        QJsonObject out = obj;
        out.insert(QStringLiteral("type"), QStringLiteral("preferences"));
        out.insert(key, section);
        return out;
    };
    const auto save = [this, &path](const QJsonDocument& document) {
        const bool ok =
            LightCpp::Settings::SettingsStore::writeDocument(path, document);
        if (ok && settings_ != nullptr) {
            // Reload so the in-memory model agrees with the file: the next
            // symbolSettings() call reads from the store, and a stale store
            // would silently undo the edit at the next session start.
            settings_->reload();
        }
        return ok;
    };
    if (doc.isArray()) {
        QJsonArray arr = doc.array();
        bool replaced = false;
        for (int i = 0; i < arr.size(); ++i) {
            const QJsonObject obj = arr.at(i).toObject();
            if (obj.value(QStringLiteral("type")).toString()
                == QLatin1String("preferences")) {
                arr[i] = apply(obj);
                replaced = true;
            }
        }
        if (!replaced) {
            arr.append(apply(QJsonObject()));
        }
        return save(QJsonDocument(arr));
    }
    if (doc.isObject()) {
        return save(QJsonDocument(apply(doc.object())));
    }
    return save(QJsonDocument(apply(QJsonObject())));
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
        removeWidgetTexts(QFileInfo(normalized).completeBaseName());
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
    persistPluginLists(disabled, prefs.pendingPluginDeletes);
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
    persistPluginLists(disabled, prefs.pendingPluginDeletes);

    // A Lua plugin comes back right away: load and register it now.
    if (relPath.startsWith(QLatin1String("lua/"), Qt::CaseInsensitive)
        && pluginManager_ != nullptr) {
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
        persistPluginLists(prefs.disabledPlugins, pending);
        outputPanel_->appendPluginOutput(
            tr("Plugin file is locked — it will be deleted on the next "
               "start: %1")
                .arg(relPath));
    } else {
        persistPluginLists(prefs.disabledPlugins, pending);
        outputPanel_->appendPluginOutput(
            tr("Plugin uninstalled: %1").arg(relPath));
    }
    if (wasLoaded) {
        const QString stem = QFileInfo(normalized).completeBaseName();
        removePluginCommands(stem);
        removeWidgetTexts(stem);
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
        persistPluginLists(prefs.disabledPlugins, stillPending);
    }

    // Split the disable list by kind: shared plugins match by bare file
    // name, Lua scripts by their file name inside the lua/ subdirectory.
    QStringList disabledCpp;
    QStringList disabledLua;
    for (const QString& rel : prefs.disabledPlugins) {
        if (rel.startsWith(QLatin1String("lua/"), Qt::CaseInsensitive)) {
            disabledLua.append(rel.mid(4));
        } else {
            disabledCpp.append(rel);
        }
    }

    for (const QString& error :
         pluginManager_->loadSharedPlugins(pluginDir, this, disabledCpp)) {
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
    // The language server may already have been started from the settings
    // before the plugins were loaded; re-resolve its launch so the engine
    // plugin (clang-core / ccls) owns the command line. Restarting a running
    // server is the only way to apply the new launch, and it is the same
    // restart the settings path performs when the server changes.
    refreshLanguageServerLaunch();
    if (lsp_ != nullptr && (lsp_->isRunning() || lsp_->isStarting())) {
        lsp_->stop();
        if (actSyntaxCheck_ != nullptr && actSyntaxCheck_->isChecked()) {
            lsp_->start();
        }
    }
    refreshPluginPanel();
}

QWidget* MainWindow::createGitPlaceholder()
{
    // Kept as the factory the side bar calls; the body builds the real panel.
    // The name stays because a plugin may address the widget by its
    // objectName, and `sideGitPanel` is part of that contract.
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("sideGitPanel"));
    buildGitPanel(panel);
    return panel;
}

void MainWindow::buildGitPanel(QWidget* panel)
{
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Header: branch · ahead/behind. One line, because this is a side bar and
    // the same information is already in the status bar in full.
    auto* header = new QWidget(panel);
    header->setObjectName(QStringLiteral("gitPanelHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(8, 6, 8, 6);
    gitPanelBranch_ = new QLabel(tr("No repository"), header);
    gitPanelBranch_->setObjectName(QStringLiteral("gitPanelBranch"));
    gitPanelBranch_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    headerLayout->addWidget(gitPanelBranch_, 1);
    auto* refreshButton = new QToolButton(header);
    refreshButton->setObjectName(QStringLiteral("gitPanelRefresh"));
    refreshButton->setText(tr("Refresh"));
    refreshButton->setToolTip(tr("Re-read the repository status"));
    refreshButton->setAutoRaise(true);
    connect(refreshButton, &QToolButton::clicked, this, [this] {
        if (git_ != nullptr) {
            gitStatusWantsFileList_ = true;
            git_->refreshStatus();
        }
    });
    headerLayout->addWidget(refreshButton, 0);
    layout->addWidget(header);

    const auto makeTree = [panel](const QString& title) {
        auto* group = new QGroupBox(title, panel);
        auto* groupLayout = new QVBoxLayout(group);
        groupLayout->setContentsMargins(4, 4, 4, 4);
        auto* tree = new QTreeWidget(group);
        tree->setHeaderHidden(true);
        tree->setRootIsDecorated(false);
        tree->setUniformRowHeights(true);
        tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        groupLayout->addWidget(tree);
        return std::make_pair(group, tree);
    };

    auto [stagedGroup, stagedTree] =
        makeTree(tr("Staged changes"));
    gitPanelStaged_ = stagedTree;
    gitPanelStaged_->setObjectName(QStringLiteral("gitPanelStaged"));
    layout->addWidget(stagedGroup);

    auto [changesGroup, changesTree] =
        makeTree(tr("Changes"));
    gitPanelChanges_ = changesTree;
    gitPanelChanges_->setObjectName(QStringLiteral("gitPanelChanges"));
    layout->addWidget(changesGroup, 1);

    // Double-click opens the file; the diff is a menu entry rather than the
    // default because "look at this file" is what a change list is for.
    for (QTreeWidget* tree : {gitPanelStaged_, gitPanelChanges_}) {
        connect(tree, &QTreeWidget::itemDoubleClicked, this,
                [this](QTreeWidgetItem* item, int) {
            if (item == nullptr) {
                return;
            }
            const QString path = item->data(0, Qt::UserRole).toString();
            if (!path.isEmpty()) {
                openFileInTab(path);
            }
        });
        connect(tree, &QTreeWidget::customContextMenuRequested, this,
                [this, tree](const QPoint& point) {
            QTreeWidgetItem* item = tree->itemAt(point);
            const QString path =
                item != nullptr ? item->data(0, Qt::UserRole).toString() : QString();
            QMenu menu(this);
            QAction* stage = nullptr;
            QAction* unstage = nullptr;
            if (tree == gitPanelStaged_) {
                unstage = menu.addAction(tr("Unstage"));
            } else {
                stage = menu.addAction(tr("Stage"));
            }
            QAction* diff = menu.addAction(tr("Show Diff"));
            QAction* blame = menu.addAction(tr("Blame"));
            QAction* resolve = menu.addAction(tr("Resolve Conflicts..."));
            QAction* chosen = menu.exec(tree->mapToGlobal(point));
            if (chosen == nullptr) {
                return;
            }
            if (path.isEmpty()) {
                return;
            }
            if (chosen == stage) {
                git_->run({QStringLiteral("add"), QStringLiteral("--"), path},
                          tr("git add"));
            } else if (chosen == unstage) {
                git_->run({QStringLiteral("restore"), QStringLiteral("--staged"),
                           QStringLiteral("--"), path},
                          tr("git restore --staged"));
            } else if (chosen == diff) {
                git_->run({QStringLiteral("diff"), QStringLiteral("--"), path},
                          tr("git diff"));
            } else if (chosen == blame) {
                openFileInTab(path);
                showBlameForActiveFile();
            } else if (chosen == resolve) {
                openConflictResolution(path);
            }
        });
    }

    refreshGitPanel(LightCpp::Project::GitStatusSummary{});
}

void MainWindow::refreshGitPanel(const LightCpp::Project::GitStatusSummary& summary)
{
    if (gitPanelStaged_ == nullptr || gitPanelChanges_ == nullptr) {
        return;
    }
    gitPanelStaged_->clear();
    gitPanelChanges_->clear();

    if (gitPanelBranch_ != nullptr) {
        if (summary.branch.isEmpty() && !summary.detached
            && summary.entries.isEmpty()) {
            gitPanelBranch_->setText(tr("No repository"));
        } else {
            gitPanelBranch_->setText(summary.label());
        }
    }

    // Resolve against the repository root git itself reports: paths in the
    // status output are repository-relative, and joining them to the working
    // directory (which may be a subdirectory) would point at nothing.
    const QString root = git_ != nullptr ? git_->workingDirectory() : QString();
    const auto addEntry = [&root](QTreeWidget* tree,
                                  const LightCpp::Project::GitEntry& entry) {
        auto* item = new QTreeWidgetItem(tree);
        const QString status =
            QStringLiteral("%1%2").arg(entry.indexStatus).arg(entry.workTreeStatus)
                .trimmed();
        item->setText(0, QStringLiteral("%1  %2").arg(status, entry.path));
        // The full path is what "open the file" needs; keep it off the label
        // so a deep tree does not turn the panel into a horizontal scroller.
        const QString absolute =
            entry.path.startsWith(QLatin1Char('/'))
                ? entry.path
                : QDir(root).filePath(QDir::fromNativeSeparators(entry.path));
        item->setData(0, Qt::UserRole, absolute);
        item->setToolTip(0, absolute);
        if (entry.isUntracked()) {
            item->setForeground(0, QBrush(QColor(0x2E, 0x8B, 0x57)));
        }
    };
    for (const LightCpp::Project::GitEntry& entry : summary.entries) {
        // X is the index, Y the working tree: a file can appear in both lists
        // (staged edit plus a further unstaged one), which is exactly what git
        // status shows and what the two lists are for.
        if (entry.indexStatus != u' ' && entry.indexStatus != u'?') {
            addEntry(gitPanelStaged_, entry);
        }
        if (entry.workTreeStatus != u' ' || entry.isUntracked()) {
            addEntry(gitPanelChanges_, entry);
        }
    }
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
    pluginList_->setSpacing(2);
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
        layout->setContentsMargins(10, 8, 10, 8);
        layout->setSpacing(5);
        const std::optional<LightCpp::Plugin::PluginManager::Loaded> entry =
            loadedFor(c);
        if (!c.lua && c.disabled && entry.has_value()) {
            needsRestart = true;
        }
        auto* nameLabel =
            new QLabel(entry.has_value() ? entry->name : c.fileName, row);
        nameLabel->setStyleSheet(QStringLiteral("font-weight: bold;"));
        if (c.disabled) {
            QFont italic = nameLabel->font();
            italic.setItalic(true);
            nameLabel->setFont(italic);
        }
        layout->addWidget(nameLabel);

        // The tag chips: publisher (when declared), version, the kind the
        // plugin's code came from, and the state for unloaded entries.
        auto* tags = new QHBoxLayout;
        tags->setSpacing(4);
        const auto addChip = [&tags, row](const QString& text,
                                          const QColor& background) {
            auto* chip = new QLabel(text, row);
            chip->setStyleSheet(
                QStringLiteral("background: %1; color: white;"
                               "border-radius: 7px; padding: 1px 8px;"
                               "font-size: 11px;")
                    .arg(background.name()));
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
        tags->addStretch(1);
        layout->addLayout(tags);

        // Actions. Disable is only offered for running plugins; Enable only
        // for disabled ones; Uninstall always.
        auto* actions = new QHBoxLayout;
        actions->setSpacing(6);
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
            actions->addWidget(toggle);
        }
        auto* uninstall = new QPushButton(tr("Uninstall"), row);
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
    const QString name = QFileInfo(lsp_->serverPath()).fileName().toLower();
    if (name.contains(QLatin1String("ccls"))) {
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

QString MainWindow::actionShortcut(const QString& id) const
{
    const QAction* action = findNamedAction(id);
    return action != nullptr ? action->shortcut().toString(QKeySequence::PortableText)
                             : QString();
}

void MainWindow::setActionShortcut(const QString& id, const QString& sequence)
{
    QAction* action = findNamedAction(id);
    if (action == nullptr) {
        log(tr("Plugin: no action named %1").arg(id));
        return;
    }
    if (sequence.isEmpty()) {
        action->setShortcut(QKeySequence());
        return;
    }
    const QKeySequence parsed(sequence);
    // isEmpty() is not the test it looks like: QKeySequence("nonsense") and
    // QKeySequence("Ctrl+") both parse to a one-key sequence that serialises
    // back to nothing, so accepting them would look like a successful rebind
    // that silently bound no key. Only a sequence that round-trips is real.
    if (parsed.isEmpty()
        || parsed.toString(QKeySequence::PortableText).isEmpty()) {
        log(tr("Plugin: %1 is not a key sequence").arg(sequence));
        return;
    }
    action->setShortcut(parsed);
}

QString MainWindow::actionToolTip(const QString& id) const
{
    const QAction* action = findNamedAction(id);
    return action != nullptr ? action->toolTip() : QString();
}

void MainWindow::setActionToolTip(const QString& id, const QString& text)
{
    // An empty `text` does not clear the tooltip: QAction treats an empty one
    // as unset and regenerates it from the action's text and shortcut. That is
    // Qt's behaviour, not something to paper over — the interface says so.
    if (QAction* action = findNamedAction(id)) {
        action->setToolTip(text);
    } else {
        log(tr("Plugin: no action named %1").arg(id));
    }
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

QMenu* MainWindow::findNamedMenu(const QString& id) const
{
    for (QMenu* menu : findChildren<QMenu*>()) {
        if (menu->objectName() == id) {
            return menu;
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
    const CodeEditor* editor = currentEditor();
    return editor == nullptr ? QString() : editor->filePath();
}

QString MainWindow::editorText() const
{
    const CodeEditor* editor = currentEditor();
    return editor == nullptr ? QString() : editor->toPlainText();
}

void MainWindow::setEditorText(const QString& text)
{
    if (CodeEditor* editor = currentEditor()) {
        editor->setPlainText(text);
    }
}

void MainWindow::insertAtCursor(const QString& text)
{
    if (CodeEditor* editor = currentEditor()) {
        editor->textCursor().insertText(text);
    }
}

void MainWindow::gotoLine(int line)
{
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

void MainWindow::setActionIcon(const QString& id, const QString& iconFile)
{
    QAction* action = findNamedAction(id);
    if (action == nullptr) {
        log(tr("Plugin: no action named %1").arg(id));
        return;
    }
    // Snapshot the current icon before the first rewrite. Built-in actions
    // carry QIcon::fromTheme() icons, which cannot be rebuilt from a path —
    // without this snapshot restoreActionIcon() would have nothing to put
    // back and a disabled plugin would leave the toolbar blank.
    if (!pluginIconSnapshot_.contains(id)) {
        pluginIconSnapshot_.insert(id, action->icon());
    }
    if (iconFile.isEmpty()) {
        action->setIcon(QIcon());
        return;
    }
    // Plugins pass a path relative to their own directory; the Lua host
    // resolves it before calling, but a C++ plugin may pass it raw. Either
    // way a missing file yields a null icon, which QAction renders as "no
    // icon", never as a crash.
    const QIcon icon(iconFile);
    if (icon.isNull()) {
        log(tr("Plugin: cannot read icon %1 for action %2")
                .arg(iconFile, id));
        return;
    }
    action->setIcon(icon);
}

void MainWindow::restoreActionIcon(const QString& id)
{
    const auto it = pluginIconSnapshot_.constFind(id);
    if (it == pluginIconSnapshot_.constEnd()) {
        return;  // no plugin ever changed this action's icon
    }
    if (QAction* action = findNamedAction(id)) {
        action->setIcon(it.value());
    }
    pluginIconSnapshot_.remove(id);
}

void MainWindow::setActionVisible(const QString& id, bool visible)
{
    if (QAction* action = findNamedAction(id)) {
        action->setVisible(visible);
        return;
    }
    // A menu id names the QMenu, not its menuAction — setObjectName() on a
    // menu does not reach the action that owns it. Without this branch,
    // ide.ui.setActionVisible("menuGit", false) would silently do nothing.
    for (QMenu* menu : findChildren<QMenu*>()) {
        if (menu->objectName() == id) {
            menu->menuAction()->setVisible(visible);
            return;
        }
    }
    log(tr("Plugin: no action or menu named %1").arg(id));
}

bool MainWindow::actionVisible(const QString& id) const
{
    if (const QAction* action = findNamedAction(id)) {
        // QAction visibility is its own flag; the window's shown state does
        // not feed into it the way it does for QWidget.
        return action->isVisible();
    }
    for (const QMenu* menu : findChildren<QMenu*>()) {
        if (menu->objectName() == id) {
            return menu->menuAction()->isVisible();
        }
    }
    return true;
}

QHash<QString, QColor> MainWindow::syntaxColors() const
{
    // A complete table, always: an empty answer would make the plugin-side
    // "snapshot, change, restore" dance a no-op, because restoring nothing
    // leaves the plugin's colours in place.
    return syntaxColors_.isEmpty() ? CppSyntaxHighlighter::defaultColors()
                                   : syntaxColors_;
}

void MainWindow::setSyntaxColors(const QHash<QString, QColor>& colors)
{
    if (syntaxColors_.isEmpty()) {
        // Start from the built-in table so a plugin that sets one role keeps
        // the other seven, and so a later restore has a full table to return.
        syntaxColors_ = CppSyntaxHighlighter::defaultColors();
    }
    for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
        // Only roles this build knows: syntaxColors_ began as the built-in
        // table, so it doubles as the whitelist. A plugin written against a
        // newer IDE keeps loading, and its extra roles are dropped instead of
        // accumulating here for ever.
        if (it.value().isValid() && syntaxColors_.contains(it.key())) {
            syntaxColors_.insert(it.key(), it.value());
        }
    }
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            ed->setSyntaxColors(syntaxColors_);
        }
    }
}

QString MainWindow::editorFontFamily() const
{
    return editorFont_.family();
}

double MainWindow::editorFontPointSize() const
{
    // An empty QFont has no explicit size and pointSizeF() reports -1; the
    // contract here is "0 = built-in default".
    return editorFont_.family().isEmpty() ? 0.0 : editorFont_.pointSizeF();
}

void MainWindow::setEditorFont(const QString& family, double pointSize)
{
    // An empty family or a non-positive size means "back to the built-in
    // default", which is the same convention the settings page uses.
    QFont font;
    if (!family.isEmpty() && pointSize > 0) {
        font = QFont(family);
        font.setPointSizeF(pointSize);
        font.setStyleHint(QFont::Monospace);
    }
    editorFont_ = font;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            ed->setEditorFont(editorFont_);
        }
    }
}

QColor MainWindow::editorBackground() const
{
    if (editorBackground_.isValid()) {
        return editorBackground_;
    }
    // No plugin touched it: report what the editors actually show, so a
    // plugin's "snapshot then change" starts from the real value.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            return ed->editorBackground();
        }
    }
    return palette().color(QPalette::Base);
}

QColor MainWindow::editorForeground() const
{
    if (editorForeground_.isValid()) {
        return editorForeground_;
    }
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            return ed->editorForeground();
        }
    }
    return palette().color(QPalette::Text);
}

void MainWindow::setEditorColors(const QColor& background,
                                 const QColor& foreground)
{
    if (background.isValid()) {
        editorBackground_ = background;
    }
    if (foreground.isValid()) {
        editorForeground_ = foreground;
    }
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            ed->setEditorColors(background, foreground);
        }
    }
}

// Panel ids. "side.<page>" addresses one page of the activity bar (the bar
// itself may stay open while a single page is hidden, which is what a plugin
// usually wants); a page whose widget is not built yet reports hidden and
// ignores writes, so a script that runs before the debug panel exists — the
// debugger only creates its page on first use — does not crash or wedge.
namespace {
constexpr char kPanelSidePrefix[] = "side.";
}

QStringList MainWindow::panelIds() const
{
    QStringList ids;
    if (sideTabs_ != nullptr) {
        for (int i = 0; i < sideTabs_->count(); ++i) {
            const QWidget* page = sideTabs_->widget(i);
            if (page != nullptr && !page->objectName().isEmpty()) {
                ids.append(QString::fromLatin1(kPanelSidePrefix)
                           + page->objectName());
            }
        }
    }
    ids.append(QStringLiteral("output"));
    if (classBrowserDock_ != nullptr) {
        ids.append(QStringLiteral("classes"));
    }
    return ids;
}

bool MainWindow::panelVisible(const QString& id) const
{
    if (id == QLatin1String("output")) {
        return outputPanel_ != nullptr && outputPanel_->isVisible();
    }
    if (id == QLatin1String("classes")) {
        return classBrowserDock_ != nullptr && classBrowserDock_->isVisible();
    }
    const QString prefix = QString::fromLatin1(kPanelSidePrefix);
    if (id.startsWith(prefix) && sideTabs_ != nullptr) {
        const QString name = id.mid(prefix.size());
        for (int i = 0; i < sideTabs_->count(); ++i) {
            if (sideTabs_->widget(i) != nullptr
                && sideTabs_->widget(i)->objectName() == name) {
                // A page inside a hidden bar is hidden as far as a user can
                // tell, even though the page's own flag is still set.
                return sideTabs_->isVisible() && sideTabs_->isTabVisible(i);
            }
        }
        return false;
    }
    return false;
}

void MainWindow::setPanelVisible(const QString& id, bool visible)
{
    if (id == QLatin1String("output")) {
        if (outputPanel_ != nullptr) {
            outputPanel_->setVisible(visible);
        }
        return;
    }
    if (id == QLatin1String("classes")) {
        if (classBrowserDock_ != nullptr) {
            classBrowserDock_->setVisible(visible);
        }
        return;
    }
    const QString prefix = QString::fromLatin1(kPanelSidePrefix);
    if (id.startsWith(prefix) && sideTabs_ != nullptr) {
        const QString name = id.mid(prefix.size());
        for (int i = 0; i < sideTabs_->count(); ++i) {
            if (sideTabs_->widget(i) != nullptr
                && sideTabs_->widget(i)->objectName() == name) {
                sideTabs_->setTabVisible(i, visible);
                // Showing a page inside a closed bar has to reopen the bar,
                // or the call would report success and change nothing on
                // screen.
                if (visible && !sideTabs_->isVisible()) {
                    sideTabs_->setVisible(true);
                }
                return;
            }
        }
        return;
    }
    log(tr("Plugin: no panel named %1").arg(id));
}

namespace {

/// One setting value as compact JSON text, or an empty string when the value
/// is undefined (the path names nothing). Every value is written through a
/// one-element array and the brackets stripped: that gets Qt's own escaping
/// and number formatting for strings, numbers, booleans, null, arrays and
/// objects alike, without hand-rolling a serializer for each type.
QString compactJson(const QJsonValue& value)
{
    if (value.isUndefined()) {
        return {};
    }
    const QByteArray text =
        QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    // A one-element array never contains a ']' before its own end, and
    // Compact output has no trailing newline.
    return QString::fromUtf8(text.mid(1, text.size() - 2));
}

/// The single JSON value `text` spells, or undefined with *ok false.
/// QJsonDocument only parses objects and arrays at the top level, so a bare
/// scalar ("scroll", 30, true, null) is wrapped in an array and unwrapped
/// again. The array must end up with exactly one element: "1,2" would
/// otherwise slip through as two values.
QJsonValue parseJsonValue(const QString& text, bool* ok)
{
    *ok = false;
    const QByteArray wrapped = QByteArray("[") + text.toUtf8() + "]";
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(wrapped, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray()
        || document.array().size() != 1) {
        return {};
    }
    *ok = true;
    return document.array().at(0);
}

/// A dot path as its segments. An empty key, an empty segment ("files..mode")
/// or a leading/trailing dot yields an empty list, which every caller reads
/// as "not a path" and refuses.
QStringList splitSettingPath(const QString& key)
{
    if (key.isEmpty()) {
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

/// The value at `path`, or undefined when any step is missing or is not an
/// object.
QJsonValue valueAtPath(const QJsonObject& root, const QStringList& path)
{
    // "Not found" has to be Undefined, which is what QJsonObject::value()
    // yields for a missing key — a default-constructed QJsonValue is Null,
    // and Null is a perfectly good setting value that must stay reachable.
    QJsonValue current = root;
    for (const QString& segment : path) {
        if (!current.isObject()) {
            return QJsonValue(QJsonValue::Undefined);
        }
        const QJsonObject object = current.toObject();
        if (!object.contains(segment)) {
            return QJsonValue(QJsonValue::Undefined);
        }
        current = object.value(segment);
    }
    return current;
}

/// Write `value` at `path`, creating the intermediate objects the document
/// does not have yet. A segment that already holds something other than an
/// object is replaced: a plugin asking for "files.encoding.default" must get
/// an answer even if the file has "encoding": 3.
///
/// Rebuilt from the leaf up rather than walked down: QJsonObject's non-const
/// operator[] hands back a proxy, not a reference, so a pointer into the
/// document cannot be carried down the levels. Copying each level costs
/// nothing here — the documents are tiny and implicitly shared.
void setAtPath(QJsonObject& root, const QStringList& path,
               const QJsonValue& value)
{
    if (path.isEmpty()) {
        return;
    }
    if (path.size() == 1) {
        root.insert(path.first(), value);
        return;
    }
    const QJsonValue existing = root.value(path.first());
    QJsonObject child = existing.isObject() ? existing.toObject()
                                            : QJsonObject();
    setAtPath(child, path.mid(1), value);
    root.insert(path.first(), child);
}

/// Drop `path` from the document. Returns whether anything was removed. The
/// parents are left in place even when they end up empty: an empty object is
/// read as "nothing stated" by the lenient loader, and pruning upwards would
/// throw away a sibling the plugin never looked at.
bool removeAtPath(QJsonObject& root, const QStringList& path)
{
    if (path.isEmpty()) {
        return false;
    }
    if (path.size() == 1) {
        if (!root.contains(path.first())) {
            return false;
        }
        root.remove(path.first());
        return true;
    }
    const QJsonValue existing = root.value(path.first());
    if (!existing.isObject()) {
        return false;
    }
    QJsonObject child = existing.toObject();
    const bool removed = removeAtPath(child, path.mid(1));
    if (removed) {
        root.insert(path.first(), child);
    }
    return removed;
}

/// Every leaf key of `object` as a dot path. An array or an object counts as
/// a leaf at its own path — the merge rule for arrays is "replace wholesale",
/// so there is nothing meaningful to address inside one. The document header
/// ("type", "id") identifies the document instead of configuring it.
void collectSettingKeys(const QJsonObject& object, const QString& prefix,
                        QStringList& out)
{
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (prefix.isEmpty()
            && (it.key() == QLatin1String("type")
                || it.key() == QLatin1String("id"))) {
            continue;
        }
        const QString path = prefix.isEmpty()
                                 ? it.key()
                                 : prefix + QLatin1Char('.') + it.key();
        if (it.value().isObject() && !it.value().toObject().isEmpty()) {
            collectSettingKeys(it.value().toObject(), path, out);
        } else {
            out.append(path);
        }
    }
}

/// Whether a plugin may write this path. Two blocks are off limits: the
/// document header, which is what makes the file a preferences document at
/// all, and plugin management — which plugins run is the user's decision, not
/// something a plugin gets to decide about itself or its neighbours.
bool isWritableSettingPath(const QStringList& path)
{
    if (path.isEmpty()) {
        return false;
    }
    if (path.size() == 1
        && (path.first() == QLatin1String("type")
            || path.first() == QLatin1String("id"))) {
        return false;
    }
    return path.first() != QLatin1String("plugins");
}

}  // namespace

QStringList MainWindow::settingKeys() const
{
    QStringList keys;
    if (settings_ != nullptr) {
        collectSettingKeys(
            LightCpp::Settings::toJson(settings_->preferences()), QString(),
            keys);
    }
    // Plus what the IDE's own layer states about keys the model does not
    // model — see settingValue() for why the two are both needed.
    QJsonObject own;
    if (readOwnPreferencesDocument(own)) {
        collectSettingKeys(own, QString(), keys);
    }
    keys.removeDuplicates();
    keys.sort();
    return keys;
}

QString MainWindow::settingValue(const QString& key) const
{
    const QStringList path = splitSettingPath(key);
    if (path.isEmpty()) {
        return {};
    }
    QJsonValue value;
    if (settings_ != nullptr) {
        value = valueAtPath(
            LightCpp::Settings::toJson(settings_->preferences()), path);
    }
    if (value.isUndefined()) {
        // The serialised model is the authoritative answer for every setting
        // the IDE consumes: it is the merge of all layers and it is what the
        // UI shows. But it drops what it cannot represent — a plugin's own
        // block, or a FontSpec left unset — so a plugin that wrote such a key
        // would read back nothing. Falling back to the raw layer for exactly
        // those keys keeps read-your-write, without letting a hand-written
        // value the loader rejected pass for the effective one.
        QJsonObject own;
        if (readOwnPreferencesDocument(own)) {
            value = valueAtPath(own, path);
        }
    }
    return compactJson(value);
}

bool MainWindow::settingIsSet(const QString& key) const
{
    const QStringList path = splitSettingPath(key);
    if (path.isEmpty()) {
        return false;
    }
    QJsonObject own;
    if (!readOwnPreferencesDocument(own)) {
        return false;
    }
    return !valueAtPath(own, path).isUndefined();
}

bool MainWindow::setSettingValue(const QString& key, const QString& jsonValue)
{
    const QStringList path = splitSettingPath(key);
    if (!isWritableSettingPath(path)) {
        log(tr("Plugin: setting %1 is not writable").arg(key));
        return false;
    }
    bool parsed = false;
    const QJsonValue value = parseJsonValue(jsonValue, &parsed);
    if (!parsed) {
        log(tr("Plugin: %1 is not a single JSON value").arg(jsonValue));
        return false;
    }
    return writeOwnPreferencesDocument(
        [&path, &value](QJsonObject& document) {
            setAtPath(document, path, value);
            return true;
        });
}

bool MainWindow::clearSettingValue(const QString& key)
{
    const QStringList path = splitSettingPath(key);
    if (!isWritableSettingPath(path)) {
        log(tr("Plugin: setting %1 is not writable").arg(key));
        return false;
    }
    // Removing a key the layer never stated is not a failure: the caller asked
    // for "this layer says nothing about this setting" and that already holds.
    return writeOwnPreferencesDocument(
        [&path](QJsonObject& document) {
            removeAtPath(document, path);
            return true;
        });
}

/// The preferences document the IDE itself writes (config/preferences.json),
/// as a single object. The file may hold one document or an array of them;
/// this picks the one whose "type" is "preferences". A missing file is not an
/// error — it means the layer states nothing — so *found is false and the
/// object comes back empty.
bool MainWindow::readOwnPreferencesDocument(QJsonObject& out) const
{
    out = QJsonObject();
    const QString path =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("preferences.json"));
    const QJsonDocument document =
        QJsonDocument::fromJson(readDocumentBytes(path));
    if (document.isArray()) {
        const QJsonArray array = document.array();
        for (const QJsonValue& entry : array) {
            const QJsonObject object = entry.toObject();
            if (object.value(QStringLiteral("type")).toString()
                == QLatin1String("preferences")) {
                out = object;
                return true;
            }
        }
        return false;
    }
    if (document.isObject()) {
        const QJsonObject object = document.object();
        // A document without a header is accepted: preferences.json holding
        // a bare object is what a hand-written config looks like, and the
        // writer below puts the header back.
        if (!object.contains(QStringLiteral("type"))
            || object.value(QStringLiteral("type")).toString()
                   == QLatin1String("preferences")) {
            out = object;
            return true;
        }
    }
    return false;
}

/// Apply `mutate` to the IDE's own preferences document, write it back and
/// make the running IDE see it: the store is re-read and the preferences are
/// re-applied, because the UI keeps its own copy and would otherwise keep
/// showing the start-up values until the next launch.
bool MainWindow::writeOwnPreferencesDocument(
    const std::function<bool(QJsonObject&)>& mutate)
{
    const QString path =
        QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
            .filePath(QStringLiteral("preferences.json"));
    const QJsonDocument document =
        QJsonDocument::fromJson(readDocumentBytes(path));

    QJsonObject target;
    int indexInArray = -1;
    if (document.isArray()) {
        const QJsonArray array = document.array();
        for (int i = 0; i < array.size(); ++i) {
            const QJsonObject object = array.at(i).toObject();
            if (object.value(QStringLiteral("type")).toString()
                == QLatin1String("preferences")) {
                target = object;
                indexInArray = i;
                break;
            }
        }
    } else if (document.isObject()) {
        target = document.object();
        if (target.contains(QStringLiteral("type"))
            && target.value(QStringLiteral("type")).toString()
                   != QLatin1String("preferences")) {
            log(tr("Plugin: preferences.json holds a %1 document")
                    .arg(target.value(QStringLiteral("type")).toString()));
            return false;
        }
    }

    if (!mutate(target)) {
        return false;
    }
    target.insert(QStringLiteral("type"), QStringLiteral("preferences"));

    QJsonDocument rewritten;
    if (document.isArray()) {
        QJsonArray array = document.array();
        if (indexInArray >= 0) {
            array[indexInArray] = target;
        } else {
            array.append(target);
        }
        rewritten = QJsonDocument(array);
    } else {
        rewritten = QJsonDocument(target);
    }

    if (!LightCpp::Settings::SettingsStore::writeDocument(path, rewritten)) {
        log(tr("Plugin: could not write %1").arg(path));
        return false;
    }
    if (settings_ != nullptr) {
        settings_->reload();
    }
    applyPreferences();
    return true;
}

// ---------------------------------------------------------------------------
// Status bar
// ---------------------------------------------------------------------------

namespace {

/// The status-bar items the IDE itself owns, by the id a plugin addresses
/// them with. Kept as one table so the id list, the widget lookup and the
/// "which side does it belong on" question cannot drift apart.
struct BuiltinStatusItem {
    const char* id;
    bool permanent;
};

constexpr BuiltinStatusItem kBuiltinStatusItems[] = {
    {"file", false},      // stretchable left side
    {"language", true},
    {"cursor", true},
    {"git", true},
    {"eol", true},
    {"encoding", true},
};

}  // namespace

QWidget* MainWindow::builtinStatusItem(const QString& id) const
{
    if (id == QLatin1String("file")) {
        return statusFile_;
    }
    if (id == QLatin1String("language")) {
        return statusLanguage_;
    }
    if (id == QLatin1String("cursor")) {
        return statusCursor_;
    }
    if (id == QLatin1String("git")) {
        return statusGit_;
    }
    if (id == QLatin1String("eol")) {
        return eolCombo_;
    }
    if (id == QLatin1String("encoding")) {
        return encodingCombo_;
    }
    return nullptr;
}

QWidget* MainWindow::statusItemWidget(const QString& id) const
{
    if (QWidget* builtin = builtinStatusItem(id)) {
        return builtin;
    }
    const auto it = pluginStatusItems_.constFind(id);
    return it == pluginStatusItems_.constEnd() ? nullptr : it.value();
}

bool MainWindow::statusItemIsPermanent(const QString& id) const
{
    for (const BuiltinStatusItem& item : kBuiltinStatusItems) {
        if (id == QLatin1String(item.id)) {
            return item.permanent;
        }
    }
    return pluginStatusItemPermanent_.value(id, true);
}

bool MainWindow::statusBarVisible() const
{
    const QStatusBar* bar = statusBar();
    return bar != nullptr && bar->isVisible();
}

void MainWindow::setStatusBarVisible(bool visible)
{
    if (QStatusBar* bar = statusBar()) {
        bar->setVisible(visible);
    }
}

QString MainWindow::statusMessage() const
{
    const QStatusBar* bar = statusBar();
    return bar != nullptr ? bar->currentMessage() : QString();
}

void MainWindow::showStatusMessage(const QString& text, int timeoutMs)
{
    if (QStatusBar* bar = statusBar()) {
        bar->showMessage(text, timeoutMs);
    }
}

void MainWindow::clearStatusMessage()
{
    if (QStatusBar* bar = statusBar()) {
        bar->clearMessage();
    }
}

QStringList MainWindow::statusItemIds() const
{
    QStringList ids;
    for (const BuiltinStatusItem& item : kBuiltinStatusItems) {
        // The git slot only exists while a repository reports in; offering it
        // when it is not in the bar would let a plugin "show" something that
        // is not there to show.
        if (QLatin1String(item.id) == QLatin1String("git")
            && !gitSlotInserted_) {
            continue;
        }
        ids.append(QLatin1String(item.id));
    }
    ids.append(pluginStatusItems_.keys());
    ids.sort();
    return ids;
}

QString MainWindow::statusItemText(const QString& id) const
{
    const QWidget* widget = statusItemWidget(id);
    if (const auto* label = qobject_cast<const QLabel*>(widget)) {
        return label->text();
    }
    if (const auto* combo = qobject_cast<const QComboBox*>(widget)) {
        return combo->currentText();
    }
    return {};
}

void MainWindow::setStatusItemText(const QString& id, const QString& text)
{
    QWidget* widget = statusItemWidget(id);
    if (widget == nullptr) {
        log(tr("Plugin: no status bar item named %1").arg(id));
        return;
    }
    auto* label = qobject_cast<QLabel*>(widget);
    if (label == nullptr) {
        // The drop-downs show a choice the user made; overwriting it would
        // fight the selection rather than restyle anything.
        log(tr("Plugin: status bar item %1 is not writable").arg(id));
        return;
    }
    label->setText(text);
}

bool MainWindow::statusItemVisible(const QString& id) const
{
    if (statusItemWidget(id) == nullptr) {
        return false;
    }
    return !statusItemsHidden_.contains(id);
}

void MainWindow::setStatusItemVisible(const QString& id, bool visible)
{
    QWidget* widget = statusItemWidget(id);
    if (widget == nullptr) {
        log(tr("Plugin: no status bar item named %1").arg(id));
        return;
    }
    const bool hidden = statusItemsHidden_.contains(id);
    if (visible == !hidden) {
        return;  // already in the requested state; do not double-insert
    }
    QStatusBar* bar = statusBar();
    if (bar == nullptr) {
        return;
    }
    if (visible) {
        // Back to the side it came from: a permanent item re-inserted with
        // addWidget() would move to the left and take stretch away from the
        // file label.
        if (statusItemIsPermanent(id)) {
            bar->addPermanentWidget(widget);
        } else {
            bar->addWidget(widget, 3);
        }
        statusItemsHidden_.remove(id);
        widget->show();
        return;
    }
    // Remove rather than hide: a hidden permanent widget leaves its separator
    // behind, which is why the git slot is inserted and removed too.
    bar->removeWidget(widget);
    statusItemsHidden_.insert(id);
    widget->hide();
}

bool MainWindow::addStatusItem(const QString& pluginName, const QString& id,
                               const QString& text, bool permanent)
{
    if (pluginName.isEmpty() || id.isEmpty()) {
        log(tr("Plugin: a status bar item needs a plugin name and an id"));
        return false;
    }
    const QString key = pluginName + QLatin1Char('.') + id;
    if (statusItemWidget(key) != nullptr) {
        log(tr("Plugin: status bar item %1 already exists").arg(key));
        return false;
    }
    QStatusBar* bar = statusBar();
    if (bar == nullptr) {
        return false;
    }
    auto* label = new QLabel(text, this);
    label->setObjectName(QStringLiteral("statusItem.%1").arg(key));
    if (permanent) {
        bar->addPermanentWidget(label);
    } else {
        bar->addWidget(label, 3);
    }
    pluginStatusItems_.insert(key, label);
    pluginStatusItemPermanent_.insert(key, permanent);
    return true;
}

void MainWindow::removeStatusItem(const QString& pluginName, const QString& id)
{
    const QString key = pluginName + QLatin1Char('.') + id;
    const auto it = pluginStatusItems_.constFind(key);
    if (it == pluginStatusItems_.constEnd()) {
        // Not this plugin's item: leaving the IDE's own slots alone is the
        // whole point of namespacing the key.
        log(tr("Plugin: no status bar item named %1").arg(key));
        return;
    }
    // Take the pointer out before touching the hash: remove() invalidates the
    // iterator, and reading it.value() afterwards reads freed memory.
    QLabel* label = it.value();
    if (QStatusBar* bar = statusBar()) {
        bar->removeWidget(label);
    }
    statusItemsHidden_.remove(key);
    pluginStatusItemPermanent_.remove(key);
    pluginStatusItems_.remove(key);
    delete label;
}

// ---------------------------------------------------------------------------
// Output channels
// ---------------------------------------------------------------------------

QString MainWindow::outputChannelKey(const QString& pluginName,
                                     const QString& id)
{
    if (pluginName.isEmpty() || id.isEmpty()) {
        return {};
    }
    return pluginName + QLatin1Char('.') + id;
}

QStringList MainWindow::outputChannelIds() const
{
    if (outputPanel_ == nullptr) {
        return {};
    }
    // Only the plugin channels: the IDE's own ten are not reachable this way,
    // and listing them here would invite a plugin to try.
    return pluginOutputChannels_.keys();
}

bool MainWindow::openOutputChannel(const QString& pluginName,
                                   const QString& id, const QString& title)
{
    const QString key = outputChannelKey(pluginName, id);
    if (key.isEmpty() || outputPanel_ == nullptr) {
        log(tr("Plugin: an output channel needs a plugin name and an id"));
        return false;
    }
    if (pluginOutputChannels_.contains(key)) {
        log(tr("Plugin: output channel %1 is already open").arg(key));
        return false;
    }
    if (!outputPanel_->openLogChannel(key, title)) {
        return false;
    }
    pluginOutputChannels_.insert(key, title);
    return true;
}

void MainWindow::appendOutput(const QString& pluginName, const QString& id,
                              const QString& text)
{
    const QString key = outputChannelKey(pluginName, id);
    if (key.isEmpty() || outputPanel_ == nullptr) {
        return;
    }
    // An unknown key is ignored rather than reported: a script that logs
    // after closing its channel must not be able to take the IDE down.
    if (!pluginOutputChannels_.contains(key)) {
        return;
    }
    outputPanel_->appendLogChannelOutput(key, text);
}

void MainWindow::clearOutputChannel(const QString& pluginName,
                                    const QString& id)
{
    const QString key = outputChannelKey(pluginName, id);
    if (!key.isEmpty() && outputPanel_ != nullptr
        && pluginOutputChannels_.contains(key)) {
        outputPanel_->clearLogChannel(key);
    }
}

void MainWindow::showOutputChannel(const QString& pluginName,
                                   const QString& id)
{
    const QString key = outputChannelKey(pluginName, id);
    if (!key.isEmpty() && outputPanel_ != nullptr
        && pluginOutputChannels_.contains(key)) {
        outputPanel_->showLogChannel(key);
    }
}

void MainWindow::closeOutputChannel(const QString& pluginName,
                                    const QString& id)
{
    const QString key = outputChannelKey(pluginName, id);
    if (key.isEmpty() || outputPanel_ == nullptr) {
        return;
    }
    if (!pluginOutputChannels_.contains(key)) {
        // Not this plugin's channel — and the IDE's own channels are not
        // reachable through this path at all.
        log(tr("Plugin: no output channel named %1").arg(key));
        return;
    }
    outputPanel_->closeLogChannel(key);
    pluginOutputChannels_.remove(key);
}

QString MainWindow::outputChannelContent(const QString& pluginName,
                                         const QString& id) const
{
    const QString key = outputChannelKey(pluginName, id);
    if (key.isEmpty() || outputPanel_ == nullptr
        || !pluginOutputChannels_.contains(key)) {
        return {};
    }
    return outputPanel_->logChannelText(key);
}

void MainWindow::setOutputChannelContent(const QString& pluginName,
                                         const QString& id,
                                         const QString& text)
{
    const QString key = outputChannelKey(pluginName, id);
    if (key.isEmpty() || outputPanel_ == nullptr
        || !pluginOutputChannels_.contains(key)) {
        return;
    }
    outputPanel_->setLogChannelText(key, text);
}

// ---------------------------------------------------------------------------
// Editor options
// ---------------------------------------------------------------------------

QStringList MainWindow::editorOptionNames() const
{
    return {QStringLiteral("syntaxHighlighting"),
            QStringLiteral("semanticHighlighting"),
            QStringLiteral("longLinesWrap"),
            QStringLiteral("showWhitespaces"),
            QStringLiteral("showIndentGuides")};
}

bool MainWindow::editorOption(const QString& name) const
{
    if (name == QLatin1String("syntaxHighlighting")) {
        return editorsSyntaxHighlight_;
    }
    if (name == QLatin1String("semanticHighlighting")) {
        return editorsSemanticHighlight_;
    }
    if (name == QLatin1String("longLinesWrap")) {
        return longLinesWrap_;
    }
    if (name == QLatin1String("showWhitespaces")) {
        return editorsShowWhitespaces_;
    }
    if (name == QLatin1String("showIndentGuides")) {
        return editorsShowIndentGuides_;
    }
    return false;
}

void MainWindow::setEditorOption(const QString& name, bool enabled)
{
    const auto apply = [this](auto setter, bool value) {
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
                (ed->*setter)(value);
            }
        }
    };
    if (name == QLatin1String("syntaxHighlighting")) {
        editorsSyntaxHighlight_ = enabled;
        apply(&CodeEditor::setSyntaxHighlightEnabled, enabled);
        return;
    }
    if (name == QLatin1String("semanticHighlighting")) {
        editorsSemanticHighlight_ = enabled;
        apply(&CodeEditor::setSemanticHighlightingEnabled, enabled);
        return;
    }
    if (name == QLatin1String("longLinesWrap")) {
        longLinesWrap_ = enabled;
        apply(&CodeEditor::setLongLinesWrap, enabled);
        return;
    }
    if (name == QLatin1String("showWhitespaces")) {
        editorsShowWhitespaces_ = enabled;
        apply(&CodeEditor::setShowWhitespaces, enabled);
        return;
    }
    if (name == QLatin1String("showIndentGuides")) {
        editorsShowIndentGuides_ = enabled;
        apply(&CodeEditor::setShowIndentGuides, enabled);
        return;
    }
    log(tr("Plugin: no editor option named %1").arg(name));
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

QSplitter* MainWindow::splitterFor(const QString& id) const
{
    if (id == QLatin1String("main")) {
        return mainSplitter_;
    }
    if (id == QLatin1String("outer")) {
        return outerSplitter_;
    }
    return nullptr;
}

QStringList MainWindow::layoutIds() const
{
    QStringList ids;
    if (mainSplitter_ != nullptr) {
        ids.append(QStringLiteral("main"));
    }
    if (outerSplitter_ != nullptr) {
        ids.append(QStringLiteral("outer"));
    }
    return ids;
}

QList<int> MainWindow::layoutSizes(const QString& id) const
{
    const QSplitter* splitter = splitterFor(id);
    return splitter != nullptr ? splitter->sizes() : QList<int>();
}

void MainWindow::setLayoutSizes(const QString& id, const QList<int>& sizes)
{
    QSplitter* splitter = splitterFor(id);
    if (splitter == nullptr) {
        log(tr("Plugin: no layout named %1").arg(id));
        return;
    }
    // One entry per pane, none negative. Qt rescales a short list instead of
    // rejecting it, which would hand the plugin a layout it never asked for.
    if (sizes.size() != splitter->count()) {
        log(tr("Plugin: layout %1 has %2 panes, not %3")
                .arg(id)
                .arg(splitter->count())
                .arg(sizes.size()));
        return;
    }
    for (const int size : sizes) {
        if (size < 0) {
            log(tr("Plugin: layout %1 was given a negative size").arg(id));
            return;
        }
    }
    splitter->setSizes(sizes);
}

QString MainWindow::sidePanelTabPosition() const
{
    if (sideTabs_ == nullptr) {
        return {};
    }
    switch (sideTabs_->tabPosition()) {
    case QTabWidget::North:
        return QStringLiteral("north");
    case QTabWidget::South:
        return QStringLiteral("south");
    case QTabWidget::East:
        return QStringLiteral("east");
    case QTabWidget::West:
        break;
    }
    return QStringLiteral("west");
}

void MainWindow::setSidePanelTabPosition(const QString& position)
{
    if (sideTabs_ == nullptr) {
        return;
    }
    QTabWidget::TabPosition target = QTabWidget::West;
    if (position == QLatin1String("north")) {
        target = QTabWidget::North;
    } else if (position == QLatin1String("south")) {
        target = QTabWidget::South;
    } else if (position == QLatin1String("east")) {
        target = QTabWidget::East;
    } else if (position != QLatin1String("west")) {
        log(tr("Plugin: no tab position named %1").arg(position));
        return;
    }
    sideTabs_->setTabPosition(target);
}

// --- menu bar / tool bar order ---------------------------------------------

QStringList MainWindow::menuBarIds() const
{
    QStringList ids;
    const QMenuBar* bar = menuBar();
    if (bar == nullptr) {
        return ids;
    }
    // The bar's own actions, in bar order — not findChildren<QMenu*>() like
    // menuIds(), which also walks nested submenus that cannot be reordered.
    for (const QAction* action : bar->actions()) {
        if (const QMenu* menu = action->menu()) {
            const QString name = menu->objectName();
            if (!name.isEmpty()) {
                ids.append(name);
            }
        }
    }
    return ids;
}

void MainWindow::setMenuBarOrder(const QStringList& ids)
{
    QMenuBar* bar = menuBar();
    if (bar == nullptr || ids.isEmpty()) {
        return;
    }
    // Resolve first, move second: a request naming one id the host does not
    // have would otherwise leave the bar half-reordered, in a state neither
    // the plugin nor the user asked for.
    QList<QAction*> named;
    QSet<QAction*> seen;
    for (const QString& id : ids) {
        QAction* match = nullptr;
        for (QAction* action : bar->actions()) {
            const QMenu* menu = action->menu();
            if (menu != nullptr && menu->objectName() == id) {
                match = action;
                break;
            }
        }
        if (match == nullptr) {
            log(tr("Plugin: no menu on the menu bar named %1").arg(id));
            return;
        }
        if (seen.contains(match)) {
            log(tr("Plugin: menu %1 named twice in one order").arg(id));
            return;
        }
        seen.insert(match);
        named.append(match);
    }

    // What the request did not name keeps its relative order behind the rest.
    QList<QAction*> ordered = named;
    for (QAction* action : bar->actions()) {
        if (action->menu() != nullptr && !seen.contains(action)) {
            ordered.append(action);
        }
    }
    // Re-adding an action moves it, so walking the desired order end to end
    // leaves the bar in exactly that order. The QActions belong to the bar,
    // not to this list, so nothing is deleted by the remove.
    for (QAction* action : ordered) {
        bar->removeAction(action);
        bar->addAction(action);
    }
}

QStringList MainWindow::toolBarActionIds() const
{
    QStringList ids;
    if (mainToolBar_ == nullptr) {
        return ids;
    }
    for (const QAction* action : mainToolBar_->actions()) {
        // Separators and the host's own widgets (the expanding spacer, the
        // kit and build configuration combos) carry no id and are not
        // reorderable, so they are not listed.
        if (action->isSeparator()) {
            continue;
        }
        const QString name = action->objectName();
        if (!name.isEmpty()) {
            ids.append(name);
        }
    }
    return ids;
}

void MainWindow::setToolBarActionOrder(const QStringList& ids)
{
    if (mainToolBar_ == nullptr || ids.isEmpty()) {
        return;
    }
    // Same resolve-then-move rule as setMenuBarOrder.
    QList<QAction*> named;
    QSet<QAction*> seen;
    for (const QString& id : ids) {
        QAction* match = nullptr;
        for (QAction* action : mainToolBar_->actions()) {
            if (!action->isSeparator() && action->objectName() == id) {
                match = action;
                break;
            }
        }
        if (match == nullptr) {
            log(tr("Plugin: no tool bar action named %1").arg(id));
            return;
        }
        if (seen.contains(match)) {
            log(tr("Plugin: tool bar action %1 named twice in one order").arg(id));
            return;
        }
        seen.insert(match);
        named.append(match);
    }

    QList<QAction*> reordered = named;
    for (QAction* action : mainToolBar_->actions()) {
        if (!action->isSeparator() && !action->objectName().isEmpty()
            && !seen.contains(action)) {
            reordered.append(action);
        }
    }

    // Refill the slots the reorderable actions already occupy rather than
    // rebuilding the bar: separators and the spacer that pins the kit combo
    // to the right have to stay where they are, and a free reordering of
    // every entry would drag them along.
    //
    // Anchors, not "insert before the slot's current occupant": moving an
    // action into a slot displaces the occupant a later slot still refers to,
    // so a two-entry swap would come back inverted. Instead every reorderable
    // action is taken out first — leaving only the entries that must not move
    // — and put back in front of the fixed entry that followed its slot.
    const QList<QAction*> current = mainToolBar_->actions();
    QList<QAction*> anchors;
    for (int i = 0; i < current.size(); ++i) {
        const QAction* action = current.at(i);
        if (action->isSeparator() || action->objectName().isEmpty()) {
            continue;
        }
        QAction* anchor = nullptr;
        for (int j = i + 1; j < current.size(); ++j) {
            if (current.at(j)->isSeparator()
                || current.at(j)->objectName().isEmpty()) {
                anchor = current.at(j);
                break;
            }
        }
        anchors.append(anchor);
    }
    for (QAction* action : reordered) {
        mainToolBar_->removeAction(action);
    }
    for (int k = 0; k < reordered.size() && k < anchors.size(); ++k) {
        // A null anchor means the slot was last on the bar, so it appends.
        mainToolBar_->insertAction(anchors.at(k), reordered.at(k));
    }
}

// --- structural UI ---------------------------------------------------------

QString MainWindow::addMenu(const QString& pluginName, const QString& id,
                            const QString& parentMenuId, const QString& title)
{
    if (pluginName.isEmpty() || id.isEmpty()) {
        return {};
    }
    const QString name =
        QStringLiteral("pluginMenu.%1.%2").arg(pluginName, id);
    if (findNamedMenu(name) != nullptr) {
        return name;  // idempotent: the same request twice adds one menu
    }
    auto* menu = new QMenu(title, this);
    menu->setObjectName(name);
    if (QMenu* parent = parentMenuId.isEmpty()
                            ? nullptr
                            : findNamedMenu(parentMenuId)) {
        parent->addMenu(menu);
    } else {
        // Top-level, before Help (the same slot the Plugins menu uses).
        const QList<QAction*> actions = menuBar()->actions();
        if (!actions.isEmpty()) {
            menuBar()->insertMenu(actions.last(), menu);
        } else {
            menuBar()->addMenu(menu);
        }
    }
    pluginCreatedMenus_[pluginName].append(name);
    return name;
}

bool MainWindow::addMenuItem(const QString& pluginName, const QString& menuId,
                             const QString& id, const QString& label,
                             const QString& shortcut,
                             std::function<void()> callback)
{
    QMenu* menu = findNamedMenu(menuId);
    if (menu == nullptr || pluginName.isEmpty() || id.isEmpty()) {
        log(tr("Plugin: no menu named %1").arg(menuId));
        return false;
    }
    auto* action = new QAction(label, menu);
    action->setObjectName(
        QStringLiteral("pluginCommand.%1.%2").arg(pluginName, id));
    if (!shortcut.isEmpty()) {
        action->setShortcut(QKeySequence(shortcut));
        action->setToolTip(QStringLiteral("%1 (%2)").arg(label, shortcut));
    }
    connect(action, &QAction::triggered, this,
            [callback = std::move(callback)] {
                if (callback) {
                    callback();
                }
            });
    menu->addAction(action);
    pluginCreatedActions_[pluginName].append(action->objectName());
    return true;
}

bool MainWindow::addToolBarAction(const QString& pluginName, const QString& id,
                                  const QString& label, const QString& iconFile,
                                  std::function<void()> callback)
{
    if (mainToolBar_ == nullptr || pluginName.isEmpty() || id.isEmpty()) {
        return false;
    }
    auto* action = new QAction(label, this);
    action->setObjectName(
        QStringLiteral("pluginToolBar.%1.%2").arg(pluginName, id));
    if (!iconFile.isEmpty()) {
        const QIcon icon(iconFile);
        if (icon.isNull()) {
            log(tr("Plugin: cannot read icon %1").arg(iconFile));
        } else {
            action->setIcon(icon);
        }
    }
    if (!label.isEmpty()) {
        action->setToolTip(label);
    }
    connect(action, &QAction::triggered, this,
            [callback = std::move(callback)] {
                if (callback) {
                    callback();
                }
            });
    mainToolBar_->addAction(action);
    pluginCreatedActions_[pluginName].append(action->objectName());
    return true;
}

QString MainWindow::addTextPanel(const QString& pluginName, const QString& id,
                                 const QString& title, const QString& text)
{
    if (sideTabs_ == nullptr || pluginName.isEmpty() || id.isEmpty()) {
        return {};
    }
    const QString name =
        QStringLiteral("pluginPanel.%1.%2").arg(pluginName, id);
    for (int i = 0; i < sideTabs_->count(); ++i) {
        if (sideTabs_->widget(i) != nullptr
            && sideTabs_->widget(i)->objectName() == name) {
            setTextPanelText(name, text);
            return name;
        }
    }
    auto* page = new QTextEdit(sideTabs_);
    page->setObjectName(name);
    page->setReadOnly(true);
    page->setPlainText(text);
    const int index = sideTabs_->addTab(page, title);
    sideTabs_->setTabToolTip(index, title);
    sideTabs_->setCurrentIndex(index);
    sideTabs_->setVisible(true);
    pluginCreatedPanels_[pluginName].append(name);
    return name;
}

bool MainWindow::setTextPanelText(const QString& panelId, const QString& text)
{
    if (sideTabs_ == nullptr) {
        return false;
    }
    QString name = panelId;
    const QString prefix = QStringLiteral("side.");
    if (name.startsWith(prefix)) {
        name = name.mid(prefix.size());
    }
    for (int i = 0; i < sideTabs_->count(); ++i) {
        QWidget* page = sideTabs_->widget(i);
        if (page != nullptr && page->objectName() == name) {
            if (auto* edit = qobject_cast<QTextEdit*>(page)) {
                edit->setPlainText(text);
                return true;
            }
            return false;
        }
    }
    return false;
}

bool MainWindow::addDialogText(const QString& pluginName,
                               const QString& dialogId, const QString& text)
{
    if (pluginName.isEmpty() || dialogId.isEmpty()) {
        return false;
    }
    pluginDialogTexts_[pluginName].append(PluginDialogText{dialogId, text});
    return true;
}

void MainWindow::removePluginUi(const QString& pluginName)
{
    if (pluginName.isEmpty()) {
        return;
    }
    for (const QString& name : pluginCreatedActions_.take(pluginName)) {
        if (QAction* action = findNamedAction(name)) {
            if (auto* menu = qobject_cast<QMenu*>(action->parent())) {
                menu->removeAction(action);
            } else if (mainToolBar_ != nullptr) {
                mainToolBar_->removeAction(action);
            }
            pluginIconSnapshot_.remove(name);
            action->deleteLater();
        }
    }
    for (const QString& name : pluginCreatedPanels_.take(pluginName)) {
        if (sideTabs_ == nullptr) {
            break;
        }
        for (int i = 0; i < sideTabs_->count(); ++i) {
            QWidget* page = sideTabs_->widget(i);
            if (page != nullptr && page->objectName() == name) {
                sideTabs_->removeTab(i);
                page->deleteLater();
                break;
            }
        }
    }
    for (const QString& name : pluginCreatedMenus_.take(pluginName)) {
        if (QMenu* menu = findNamedMenu(name)) {
            if (QAction* menuAction = menu->menuAction()) {
                menuBar()->removeAction(menuAction);
            }
            menu->deleteLater();
        }
    }
    pluginDialogTexts_.remove(pluginName);
}

// --- data views ------------------------------------------------------------

QString MainWindow::projectTreeJson() const
{
    if (fileExplorer_ == nullptr || fileExplorer_->rootPath().isEmpty()) {
        return QStringLiteral("{}");
    }
    QJsonObject root;
    root.insert(QStringLiteral("root"), fileExplorer_->rootPath());
    root.insert(QStringLiteral("name"),
                QFileInfo(fileExplorer_->rootPath()).fileName());
    return QString::fromUtf8(
        QJsonDocument(root).toJson(QJsonDocument::Compact));
}

QString MainWindow::outlineJson() const
{
    QJsonArray entries;
    for (const OutlineEntry& entry : outlineEntries_) {
        QJsonObject object;
        object.insert(QStringLiteral("name"), entry.name);
        object.insert(QStringLiteral("detail"), entry.detail);
        object.insert(QStringLiteral("kind"), entry.kind);
        object.insert(QStringLiteral("line"), entry.line);
        object.insert(QStringLiteral("endLine"), entry.endLine);
        object.insert(QStringLiteral("depth"), entry.depth);
        entries.append(object);
    }
    return QString::fromUtf8(
        QJsonDocument(entries).toJson(QJsonDocument::Compact));
}

QString MainWindow::classBrowserJson() const
{
    QJsonArray types;
    for (const LightCpp::Workbench::Lsp::ClassType& type : classTypes_) {
        QJsonObject object;
        object.insert(QStringLiteral("name"), type.name);
        object.insert(QStringLiteral("detail"), type.detail);
        object.insert(QStringLiteral("kind"), type.kind);
        object.insert(QStringLiteral("line"), type.line);
        QJsonArray members;
        for (const LightCpp::Workbench::Lsp::ClassMember& member
             : type.members) {
            QJsonObject item;
            item.insert(QStringLiteral("name"), member.name);
            item.insert(QStringLiteral("detail"), member.detail);
            item.insert(QStringLiteral("kind"), member.kind);
            item.insert(QStringLiteral("line"), member.line);
            item.insert(QStringLiteral("column"), member.column);
            members.append(item);
        }
        object.insert(QStringLiteral("members"), members);
        types.append(object);
    }
    return QString::fromUtf8(
        QJsonDocument(types).toJson(QJsonDocument::Compact));
}

QStringList MainWindow::tabTitles() const
{
    QStringList titles;
    if (tabWidget_ == nullptr) {
        return titles;
    }
    for (int i = 0; i < tabWidget_->count(); ++i) {
        titles.append(tabWidget_->tabText(i));
    }
    return titles;
}

bool MainWindow::setTabTitle(int index, const QString& title)
{
    if (tabWidget_ == nullptr || index < 0 || index >= tabWidget_->count()) {
        return false;
    }
    tabWidget_->setTabText(index, title);
    return true;
}

bool MainWindow::moveTab(int from, int to)
{
    if (tabWidget_ == nullptr || from < 0 || to < 0
        || from >= tabWidget_->count() || to >= tabWidget_->count()) {
        return false;
    }
    tabWidget_->tabBar()->moveTab(from, to);
    return true;
}

QString MainWindow::completionStateJson() const
{
    QJsonObject state;
    if (const CodeEditor* editor = currentEditor()) {
        state.insert(QStringLiteral("visible"), editor->completionPopupVisible());
        QJsonArray items;
        for (const QString& label : editor->completionLabels()) {
            QJsonObject item;
            item.insert(QStringLiteral("label"), label);
            items.append(item);
        }
        state.insert(QStringLiteral("items"), items);
    } else {
        state.insert(QStringLiteral("visible"), false);
        state.insert(QStringLiteral("items"), QJsonArray());
    }
    return QString::fromUtf8(
        QJsonDocument(state).toJson(QJsonDocument::Compact));
}

QString MainWindow::debuggerStateJson() const
{
    QJsonObject state;
    state.insert(QStringLiteral("running"),
                 debugger_ != nullptr && debugger_->isRunning());
    state.insert(QStringLiteral("paused"),
                 debugger_ != nullptr && debugger_->isPaused());
    state.insert(QStringLiteral("backend"),
                 debugger_ != nullptr ? debugger_->backendName() : QString());
    state.insert(QStringLiteral("target"),
                 debugger_ != nullptr ? debugger_->targetPath() : QString());
    return QString::fromUtf8(
        QJsonDocument(state).toJson(QJsonDocument::Compact));
}

bool MainWindow::findBarVisible() const
{
    return findBar_ != nullptr && findBar_->isVisible();
}

QString MainWindow::findQuery() const
{
    return findBar_ != nullptr ? findBar_->searchText() : QString();
}

bool MainWindow::setFindQuery(const QString& query)
{
    CodeEditor* editor = currentEditor();
    if (editor == nullptr || findBar_ == nullptr) {
        return false;
    }
    findBar_->openFor(editor, false);
    findBar_->setSearchText(query);
    return true;
}

QStringList MainWindow::breadcrumbs() const
{
    QStringList chain;
    if (breadcrumbLayout_ == nullptr || breadcrumbBar_ == nullptr
        || !breadcrumbBar_->isVisible()) {
        return chain;
    }
    for (int i = 0; i < breadcrumbLayout_->count(); ++i) {
        QLayoutItem* item = breadcrumbLayout_->itemAt(i);
        if (item == nullptr) {
            continue;
        }
        if (auto* button = qobject_cast<QToolButton*>(item->widget())) {
            chain.append(button->text());
        }
    }
    return chain;
}

QString MainWindow::activeEncoding() const
{
    return encodingCombo_ != nullptr ? encodingCombo_->currentText()
                                     : QString();
}

bool MainWindow::setActiveEncoding(const QString& encoding)
{
    if (encodingCombo_ == nullptr || currentEditor() == nullptr) {
        return false;
    }
    const int index = encodingCombo_->findText(encoding);
    if (index < 0) {
        return false;
    }
    encodingCombo_->setCurrentIndex(index);
    return true;
}

QString MainWindow::activeLineEnding() const
{
    return eolCombo_ != nullptr ? eolCombo_->currentText() : QString();
}

bool MainWindow::setActiveLineEnding(const QString& lineEnding)
{
    if (eolCombo_ == nullptr || currentEditor() == nullptr) {
        return false;
    }
    const int index = eolCombo_->findText(lineEnding);
    if (index < 0) {
        return false;
    }
    eolCombo_->setCurrentIndex(index);
    return true;
}


// --- dialog text -----------------------------------------------------------

bool MainWindow::setWidgetTexts(const QString& pluginName,
                                const QHash<QString, QString>& texts)
{
    if (pluginName.isEmpty() || texts.isEmpty()) {
        log(tr("Plugin: a dialog text map needs a plugin name and entries"));
        return false;
    }
    // Protected keys: fontSpecOf() compares "(built-in default)" as a value,
    // not as display text. Translating it would make the IDE write a fake
    // font name into config the next time the user picks a font.
    if (texts.contains(QStringLiteral("(built-in default)"))) {
        log(tr("Plugin: refusing to translate a value used for comparison"));
        return false;
    }
    if (!widgetTextOwners_.contains(pluginName)) {
        widgetTextOwners_.append(pluginName);
    }
    pluginWidgetTexts_.insert(pluginName, texts);
    return true;
}

void MainWindow::removeWidgetTexts(const QString& pluginName)
{
    widgetTextOwners_.removeAll(pluginName);
    pluginWidgetTexts_.remove(pluginName);
}

void MainWindow::applyPluginWidgetTexts(QWidget* root)
{
    if (root == nullptr) {
        return;
    }
    // Dialog widgets a plugin registered are independent of the text map:
    // a plugin may add a label without translating anything.
    if (auto* layout = root->layout()) {
        for (auto it = pluginDialogTexts_.constBegin();
             it != pluginDialogTexts_.constEnd(); ++it) {
            int index = 0;
            for (const PluginDialogText& entry : it.value()) {
                const QString dialogId = root->objectName().isEmpty()
                                             ? root->windowTitle()
                                             : root->objectName();
                if (entry.dialogId != dialogId
                    && entry.dialogId != QLatin1String("*")) {
                    continue;
                }
                // applyPluginWidgetTexts() may run more than once per dialog
                // (retranslation); reuse the label instead of appending one
                // per pass.
                const QString name = QStringLiteral("pluginDialogLabel.%1.%2")
                                         .arg(it.key())
                                         .arg(index);
                if (auto* existing = root->findChild<QLabel*>(name)) {
                    existing->setText(entry.text);
                    ++index;
                    continue;
                }
                auto* label = new QLabel(entry.text, root);
                label->setObjectName(name);
                layout->addWidget(label);
                ++index;
            }
        }
    }
    if (widgetTextOwners_.isEmpty()) {
        return;
    }
    // Merge in submission order: the last plugin to submit a key wins, and
    // removing that plugin on unload lets the earlier translation show again
    // in the next dialog. QHash has no order, hence widgetTextOwners_.
    QHash<QString, QString> merged;
    for (const QString& owner : widgetTextOwners_) {
        const auto it = pluginWidgetTexts_.constFind(owner);
        if (it == pluginWidgetTexts_.constEnd()) {
            continue;
        }
        for (auto entry = it->constBegin(); entry != it->constEnd(); ++entry) {
            merged.insert(entry.key(), entry.value());
        }
    }
    if (merged.isEmpty()) {
        return;
    }

    // Only widgets that already exist are touched. Dynamic text — a kit
    // name, a path, a generated list entry — is not in the map and therefore
    // cannot be mistaken for a translatable label.
    //
    // Call this exactly once, on a fresh dialog, before exec(). The keys are
    // the English source strings: after one pass the label says "编辑：" and
    // no longer matches "Edit:", so a second pass on the same widgets would
    // leave the last language pack's translation unapplied. A dialog is
    // stack-local in onSettings(), so a fresh one is built every time.
    const auto translated = [&merged](const QString& text) {
        const auto it = merged.constFind(text);
        return it == merged.constEnd() ? text : it.value();
    };

    const QList<QWidget*> widgets = root->findChildren<QWidget*>() << root;
    for (QWidget* widget : widgets) {
        if (auto* label = qobject_cast<QLabel*>(widget)) {
            label->setText(translated(label->text()));
        } else if (auto* group = qobject_cast<QGroupBox*>(widget)) {
            group->setTitle(translated(group->title()));
        } else if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
            button->setText(translated(button->text()));
        } else if (auto* combo = qobject_cast<QComboBox*>(widget)) {
            // Combo items are the user's choices for some boxes (encoding,
            // line endings). Their *labels* are still static tr() text, so
            // translating an item that matches is safe; the value comes from
            // itemData(), which is never touched.
            for (int i = 0; i < combo->count(); ++i) {
                combo->setItemText(i, translated(combo->itemText(i)));
            }
        } else if (auto* table = qobject_cast<QTableWidget*>(widget)) {
            for (int col = 0; col < table->columnCount(); ++col) {
                if (QTableWidgetItem* head = table->horizontalHeaderItem(col)) {
                    head->setText(translated(head->text()));
                }
            }
            for (int row = 0; row < table->rowCount(); ++row) {
                if (QTableWidgetItem* head = table->verticalHeaderItem(row)) {
                    head->setText(translated(head->text()));
                }
            }
        }
        // The window title is handled separately: findChildren() includes
        // nested widgets whose own titles are not window titles.
        widget->setWindowTitle(translated(widget->windowTitle()));
    }
}

void MainWindow::registerCommand(const QString& pluginName, const QString& id,
                                 const QString& label, const QString& shortcut,
                                 std::function<void()> callback)
{
    if (pluginsMenu_ == nullptr) {
        pluginsMenu_ = new QMenu(tr("&Plugins"), this);
        pluginsMenu_->setObjectName(QStringLiteral("menuPlugins"));
        // Insert before Help, so plugin commands sit with the other tools.
        const QList<QAction*> menuActions = menuBar()->actions();
        if (!menuActions.isEmpty()) {
            menuBar()->insertMenu(menuActions.last(), pluginsMenu_);
        } else {
            menuBar()->addMenu(pluginsMenu_);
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
            [callback = std::move(callback)] {
                if (callback) {
                    callback();
                }
            });
    pluginsMenu_->addAction(action);
}

void MainWindow::registerCommandIn(const QString& pluginName,
                                   const QString& menuId, const QString& id,
                                   const QString& label,
                                   const QString& shortcut,
                                   std::function<void()> callback)
{
    QMenu* menu = findNamedMenu(menuId);
    if (menu == nullptr) {
        // An unknown target falls back to the Plugins menu rather than
        // dropping the command: a script written for a menu this build does
        // not have still gets a working entry.
        registerCommand(pluginName, id, label, shortcut, std::move(callback));
        return;
    }
    auto* action = new QAction(label, menu);
    action->setObjectName(QStringLiteral("pluginCommand.%1.%2")
                              .arg(pluginName, id));
    if (!shortcut.isEmpty()) {
        action->setShortcut(QKeySequence(shortcut));
        action->setToolTip(QStringLiteral("%1 (%2)").arg(label, shortcut));
    }
    connect(action, &QAction::triggered, this,
            [callback = std::move(callback)] {
                if (callback) {
                    callback();
                }
            });
    menu->addAction(action);
    pluginCreatedActions_[pluginName].append(action->objectName());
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
            // The action is about to be destroyed: an icon snapshot keyed by
            // its id would never be restored (restoreActionIcon() looks the
            // action up first), so drop it here rather than leak the entry.
            pluginIconSnapshot_.remove(action->objectName());
            pluginsMenu_->removeAction(action);
            action->deleteLater();
        }
    }
    if (pluginsMenu_->actions().isEmpty()) {
        // No plugin registers a command any more: an empty submenu is worse
        // than none at all, so the Plugins menu itself goes away too.
        if (QAction* menuAction = pluginsMenu_->menuAction()) {
            menuBar()->removeAction(menuAction);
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

QList<MainWindow::ProjectStep> MainWindow::toProjectSteps(
    const QList<LightCpp::Plugin::BuildStep>& steps) const
{
    QList<ProjectStep> converted;
    converted.reserve(steps.size());
    for (const LightCpp::Plugin::BuildStep& step : steps) {
        converted.append(ProjectStep{step.program, step.arguments,
                                     step.workingDirectory, step.label});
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
        const QString kitMake = kit->buildTools.value(QStringLiteral("gnuMake"));
        if (!kitMake.isEmpty()) {
            const QFileInfo kitMakeInfo(kitMake);
            if (kitMakeInfo.isFile() && kitMakeInfo.isExecutable()) {
                make = kitMake;
            } else {
                const QString onPath = QStandardPaths::findExecutable(kitMake);
                if (!onPath.isEmpty()) {
                    make = onPath;
                }
            }
        }
        if (!kit->cppCompiler.isEmpty() && !isMsvcKit(*kit)) {
            gxx = kit->cppCompiler;
        }
        request.extraMakeArgs =
            settings_->effectiveBuildConfig(*kit, currentBuildConfigurationName())
                .buildToolArgs.value(QStringLiteral("gnuMake"));
    }
    request.make = make;
    request.compiler = gxx;
    return request;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // Prompt to save modified files.
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            if (ed->isModified()) {
                tabWidget_->setCurrentIndex(i);
                const auto reply = QMessageBox::warning(
                    this, tr("Unsaved Changes"),
                    tr("File \"%1\" has unsaved changes. Save?")
                        .arg(tabWidget_->tabText(i)),
                    QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
                if (reply == QMessageBox::Yes) {
                    onSaveFile();
                } else if (reply == QMessageBox::Cancel) {
                    // No restart either: the user asked to stay here.
                    restartPending_ = false;
                    event->ignore();
                    return;
                }
            }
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
    // The pty session is not a QProcess, so it is stopped by hand. Its
    // stop() hangs the session up and reaps the child; doing it here rather
    // than in the destructor keeps the wait off the teardown path where a
    // slow shell would look like a crash.
    closeTerminalSession();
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

    actSaveAll_ = new QAction(QIcon::fromTheme(QStringLiteral("document-save-all")), tr("Save A&ll"), this);
    actSaveAll_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    connect(actSaveAll_, &QAction::triggered, this, &MainWindow::onSaveAll);

    actExit_ = new QAction(tr("E&xit"), this);
    actExit_->setShortcut(QKeySequence::Quit);
    connect(actExit_, &QAction::triggered, this, &QWidget::close);

    // Panel visibility. The panels are part of the window layout, so these
    // simply show/hide them — no docking, no floating windows.
    actToggleExplorer_ = new QAction(tr("&Explorer Panel"), this);
    actToggleExplorer_->setCheckable(true);
    actToggleExplorer_->setChecked(true);
    actToggleExplorer_->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
    // The Explorer now lives inside the vertical side tabs, so the toggle
    // shows and hides the whole activity bar.
    connect(actToggleExplorer_, &QAction::toggled,
            sideTabs_, &QWidget::setVisible);

    actToggleOutput_ = new QAction(tr("&Output Panel"), this);
    actToggleOutput_->setCheckable(true);
    actToggleOutput_->setChecked(true);
    actToggleOutput_->setShortcut(QKeySequence(QStringLiteral("Ctrl+J")));
    connect(actToggleOutput_, &QAction::toggled,
            outputPanel_, &QWidget::setVisible);

    actSyntaxCheck_ = new QAction(tr("&Syntax Check"), this);
    actSyntaxCheck_->setCheckable(true);
    actSyntaxCheck_->setStatusTip(tr("Run clangd in the background and underline "
                                      "errors and warnings as you type"));
    connect(actSyntaxCheck_, &QAction::toggled,
            this, &MainWindow::onSyntaxCheckToggled);

    // --- single-file compile -------------------------------------------
    actCompile_ = new QAction(tr("Compil&e Current File"), this);
    actCompile_->setShortcut(QKeySequence(Qt::Key_F7));
    actCompile_->setStatusTip(tr("Compile the active file with the selected "
                                  "toolchain (gcc / g++ / clang / clang++ / cl.exe)"));
    connect(actCompile_, &QAction::triggered,
            this, &MainWindow::onCompileCurrentFile);

    // --- compile & run / run -------------------------------------------
    actCompileRun_ = new QAction(QIcon::fromTheme(QStringLiteral("run-build")),
                                 tr("Compile && &Run"), this);
    actCompileRun_->setShortcut(QKeySequence(Qt::Key_F5));
    actCompileRun_->setStatusTip(tr("Compile the active file, then run the "
                                     "program it produces"));
    connect(actCompileRun_, &QAction::triggered,
            this, &MainWindow::onCompileAndRun);

    actRun_ = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-start")),
                          tr("&Run"), this);
    actRun_->setShortcut(QKeySequence(QStringLiteral("Ctrl+F5")));
    actRun_->setStatusTip(tr("Run the program from the last build "
                              "(without rebuilding)"));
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

    // The build environment (compilers, debugger, clangd, ...) comes from the
    // settings' kits in config/*.json — there is no hard-coded GCC/Clang/MSVC
    // menu any more. These three actions manage the configuration files instead.
    actSettings_ = new QAction(tr("&Settings..."), this);
    actSettings_->setShortcut(QKeySequence::Preferences);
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
        }
    });

    actRedo_ = new QAction(tr("&Redo"), this);
    actRedo_->setShortcuts({QKeySequence::Redo,
                            QKeySequence(QStringLiteral("Ctrl+Shift+Z"))});
    actRedo_->setStatusTip(tr("Redo the last undone change"));
    connect(actRedo_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->redo();
        }
    });

    actCut_ = new QAction(tr("Cu&t"), this);
    actCut_->setShortcut(QKeySequence::Cut);
    actCut_->setStatusTip(tr("Cut the selection to the clipboard"));
    connect(actCut_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->cut();
        }
    });

    actCopy_ = new QAction(tr("&Copy"), this);
    actCopy_->setShortcut(QKeySequence::Copy);
    actCopy_->setStatusTip(tr("Copy the selection to the clipboard"));
    connect(actCopy_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->copy();
        }
    });

    actPaste_ = new QAction(tr("&Paste"), this);
    actPaste_->setShortcut(QKeySequence::Paste);
    actPaste_->setStatusTip(tr("Paste the clipboard at the cursor"));
    connect(actPaste_, &QAction::triggered, this, [this] {
        if (CodeEditor* ed = currentEditor()) {
            ed->paste();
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
        tr("Jump to the declaration of the symbol at the cursor (clangd)"));
    connect(actGotoDeclaration_, &QAction::triggered, this,
            [this] { requestNavigation(0); });

    actGotoImplementation_ = new QAction(tr("Go to &Implementation"), this);
    actGotoImplementation_->setShortcut(
        QKeySequence(QStringLiteral("Ctrl+F11")));
    actGotoImplementation_->setStatusTip(
        tr("Jump to the implementation of the symbol at the cursor (clangd)"));
    connect(actGotoImplementation_, &QAction::triggered, this,
            [this] { requestNavigation(1); });

    actFindReferences_ = new QAction(tr("Find &References"), this);
    actFindReferences_->setShortcut(QKeySequence(QStringLiteral("Shift+F12")));
    actFindReferences_->setStatusTip(
        tr("List every usage of the symbol at the cursor (clangd)"));
    connect(actFindReferences_, &QAction::triggered, this,
            [this] { requestNavigation(2); });

    actGoToSymbol_ = new QAction(tr("Go to &Symbol in File"), this);
    actGoToSymbol_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    actGoToSymbol_->setStatusTip(
        tr("Filter the symbols of the current document (clangd)"));
    connect(actGoToSymbol_, &QAction::triggered, this,
            [this] { showSymbolSearch(); });

    actRenameSymbol_ = new QAction(tr("Rename S&ymbol..."), this);
    actRenameSymbol_->setShortcut(
        QKeySequence(QStringLiteral("Ctrl+Shift+R")));
    actRenameSymbol_->setStatusTip(
        tr("Rename the symbol at the cursor across the project (clangd)"));
    connect(actRenameSymbol_, &QAction::triggered, this,
            [this] { renameSymbolAtCursor(); });

    actQuickFix_ = new QAction(tr("&Quick Fix..."), this);
    actQuickFix_->setShortcut(QKeySequence(QStringLiteral("Ctrl+.")));
    actQuickFix_->setStatusTip(
        tr("Show code actions for the diagnostics on the caret line (clangd)"));
    connect(actQuickFix_, &QAction::triggered, this,
            [this] { requestQuickFix(); });

    // --- include sorting --------------------------------------------------
    actSortIncludes_ = new QAction(tr("Sort &Includes"), this);
    actSortIncludes_->setStatusTip(
        tr("Sort each block of #include directives, keeping blank lines and "
           "conditionals as block boundaries"));
    connect(actSortIncludes_, &QAction::triggered, this,
            [this] { sortIncludesInEditor(); });

    // --- package manager --------------------------------------------------
    actPackageManager_ = new QAction(tr("&Package Manager..."), this);
    actPackageManager_->setStatusTip(
        tr("Search, install and remove packages with vcpkg, Conan, apt, "
           "brew or winget, and copy the CMake flag that finds them"));
    connect(actPackageManager_, &QAction::triggered, this,
            [this] { showPackageManager(); });

    actBlameFile_ = new QAction(tr("&Blame File"), this);
    actBlameFile_->setStatusTip(
        tr("Show which commit last touched each block of the active file"));
    connect(actBlameFile_, &QAction::triggered, this,
            [this] { showBlameForActiveFile(); });

    actBlameGutter_ = new QAction(tr("Blame &Column"), this);
    actBlameGutter_->setCheckable(true);
    actBlameGutter_->setStatusTip(
        tr("Show the author and date of every line in a column beside the "
           "code; the column follows the active tab"));
    connect(actBlameGutter_, &QAction::toggled, this, [this](bool on) {
        if (!on) {
            clearBlameGutters();
            statusBar()->showMessage(tr("Blame column hidden"), 2000);
            return;
        }
        // Turning the column on is a request for the active file's blame,
        // not a mode that fills in whenever the user happens to ask again.
        showBlameForActiveFile();
    });

    // --- debugger symbols --------------------------------------------------
    actDebugSymbols_ = new QAction(tr("Symbol &Settings..."), this);
    actDebugSymbols_->setStatusTip(
        tr("How the debugger shows values: pretty printers, enumerators, "
           "dynamic types, source maps, symbol search paths and Natvis files"));
    connect(actDebugSymbols_, &QAction::triggered, this,
            [this] { showDebugSymbolSettings(); });

    // --- hierarchies ------------------------------------------------------
    actCallHierarchy_ = new QAction(tr("Call &Hierarchy"), this);
    actCallHierarchy_->setStatusTip(
        tr("Who calls this function, and what it calls (clangd)"));
    connect(actCallHierarchy_, &QAction::triggered, this,
            [this] { showCallHierarchy(); });

    actTypeHierarchy_ = new QAction(tr("&Type Hierarchy"), this);
    actTypeHierarchy_->setStatusTip(
        tr("Base and derived types of the class under the caret (clangd)"));
    connect(actTypeHierarchy_, &QAction::triggered, this,
            [this] { showTypeHierarchy(); });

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
        tr("Reindent and rebrace the whole file with clang-format.\n"
           "A .clang-format in the project wins; %1 is the fallback style.")
            .arg(QString::fromLatin1(LightCpp::App::CodeFormatter::kFallbackStyle)));
    connect(actFormat_, &QAction::triggered, this, &MainWindow::onFormatDocument);

    // --- batch formatting -----------------------------------------------
    actFormatFolder_ = new QAction(tr("Format Fol&der..."), this);
    actFormatFolder_->setStatusTip(
        tr("Reindent every C/C++ file under a folder with clang-format. "
           "A .clang-format in the tree wins; %1 is the fallback style. "
           "At/above %2 files you are asked to confirm first.")
            .arg(QString::fromLatin1(LightCpp::App::CodeFormatter::kFallbackStyle))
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
        tr("Open a CMakeLists.txt or a Dev-C++ .dev project"));
    connect(actOpenProject_, &QAction::triggered, this, &MainWindow::onOpenProject);

    actConfigureProject_ = new QAction(tr("&Configure Project"), this);
    actConfigureProject_->setStatusTip(
        tr("Create the build tree for the selected configuration with CMake"));
    connect(actConfigureProject_, &QAction::triggered, this,
            &MainWindow::onConfigureProject);

    actBuildProject_ = new QAction(QIcon::fromTheme(QStringLiteral("run-build")),
                                   tr("&Build Project"), this);
    actBuildProject_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+B")));
    actBuildProject_->setStatusTip(
        tr("Configure if needed, then build the whole project"));
    connect(actBuildProject_, &QAction::triggered, this, &MainWindow::onBuildProject);

    actRunProject_ = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-start")),
                                 tr("Run Pro&ject"), this);
    // F6, not Ctrl+Shift+F5: that one is already Stop Debugging, and two
    // actions on the same key means neither works reliably — the menu shows
    // the same shortcut twice and which one fires depends on enable state.
    actRunProject_->setShortcut(QKeySequence(Qt::Key_F6));
    actRunProject_->setStatusTip(
        tr("Run the executable the last project build produced"));
    connect(actRunProject_, &QAction::triggered, this, &MainWindow::onRunProject);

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

    actGitLog_ = new QAction(tr("Show &Log"), this);
    actGitLog_->setStatusTip(tr("git log --oneline for the current repository"));
    connect(actGitLog_, &QAction::triggered, this, &MainWindow::onGitLog);

    actGitDiff_ = new QAction(tr("Diff &Working Tree"), this);
    actGitDiff_->setStatusTip(tr("Show the unstaged changes of the active file"));
    connect(actGitDiff_, &QAction::triggered, this, [this] { showGitDiff(false); });

    actGitSideBySide_ = new QAction(tr("Side-by-Side &Diff..."), this);
    actGitSideBySide_->setStatusTip(
        tr("Show the active file's changes in two columns, with the changed "
           "characters highlighted"));
    connect(actGitSideBySide_, &QAction::triggered, this,
            [this] { showSideBySideDiff(false); });

    actGitDiffStaged_ = new QAction(tr("Diff &Staged"), this);
    actGitDiffStaged_->setStatusTip(tr("Show the staged changes of the active file"));
    connect(actGitDiffStaged_, &QAction::triggered, this, [this] { showGitDiff(true); });

    actGitClone_ = new QAction(tr("Cl&one Repository..."), this);
    actGitClone_->setStatusTip(
        tr("Copy a remote repository and open it as the project"));
    connect(actGitClone_, &QAction::triggered, this, [this] { showCloneDialog(); });

    actGitInit_ = new QAction(tr("&Initialise Repository"), this);
    actGitInit_->setStatusTip(tr("git init in the directory git would run in"));
    connect(actGitInit_, &QAction::triggered, this, &MainWindow::onGitInit);

    actGitBranches_ = new QAction(tr("&Branches, Tags and Remotes..."), this);
    actGitBranches_->setStatusTip(
        tr("Manage branches, tags, remotes and stashes; abort or continue an\n"
           "interrupted merge, rebase, cherry-pick or revert"));
    connect(actGitBranches_, &QAction::triggered, this, [this] {
        const QString directory = gitWorkingDirectory();
        GitBranchDialog dialog(directory, this);
        connect(&dialog, &GitBranchDialog::message, this, [this](const QString& text) {
            outputPanel_->showChannel(OutputPanel::ChannelGit);
            outputPanel_->appendGitOutput(text);
        });
        dialog.exec();
        // The dialog can switch branches or finish a rebase: the window's
        // cached status belongs to the branch that is no longer checked out.
        syncGitWorkingDirectory();
        onGitRefresh();
    });

    // --- the project-wide panels (§七, §十) ---
    // Both need the project root and the build tree, and both are only
    // meaningful once a project is open, so they are refreshed on demand
    // rather than kept in sync with every project mutation.
    const auto refreshProjectPanels = [this] {
        const QString root = projectRootDirectory();
        QString build;
        if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
            build = LightCpp::Project::buildDirectory(*cmakeProject_, buildConfiguration());
        }
        if (testPanel_ != nullptr) {
            testPanel_->setProject(projectPath_, build);
        }
        if (analysisPanel_ != nullptr) {
            // clang-tidy takes one translation unit per invocation. Feed it the
            // project's own sources; skipping the build tree matters, because
            // the generated files there are not what the user wants a report
            // about (and they are usually a stale mirror of the same code).
            QStringList sources;
            if (!root.isEmpty()) {
                QDirIterator it(root,
                                {QStringLiteral("*.cpp"), QStringLiteral("*.cc"),
                                 QStringLiteral("*.cxx"), QStringLiteral("*.c"),
                                 QStringLiteral("*.hpp"), QStringLiteral("*.h")},
                                QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
                while (it.hasNext() && sources.size() < 200) {
                    const QString path = it.next();
                    if (build.startsWith(root) && path.startsWith(build)) {
                        continue;
                    }
                    if (path.contains(QLatin1String("/third_party/"))
                        || path.contains(QLatin1String("/build/"))) {
                        continue;
                    }
                    sources << path;
                }
            }
            analysisPanel_->setProject(root, build, sources);
        }
    };

    actTestExplorer_ = new QAction(tr("&Test Explorer"), this);
    actTestExplorer_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    actTestExplorer_->setStatusTip(tr("Discover, run and rerun the project's tests"));
    connect(actTestExplorer_, &QAction::triggered, this, [this, refreshProjectPanels] {
        refreshProjectPanels();
        if (sideTabs_ != nullptr && testPanel_ != nullptr) {
            sideTabs_->setCurrentWidget(testPanel_);
        }
    });

    actAnalyze_ = new QAction(tr("Static &Analysis"), this);
    actAnalyze_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+A")));
    actAnalyze_->setStatusTip(tr("Run cppcheck / clang-tidy and the complexity scan"));
    connect(actAnalyze_, &QAction::triggered, this, [this, refreshProjectPanels] {
        refreshProjectPanels();
        if (sideTabs_ != nullptr && analysisPanel_ != nullptr) {
            sideTabs_->setCurrentWidget(analysisPanel_);
        }
    });

    actCallGraph_ = new QAction(tr("Call &Graph"), this);
    actCallGraph_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+G")));
    actCallGraph_->setStatusTip(
        tr("The functions this one calls, and what they call (clangd)"));
    connect(actCallGraph_, &QAction::triggered, this,
            [this] { showCallGraph(); });

    actClassBrowser_ = new QAction(tr("Class &Browser"), this);
    actClassBrowser_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+B")));
    actClassBrowser_->setStatusTip(
        tr("The classes of the active file and what is inside them"));
    connect(actClassBrowser_, &QAction::triggered, this,
            [this] { showClassBrowser(); });

    actCommandPalette_ = new QAction(tr("Command &Palette..."), this);    actCommandPalette_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+P")));
    actCommandPalette_->setStatusTip(tr("Run any menu command by name"));
    connect(actCommandPalette_, &QAction::triggered, this, [this] {
        // Every action the window owns, so plugin-registered entries show up
        // in the palette for free once they have an object name.
        CommandPalette palette(findChildren<QAction*>(), this);
        palette.exec();
    });

    actMarkdownPreview_ = new QAction(tr("Preview &Markdown / RST"), this);
    actMarkdownPreview_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+M")));
    actMarkdownPreview_->setStatusTip(tr("Render the active Markdown or reStructuredText file"));
    connect(actMarkdownPreview_, &QAction::triggered, this, &MainWindow::onMarkdownPreview);

    actGitRefresh_->setEnabled(false);
    actGitStageAll_->setEnabled(false);
    actGitUnstageAll_->setEnabled(false);
    actGitCommit_->setEnabled(false);
    actGitLog_->setEnabled(false);
    actGitDiff_->setEnabled(false);
    actGitDiffStaged_->setEnabled(false);

    // Stable object names: this is the address space plugins use through
    // IdeServices::setActionText / actionText. The names are the ids the
    // plugin API documents (e.g. "actionNew", "actionBuildProject").
    const QHash<QAction*, QString> actionNames = {
        {actNew_, "actionNew"},
        {actOpen_, "actionOpen"},
        {actOpenFolder_, "actionOpenFolder"},
        {actSave_, "actionSave"},
        {actSaveAll_, "actionSaveAll"},
        {actExit_, "actionExit"},
        {actToggleExplorer_, "actionToggleExplorer"},
        {actToggleOutput_, "actionToggleOutput"},
        {actSyntaxCheck_, "actionSyntaxCheck"},
        {actCompile_, "actionCompile"},
        {actCompileRun_, "actionCompileRun"},
        {actRun_, "actionRun"},
        {actStopRun_, "actionStopRun"},
        {actToggleBreakpoint_, "actionToggleBreakpoint"},
        {actDebugStart_, "actionDebugStart"},
        {actDebugStop_, "actionDebugStop"},
        {actDebugContinue_, "actionDebugContinue"},
        {actDebugStepOver_, "actionDebugStepOver"},
        {actDebugStepInto_, "actionDebugStepInto"},
        {actDebugStepOut_, "actionDebugStepOut"},
        {actSettings_, "actionSettings"},
        {actReloadSettings_, "actionReloadSettings"},
        {actOpenConfigDir_, "actionOpenConfigDir"},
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
        {actConfigureProject_, "actionConfigureProject"},
        {actBuildProject_, "actionBuildProject"},
        {actRunProject_, "actionRunProject"},
        {actCloseProject_, "actionCloseProject"},
        {actGitRefresh_, "actionGitRefresh"},
        {actGitStageAll_, "actionGitStageAll"},
        {actGitUnstageAll_, "actionGitUnstageAll"},
        {actGitCommit_, "actionGitCommit"},
        {actGitLog_, "actionGitLog"},
        {actGitDiff_, "actionGitDiff"},
        {actGitSideBySide_, "actionGitSideBySide"},
        {actGitDiffStaged_, "actionGitDiffStaged"},
        {actGitClone_, "actionGitClone"},
        {actGitInit_, "actionGitInit"},
        {actGitBranches_, "actionGitBranches"},
        {actTestExplorer_, "actionTestExplorer"},
        {actAnalyze_, "actionAnalyze"},
        {actCommandPalette_, "actionCommandPalette"},
        {actMarkdownPreview_, "actionMarkdownPreview"},
        {actSortIncludes_, "actionSortIncludes"},
        {actCallHierarchy_, "actionCallHierarchy"},
        {actTypeHierarchy_, "actionTypeHierarchy"},
        {actPackageManager_, "actionPackageManager"},
        {actBlameFile_, "actionBlameFile"},
        {actBlameGutter_, "actionBlameGutter"},
        {actDebugSymbols_, "actionDebugSymbols"},
        {actClassBrowser_, "actionClassBrowser"},
        {actCallGraph_, "actionCallGraph"},
    };
    for (auto it = actionNames.constBegin(); it != actionNames.constEnd();
         ++it) {
        it.key()->setObjectName(it.value());
    }
}

void MainWindow::createMenuBar()
{
    // Every menu carries a stable objectName: plugins address menus by id
    // (ide.ui.setMenuTitle("menuFile", ...)), so the ids are contract.
    auto* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->setObjectName(QStringLiteral("menuFile"));
    fileMenu->addAction(actNew_);
    fileMenu->addAction(actOpen_);
    fileMenu->addAction(actOpenFolder_);
    fileMenu->addSeparator();
    fileMenu->addAction(actSave_);
    fileMenu->addAction(actSaveAll_);
    fileMenu->addSeparator();
    fileMenu->addAction(actExit_);

    auto* editMenu = menuBar()->addMenu(tr("&Edit"));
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
    editMenu->addAction(actSearchInProject_);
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
    editMenu->addAction(actCallHierarchy_);
    editMenu->addAction(actTypeHierarchy_);
    editMenu->addSeparator();
    editMenu->addAction(actToggleBookmark_);
    editMenu->addAction(actNextBookmark_);
    editMenu->addAction(actPrevBookmark_);
    editMenu->addSeparator();
    editMenu->addAction(actFormat_);
    editMenu->addAction(actFormatFolder_);
    editMenu->addAction(actSortIncludes_);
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

    auto* projectMenu = menuBar()->addMenu(tr("&Project"));
    projectMenu->setObjectName(QStringLiteral("menuProject"));
    projectMenu->addAction(actOpenProject_);
    projectMenu->addSeparator();
    projectMenu->addAction(actConfigureProject_);
    projectMenu->addAction(actBuildProject_);
    projectMenu->addAction(actRunProject_);
    projectMenu->addSeparator();
    projectMenu->addAction(actFormatProject_);
    projectMenu->addSeparator();
    projectMenu->addAction(actCloseProject_);

    auto* toolsMenu = menuBar()->addMenu(tr("&Tools"));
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
    toolsMenu->addAction(actAnalyze_);
    toolsMenu->addSeparator();
    toolsMenu->addAction(actCommandPalette_);
    toolsMenu->addSeparator();
    toolsMenu->addAction(actPackageManager_);
    toolsMenu->addSeparator();
    externalToolsMenu_ = toolsMenu->addMenu(tr("E&xternal Tools"));
    externalToolsMenu_->setObjectName(QStringLiteral("menuExternalTools"));
    actManageExternalTools_ = new QAction(tr("Manage External Tools..."), this);
    actManageExternalTools_->setObjectName(QStringLiteral("actionManageExternalTools"));
    actManageExternalTools_->setStatusTip(
        tr("Define your own commands that run against the current file"));
    connect(actManageExternalTools_, &QAction::triggered, this,
            [this] { showExternalToolsDialog(); });
    rebuildExternalToolMenu();

    auto* debugMenu = menuBar()->addMenu(tr("&Debug"));
    debugMenu->setObjectName(QStringLiteral("menuDebug"));
    debugMenu->addAction(actToggleBreakpoint_);
    debugMenu->addSeparator();
    debugMenu->addAction(actDebugStart_);
    debugMenu->addAction(actDebugStop_);
    debugMenu->addSeparator();
    debugMenu->addAction(actDebugContinue_);
    debugMenu->addAction(actDebugStepOver_);
    debugMenu->addAction(actDebugStepInto_);
    debugMenu->addAction(actDebugStepOut_);
    debugMenu->addSeparator();
    debugMenu->addAction(actDebugSymbols_);

    auto* viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->setObjectName(QStringLiteral("menuView"));
    viewMenu->addAction(actToggleExplorer_);
    viewMenu->addAction(actToggleOutput_);
    viewMenu->addSeparator();
    viewMenu->addAction(actTestExplorer_);
    viewMenu->addAction(actAnalyze_);
    viewMenu->addSeparator();
    viewMenu->addAction(actMarkdownPreview_);
    viewMenu->addAction(actClassBrowser_);
    viewMenu->addAction(actCallGraph_);

    auto* gitMenu = menuBar()->addMenu(tr("&Git"));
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
    gitMenu->addAction(actGitSideBySide_);
    gitMenu->addSeparator();
    gitMenu->addAction(actGitClone_);
    gitMenu->addAction(actGitInit_);
    gitMenu->addSeparator();
    gitMenu->addAction(actGitBranches_);
    gitMenu->addSeparator();
    gitMenu->addAction(actBlameFile_);

    viewMenu->addSeparator();
    viewMenu->addAction(actBlameGutter_);

    auto* helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->setObjectName(QStringLiteral("menuHelp"));
    helpMenu->addAction(actAbout_);
}

void MainWindow::createToolBar()
{
    auto* tb = addToolBar(tr("Main"));
    mainToolBar_ = tb;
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
    tb->addAction(actRunProject_);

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
    if (!kit.has_value() || kit->cCompiler.isEmpty()) {
        return {};
    }
    return QFileInfo(kit->cCompiler).absolutePath();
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
    statusLanguage_->setText(tr("C++"));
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

    statusBar()->addWidget(statusFile_, 3);
    // statusGit_ is NOT added here: a hidden permanent widget still leaves
    // its separator behind in the status bar, so the slot is inserted only
    // when a repository actually reports in (onGitStatusReady) and removed
    // again the moment it is gone.
    statusBar()->addPermanentWidget(statusLanguage_);
    statusBar()->addPermanentWidget(statusCursor_);
    statusBar()->addPermanentWidget(eolCombo_);
    statusBar()->addPermanentWidget(encodingCombo_);
}

// ---------------------------------------------------------------------------
// Slots
// ---------------------------------------------------------------------------
void MainWindow::onNewFile()
{
    const QString title = tr("Untitled-%1").arg(++untitledCounter_);
    CodeEditor* ed = createEditorTab(title);
    ed->setEncodingLabel(QStringLiteral("UTF-8"));
    // Give unsaved buffers a virtual .cpp path so the language server can
    // check them: clangd keys everything off file URIs and the extension
    // decides the parse mode. The file itself never touches the disk, but the
    // directory has to exist — clangd sets its VFS working directory to the
    // document's parent and otherwise fails with
    //   "failed to set CWD to .../lightcpp-untitled: No such file or directory"
    // on every didOpen, which it then retries for each diagnostic.
    const QString virtualDir = QDir(QDir::tempPath())
                                   .filePath(QStringLiteral("lightcpp-untitled"));
    QDir().mkpath(virtualDir);
    ed->setLintPath(QDir(virtualDir).filePath(title + QStringLiteral(".cpp")));
    updateEncodingCombo(ed);
    updateEolCombo(ed);
}

void MainWindow::onOpenFile()
{
    const QStringList paths = QFileDialog::getOpenFileNames(
        this, tr("Open Files"), QString(),
        tr("All Files (*);;C/C++ Sources (*.c *.cpp *.cc *.cxx *.h *.hpp);;"
           "CMake (*.cmake CMakeLists.txt);;Text (*.txt)"));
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
    CodeEditor* ed = currentEditor();
    if (!ed) return;

    QString path = ed->filePath();
    if (path.isEmpty()) {
        path = QFileDialog::getSaveFileName(
            this, tr("Save File"), QString(),
            tr("All Files (*);;C++ Sources (*.cpp *.h);;Text (*.txt)"));
        if (path.isEmpty()) return;
        ed->setFilePath(path);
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
        tabWidget_->setTabText(idx, QFileInfo(path).fileName());
    }
    statusFile_->setText(path);
    statusLanguage_->setText(languageFromSuffix(path));
    outputPanel_->appendBuildOutput(tr("Saved: %1").arg(path));
    // Re-sync the language server: the buffer may have moved from its
    // virtual (untitled) path to the real location, and the extension may
    // have changed the parse mode. changeDocument() sends didChange and
    // opens the document itself when the server has not seen it yet, so a
    // save no longer emits a second didOpen() for an already-open file —
    // which the shared save path would otherwise repeat on every F7 too.
    const QString oldLint = ed->lintPath();
    if (lsp_->isRunning()) {
        if (!oldLint.isEmpty() && QFileInfo(oldLint).absoluteFilePath()
                                   != QFileInfo(path).absoluteFilePath()) {
            lsp_->closeDocument(oldLint);
        }
        ed->setLintPath(path);
        if (isCppLikeFile(path)) {
            lsp_->changeDocument(path, ed->toPlainText());
        }
    }
    // The problem list is keyed by lint path — re-key it, otherwise the
    // entries would end up orphaned under the old virtual path.
    const QString newLint = ed->lintPath();
    if (oldLint != newLint && diagnosticsByFile_.contains(oldLint)) {
        diagnosticsByFile_.insert(newLint, diagnosticsByFile_.take(oldLint));
        rebuildProblems();
    }
    // languageService.clangFormat.formatOnSave: the buffer is formatted
    // after the write. The answer is asynchronous, so the formatted text
    // lands as a modification the user saves like any other edit.
    if (formatOnSave_ && clangFormatEnabled_ && isCppLikeFile(path)) {
        onFormatDocument();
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

void MainWindow::onSaveAll()
{
    for (int i = 0; i < tabWidget_->count(); ++i) {
        tabWidget_->setCurrentIndex(i);
        onSaveFile();
    }
}

void MainWindow::onCloseTab(int index)
{
    if (qobject_cast<StartupPage*>(tabWidget_->widget(index)) != nullptr) {
        // The start page owns no buffer; its close goes through the shared
        // path, which removes the tab and deletes the page.
        closeStartupTab();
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
            && isCppLikeFile(lintPath)) {
            lsp_->closeDocument(lintPath);
        }
        // The buffer is going away — drop its Problems entries too.
        if (diagnosticsByFile_.remove(lintPath) > 0) {
            rebuildProblems();
        }
        watchEditorFile(ed, false);
    }
    tabWidget_->removeTab(index);
}

void MainWindow::onFileActivated(const QString& path)
{
    openFileInTab(path);
    // Opening a file elsewhere can move the whole session into a different
    // repository, so the git pane follows the active file.
    syncGitWorkingDirectory();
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
    QMessageBox::about(this, tr("About LightC++"),
        tr("<h3>LightC++</h3>"
           "<p>A lightweight C/C++ IDE built with Qt6.</p>"
           "<p>Modules: LightCppCore (UTF-8), LightCppText (encoding detection), "
           "LightCppApp (GUI).</p>"
           "<p>Version: %1 &mdash; plugin-ecosystem release.</p>").arg(QApplication::applicationVersion()));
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
    const bool hasEditor = currentEditor() != nullptr;
    actUndo_->setEnabled(hasEditor);
    actRedo_->setEnabled(hasEditor);
    actCut_->setEnabled(hasEditor);
    actCopy_->setEnabled(hasEditor);
    // Paste also needs something on the clipboard.
    actPaste_->setEnabled(hasEditor
                          && !QGuiApplication::clipboard()->text().isEmpty());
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
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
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


// ---------------------------------------------------------------------------
// Include sorting
// ---------------------------------------------------------------------------

LightCpp::Workbench::Editor::IncludeOrder MainWindow::includeOrderSetting() const
{
    // The order is a personal preference rather than a project property, so
    // it lives in the user's config. Until there is a settings page for it,
    // an environment variable is the honest place: it is discoverable, it
    // does not invent a JSON key the model would then strip on save, and the
    // default below is what most C++ projects do.
    const QByteArray raw = qgetenv("LIGHTCPP_INCLUDE_ORDER").toLower();
    if (raw == "alphabetical") {
        return LightCpp::Workbench::Editor::IncludeOrder::Alphabetical;
    }
    if (raw == "systemfirst" || raw == "system-first") {
        return LightCpp::Workbench::Editor::IncludeOrder::SystemFirst;
    }
    return LightCpp::Workbench::Editor::IncludeOrder::SystemLast;
}

void MainWindow::sortIncludesInEditor()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr) {
        return;
    }
    if (ed->isReadOnly()) {
        statusBar()->showMessage(tr("Sort Includes: the document is read-only"), 4000);
        return;
    }

    LightCpp::Workbench::Editor::IncludeSortOptions options;
    options.order = includeOrderSetting();
    const LightCpp::Workbench::Editor::IncludeSortResult result =
        LightCpp::Workbench::Editor::sortIncludes(ed->toPlainText(), options);
    if (!result.changed) {
        // Saying "already sorted" is worth the status line: the alternative is
        // a command that appears to do nothing at all.
        statusBar()->showMessage(
            result.sortedIncludes == 0
                ? tr("Sort Includes: no include block in this file")
                : tr("Sort Includes: already sorted (%1 include(s))")
                      .arg(result.sortedIncludes),
            4000);
        return;
    }

    // One undo step, caret preserved: applyFormattedText() already does both
    // (it is what Format Document uses for the same kind of full-buffer
    // rewrite), so the two commands behave identically in the undo stack.
    ed->applyFormattedText(result.text);
    statusBar()->showMessage(
        tr("Sorted %1 include(s) in %2 block(s)")
            .arg(result.sortedIncludes)
            .arg(result.groups),
        4000);
}

// ---------------------------------------------------------------------------
// Call / type hierarchy
// ---------------------------------------------------------------------------

/// The dialog both hierarchy commands use: a tree of the answer, and a jump
/// when an entry is activated. Kept local to this file because it has no state
/// beyond the tree it was handed.
class HierarchyDialog : public QDialog {
    Q_OBJECT
public:
    HierarchyDialog(const QString& title, QWidget* parent)
        : QDialog(parent)
    {
        setWindowTitle(title);
        setAttribute(Qt::WA_DeleteOnClose);
        resize(560, 480);
        auto* layout = new QVBoxLayout(this);
        tree_ = new QTreeWidget(this);
        tree_->setHeaderLabels({QObject::tr("Symbol"), QObject::tr("Location")});
        tree_->setRootIsDecorated(true);
        tree_->setUniformRowHeights(true);
        layout->addWidget(tree_, 1);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
        layout->addWidget(buttons);
        connect(tree_, &QTreeWidget::itemActivated, this,
                [this](QTreeWidgetItem* item, int) {
            if (item == nullptr) {
                return;
            }
            const QString path = item->data(0, Qt::UserRole).toString();
            if (path.isEmpty()) {
                return;
            }
            Q_EMIT activated(path, item->data(0, Qt::UserRole + 1).toInt());
        });
    }

    QTreeWidgetItem* addItem(QTreeWidgetItem* parent,
                             const LightCpp::Workbench::Lsp::HierarchyItem& entry,
                             const QString& suffix = QString())
    {
        auto* item = parent != nullptr ? new QTreeWidgetItem(parent)
                                       : new QTreeWidgetItem(tree_);
        const QString detail = entry.detail.isEmpty()
                                   ? entry.name
                                   : QStringLiteral("%1 — %2").arg(entry.name, entry.detail);
        item->setText(0, detail + suffix);
        const QString path =
            LightCpp::Workbench::Lsp::pathFromUri(entry.uri);
        item->setText(1, path.isEmpty()
                             ? QString()
                             : QStringLiteral("%1:%2")
                                   .arg(QFileInfo(path).fileName())
                                   .arg(entry.selectionRange.startLine + 1));
        item->setData(0, Qt::UserRole, path);
        item->setData(0, Qt::UserRole + 1, entry.selectionRange.startLine);
        item->setData(0, Qt::UserRole + 2, entry.selectionRange.startColumn);
        if (parent != nullptr) {
            tree_->expandItem(parent);
        }
        return item;
    }

    QTreeWidget* tree() const { return tree_; }

    /// Emitted when an entry is activated: the file to open and the 0-based
    /// line to put the caret on.
    void activated(const QString& filePath, int line);

private:
    QTreeWidget* tree_ = nullptr;
};

#include "MainWindow.moc"

// Qt::moc emits the Q_OBJECT plumbing into the .moc file, but a non-queued
// signal still needs its out-of-line definition to satisfy the linker. The
// dialog is constructor-only; this is the one line the class needs.
void HierarchyDialog::activated(const QString& filePath, int line)
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
    Q_UNUSED(filePath)
    Q_UNUSED(line)
}

void MainWindow::showCallHierarchy()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || lsp_ == nullptr || !lsp_->isRunning()) {
        statusBar()->showMessage(tr("Call hierarchy needs the language server"), 4000);
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty()) {
        return;
    }
    const QTextCursor cursor = ed->textCursor();
    const int line = cursor.blockNumber();
    const int column = cursor.positionInBlock();
    lsp_->changeDocument(lintPath, ed->toPlainText());

    // prepareCallHierarchy then two follow-ups (incoming and outgoing) — the
    // dialog is filled as they arrive, so it opens immediately rather than
    // after three round trips.
    const int prepareId = lsp_->requestCallHierarchy(lintPath, line, column);
    if (prepareId <= 0) {
        return;
    }
    auto* dialog = new HierarchyDialog(tr("Call Hierarchy"), this);
    connect(dialog, &HierarchyDialog::activated, this,
            [this](const QString& path, int targetLine) {
        if (openFileInTab(path) != nullptr) {
            gotoLine(targetLine);
            if (CodeEditor* target = currentEditor()) {
                target->setFocus();
            }
        }
    });
    dialog->show();

    // The prepare answer names the function; the two call lists hang under it.
    auto* state = new QObject(dialog);
    state->setObjectName(QStringLiteral("callHierarchyState"));
    connect(lsp_, &LightCpp::App::LanguageServerClient::rawResponseReady,
            state, [this, dialog, state](int requestId, const QString& method,
                                         const QJsonValue& result) {
        if (method != QLatin1String("textDocument/prepareCallHierarchy")
            && method != QLatin1String("callHierarchy/incomingCalls")
            && method != QLatin1String("callHierarchy/outgoingCalls")) {
            return;
        }
        if (method == QLatin1String("textDocument/prepareCallHierarchy")) {
            const QList<LightCpp::Workbench::Lsp::HierarchyItem> items =
                LightCpp::Workbench::Lsp::parseHierarchyItems(result);
            if (items.isEmpty()) {
                statusBar()->showMessage(
                    tr("Call Hierarchy: the caret is not on a function"), 4000);
                dialog->close();
                return;
            }
            const auto& item = items.first();
            QTreeWidgetItem* root = dialog->addItem(nullptr, item);
            // Keep the opaque `data` member: the follow-up requests must echo
            // it verbatim or the server answers about nothing.
            const QJsonObject raw = result.toArray().first().toObject();
            const int outgoing = lsp_->requestOutgoingCalls(raw);
            const int incoming = lsp_->requestIncomingCalls(raw);
            state->setProperty("outgoingId", outgoing);
            state->setProperty("incomingId", incoming);
            state->setProperty("root", QVariant::fromValue<qulonglong>(
                                          reinterpret_cast<qulonglong>(root)));
            return;
        }
        const auto rootPointer =
            reinterpret_cast<QTreeWidgetItem*>(state->property("root").toULongLong());
        if (rootPointer == nullptr) {
            return;
        }
        const bool incoming = (requestId == state->property("incomingId").toInt());
        auto* group = new QTreeWidgetItem(rootPointer);
        group->setText(0, incoming ? tr("Called by") : tr("Calls"));
        const QList<LightCpp::Workbench::Lsp::CallEdge> edges =
            LightCpp::Workbench::Lsp::parseCallEdges(result);
        if (edges.isEmpty()) {
            auto* none = new QTreeWidgetItem(group);
            none->setText(0, tr("(none)"));
            none->setDisabled(true);
        }
        for (const auto& edge : edges) {
            dialog->addItem(group, edge.item);
        }
        dialog->tree()->expandItem(rootPointer);
    });
}

void MainWindow::showTypeHierarchy()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || lsp_ == nullptr || !lsp_->isRunning()) {
        statusBar()->showMessage(tr("Type hierarchy needs the language server"), 4000);
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty()) {
        return;
    }
    const QTextCursor cursor = ed->textCursor();
    lsp_->changeDocument(lintPath, ed->toPlainText());
    const int prepareId =
        lsp_->requestTypeHierarchy(lintPath, cursor.blockNumber(),
                                   cursor.positionInBlock());
    if (prepareId <= 0) {
        return;
    }
    auto* dialog = new HierarchyDialog(tr("Type Hierarchy"), this);
    connect(dialog, &HierarchyDialog::activated, this,
            [this](const QString& path, int targetLine) {
        if (openFileInTab(path) != nullptr) {
            gotoLine(targetLine);
            if (CodeEditor* target = currentEditor()) {
                target->setFocus();
            }
        }
    });
    dialog->show();

    auto* state = new QObject(dialog);
    connect(lsp_, &LightCpp::App::LanguageServerClient::rawResponseReady,
            state, [this, dialog, state](int requestId, const QString& method,
                                         const QJsonValue& result) {
        if (method != QLatin1String("textDocument/prepareTypeHierarchy")
            && method != QLatin1String("typeHierarchy/supertypes")
            && method != QLatin1String("typeHierarchy/subtypes")) {
            return;
        }
        if (method == QLatin1String("textDocument/prepareTypeHierarchy")) {
            const QList<LightCpp::Workbench::Lsp::HierarchyItem> items =
                LightCpp::Workbench::Lsp::parseHierarchyItems(result);
            if (items.isEmpty()) {
                statusBar()->showMessage(
                    tr("Type Hierarchy: the caret is not on a type"), 4000);
                dialog->close();
                return;
            }
            QTreeWidgetItem* root = dialog->addItem(nullptr, items.first());
            const QJsonObject raw = result.toArray().first().toObject();
            state->setProperty("superId", lsp_->requestSupertypes(raw));
            state->setProperty("subId", lsp_->requestSubtypes(raw));
            state->setProperty("root", QVariant::fromValue<qulonglong>(
                                          reinterpret_cast<qulonglong>(root)));
            return;
        }
        auto* rootPointer =
            reinterpret_cast<QTreeWidgetItem*>(state->property("root").toULongLong());
        if (rootPointer == nullptr) {
            return;
        }
        const bool base = (requestId == state->property("superId").toInt());
        auto* group = new QTreeWidgetItem(rootPointer);
        group->setText(0, base ? tr("Base types") : tr("Derived types"));
        const QList<LightCpp::Workbench::Lsp::HierarchyItem> items =
            LightCpp::Workbench::Lsp::parseHierarchyItems(result);
        if (items.isEmpty()) {
            auto* none = new QTreeWidgetItem(group);
            none->setText(0, tr("(none)"));
            none->setDisabled(true);
        }
        for (const auto& item : items) {
            dialog->addItem(group, item);
        }
        dialog->tree()->expandItem(rootPointer);
    });
}

// --- class browser ---------------------------------------------------------

namespace {

/// The one-word label for a LSP SymbolKind, for the class list and the
/// member rows. Kept next to the class browser rather than in the model
/// because it is a display decision, not a fact about the protocol.
QString symbolKindLabel(int kind)
{
    using namespace LightCpp::Workbench::Lsp;
    switch (kind) {
    case SymbolKind::Class:
        return QStringLiteral("class");
    case SymbolKind::Struct:
        return QStringLiteral("struct");
    case SymbolKind::Interface:
        return QStringLiteral("interface");
    case SymbolKind::Object:
        return QStringLiteral("object");
    case SymbolKind::Method:
        return QStringLiteral("method");
    case SymbolKind::Constructor:
        return QStringLiteral("ctor");
    case SymbolKind::Operator:
        return QStringLiteral("operator");
    case SymbolKind::Field:
        return QStringLiteral("field");
    case SymbolKind::Property:
        return QStringLiteral("property");
    case SymbolKind::Enum:
        return QStringLiteral("enum");
    case SymbolKind::EnumMember:
        return QStringLiteral("enumerator");
    case SymbolKind::Function:
        return QStringLiteral("function");
    case SymbolKind::Variable:
        return QStringLiteral("variable");
    case SymbolKind::Constant:
        return QStringLiteral("constant");
    case SymbolKind::Namespace:
        return QStringLiteral("namespace");
    case SymbolKind::Event:
        return QStringLiteral("event");
    case SymbolKind::TypeParameter:
        return QStringLiteral("template");
    default:
        return QString();
    }
}

}  // namespace

void MainWindow::showClassBrowser()
{
    if (classBrowserDock_ == nullptr) {
        classBrowserDock_ = new QDockWidget(tr("Classes"), this);
        classBrowserDock_->setObjectName(QStringLiteral("classBrowserDock"));
        classBrowserDock_->setAllowedAreas(Qt::LeftDockWidgetArea
                                           | Qt::RightDockWidgetArea);

        auto* body = new QWidget(classBrowserDock_);
        auto* layout = new QVBoxLayout(body);
        layout->setContentsMargins(4, 4, 4, 4);
        layout->setSpacing(4);

        classFilter_ = new QLineEdit(body);
        classFilter_->setObjectName(QStringLiteral("classBrowserFilter"));
        classFilter_->setPlaceholderText(tr("Filter classes..."));
        classFilter_->setClearButtonEnabled(true);
        layout->addWidget(classFilter_);

        auto* splitter = new QSplitter(Qt::Vertical, body);
        classList_ = new QListWidget(splitter);
        classList_->setObjectName(QStringLiteral("classBrowserList"));
        classList_->setUniformItemSizes(true);
        classMembers_ = new QTreeWidget(splitter);
        classMembers_->setObjectName(QStringLiteral("classBrowserMembers"));
        classMembers_->setColumnCount(2);
        classMembers_->setHeaderLabels({tr("Member"), tr("Kind")});
        classMembers_->setUniformRowHeights(true);
        classMembers_->setRootIsDecorated(false);
        splitter->addWidget(classList_);
        splitter->addWidget(classMembers_);
        splitter->setStretchFactor(0, 1);
        splitter->setStretchFactor(1, 2);
        layout->addWidget(splitter, 1);

        classDetail_ = new QLabel(body);
        classDetail_->setObjectName(QStringLiteral("classBrowserDetail"));
        classDetail_->setWordWrap(true);
        classDetail_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        // The detail is a second line of information, not a headline: keep it
        // subordinate to the member list instead of competing with it.
        classDetail_->setStyleSheet(QStringLiteral("color: palette(mid);"));
        layout->addWidget(classDetail_);

        classBrowserDock_->setWidget(body);
        addDockWidget(Qt::LeftDockWidgetArea, classBrowserDock_);
        classBrowserDock_->hide();

        // Filtering is display-time only: the server answer is cached whole,
        // so typing a prefix never costs a round trip and never reorders.
        connect(classFilter_, &QLineEdit::textChanged, this, [this] {
            classList_->clear();
            const QString needle = classFilter_->text().trimmed();
            for (int i = 0; i < classTypes_.size(); ++i) {
                const auto& type = classTypes_.at(i);
                if (!needle.isEmpty()
                    && !type.name.contains(needle, Qt::CaseInsensitive)) {
                    continue;
                }
                auto* row = new QListWidgetItem(
                    QStringLiteral("%1  %2").arg(symbolKindLabel(type.kind),
                                                 type.name),
                    classList_);
                row->setData(Qt::UserRole, i);
            }
            if (classList_->count() > 0) {
                classList_->setCurrentRow(0);
            } else {
                classMembers_->clear();
                classDetail_->clear();
            }
        });

        connect(classList_, &QListWidget::currentItemChanged, this,
                [this](QListWidgetItem* current) {
            classMembers_->clear();
            if (current == nullptr) {
                classDetail_->clear();
                return;
            }
            const int index = current->data(Qt::UserRole).toInt();
            if (index < 0 || index >= classTypes_.size()) {
                classDetail_->clear();
                return;
            }
            const auto& type = classTypes_.at(index);
            QString detail = type.detail;
            if (!type.baseClasses.isEmpty()) {
                detail += tr("  |  inherits %1").arg(type.baseClasses);
            }
            detail += tr("  |  %n member(s)", nullptr, int(type.members.size()));
            classDetail_->setText(detail);
            for (const auto& member : type.members) {
                auto* row = new QTreeWidgetItem(classMembers_);
                row->setText(0, member.name);
                row->setText(1, symbolKindLabel(member.kind));
                // Keep the detail as the tooltip: it is the full signature,
                // which is too wide for a column but exactly what you want
                // when hovering a name you do not recognise.
                if (!member.detail.isEmpty()) {
                    row->setToolTip(0, member.detail);
                }
                row->setData(0, Qt::UserRole, member.line);
                row->setData(0, Qt::UserRole + 1, member.column);
            }
            if (type.members.isEmpty()) {
                auto* none = new QTreeWidgetItem(classMembers_);
                none->setText(0, tr("(no members)"));
                none->setDisabled(true);
            }
        });

        // A double click is a navigation intent; a single click is a reading
        // intent. Navigating on selection would fight the person scrolling.
        connect(classMembers_, &QTreeWidget::itemDoubleClicked, this,
                [this](QTreeWidgetItem* item, int) {
            if (item == nullptr) {
                return;
            }
            jumpToClassBrowserItem(item->data(0, Qt::UserRole).toInt(),
                                   item->data(0, Qt::UserRole + 1).toInt());
        });
        connect(classList_, &QListWidget::itemDoubleClicked, this,
                [this](QListWidgetItem* item) {
            if (item == nullptr) {
                return;
            }
            const int index = item->data(Qt::UserRole).toInt();
            if (index < 0 || index >= classTypes_.size()) {
                return;
            }
            const auto& type = classTypes_.at(index);
            jumpToClassBrowserItem(type.line, type.column);
        });
    }

    classBrowserDock_->show();
    classBrowserDock_->raise();
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || ed->lintPath().isEmpty()) {
        classList_->clear();
        classMembers_->clear();
        classDetail_->setText(
            tr("Open a C++ file: the class list is built by the language server."));
        return;
    }
    requestClassBrowser(ed->lintPath());
}

void MainWindow::requestClassBrowser(const QString& filePath)
{
    if (lsp_ == nullptr || !lsp_->isRunning() || filePath.isEmpty() || !isCppLikeFile(filePath)) {
        return;
    }
    if (CodeEditor* ed = currentEditor(); ed != nullptr && ed->lintPath() == filePath) {
        // Same reason as the outline: the lint didChange is debounced, so the
        // server would otherwise answer about the text before the last edit.
        lsp_->changeDocument(filePath, ed->toPlainText());
    }
    const int requestId = lsp_->requestRaw(
        QStringLiteral("textDocument/documentSymbol"),
        QJsonObject{{QStringLiteral("textDocument"),
                     QJsonObject{{QStringLiteral("uri"),
                                  LightCpp::App::LanguageServerClient::toFileUri(
                                      filePath)}}}},
        LightCpp::App::LspResponse::Kind::DocumentSymbols);
    if (requestId > 0) {
        classBrowserRequestId_ = requestId;
        classBrowserFilePath_ = filePath;
    }
}

void MainWindow::applyClassBrowser(const QString& filePath,
                                   const QJsonValue& result)
{
    if (filePath != classBrowserFilePath_) {
        return;  // an answer about a document that is no longer the subject
    }
    classTypes_ = LightCpp::Workbench::Lsp::buildClassView(result);
    if (classFilter_ != nullptr) {
        // Re-run the filter so the list reflects the new answer under the
        // current search text rather than resetting what the user typed.
        emit classFilter_->textChanged(classFilter_->text());
    }
    if (classTypes_.isEmpty()) {
        classList_->clear();
        classMembers_->clear();
        classDetail_->setText(tr("No classes or structs in this file."));
    }
}

void MainWindow::jumpToClassBrowserItem(int line, int column)
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || line < 0) {
        return;
    }
    QTextCursor cursor = ed->textCursor();
    const QTextBlock block = ed->document()->findBlockByNumber(line);
    if (!block.isValid()) {
        return;
    }
    cursor.setPosition(block.position() + qBound(0, column, block.length() - 1));
    ed->setTextCursor(cursor);
    ed->centerCursor();
    ed->setFocus();
}

// --- hover tooltip ---------------------------------------------------------

namespace {

/// HTML-escape one line, keeping a monospace font for the signature itself.
QString escapedForTooltip(const QString& text)
{
    return text.toHtmlEscaped();
}

/// True when every code block the answer carries is a comment, i.e. the
/// server answered with documentation and no declaration.
bool codeBlocksOnlyComments(const LightCpp::Workbench::Lsp::HoverInfo& hover)
{
    if (hover.codeBlocks.isEmpty()) {
        return false;
    }
    for (const auto& block : hover.codeBlocks) {
        const QString trimmed = block.second.trimmed();
        if (!trimmed.startsWith(QLatin1String("//"))
            && !trimmed.startsWith(QLatin1String("/*"))) {
            return false;
        }
    }
    return true;
}

}  // namespace

QString MainWindow::formatHoverTooltip(
    const LightCpp::Workbench::Lsp::HoverInfo& hover) const
{
    // The tooltip has two jobs and they want different presentation: the
    // signature is code and belongs in monospace with the type called out;
    // the documentation is prose and belongs readable. Concatenating the raw
    // Markdown (which is what a naive implementation does) shows the user
    // literal asterisks and backticks.
    QString html = QStringLiteral("<div style=\'font-family:sans-serif\'>");

    const QString signature = hover.primaryCode();
    if (!signature.isEmpty()) {
        html += QStringLiteral(
            "<div style=\'font-family:monospace;font-size:12px\'>%1</div>")
                    .arg(escapedForTooltip(signature));
    }

    // The type hint: only when the answer is a declaration with a name we
    // can strip, because a wrong hint teaches the wrong thing.
    QString name;
    if (CodeEditor* ed = currentEditor()) {
        QTextCursor cursor = ed->textCursor();
        cursor.select(QTextCursor::WordUnderCursor);
        if (cursor.hasSelection()) {
            name = cursor.selectedText();
        }
    }
    const LightCpp::Workbench::Lsp::TypeHint hint =
        LightCpp::Workbench::Lsp::typeHintFromHover(hover, name);
    if (hint.isValid()) {
        html += QStringLiteral(
            "<div style=\'margin-top:4px\'><i>type:</i> "
            "<span style=\'font-family:monospace\'>%1</span></div>")
                    .arg(escapedForTooltip(hint.type));
    }

    // The documentation, when the server sent any. Everything after the
    // first blank line is treated as prose: that is where clangd puts the
    // comment, and treating it as Markdown would show the `*` of a `/**` in
    // the middle of a sentence.
    const int split = hover.markdown.indexOf(QStringLiteral("\n\n"));
    QString documentation = split >= 0 ? hover.markdown.mid(split).trimmed()
                                       : QString();
    if (documentation.isEmpty() && hover.hasDocumentation()
        && codeBlocksOnlyComments(hover)) {
        documentation = hover.markdown;
    }
    if (!documentation.isEmpty()) {
        const int limit = 800;
        if (documentation.size() > limit) {
            documentation = documentation.left(limit) + QStringLiteral("...");
        }
        html += QStringLiteral(
            "<div style=\'margin-top:6px;max-width:520px\'>%1</div>")
                    .arg(escapedForTooltip(documentation).replace(
                        QStringLiteral("\n"), QStringLiteral("<br>")));
    }
    html += QStringLiteral("</div>");
    return html;
}

// --- call graph ------------------------------------------------------------

namespace {

/// How deep the walk goes. Depth 1 is "what this calls", depth 2 is "what
/// they call" — beyond that the graph stops being readable long before it
/// stops being expensive.
constexpr int kCallGraphDepth = 2;
/// A hard ceiling on nodes. clangd answers one call site at a time, so a
/// function that happens to be called from two hundred places would
/// otherwise generate two hundred follow-up requests nobody asked for.
constexpr int kCallGraphNodeLimit = 120;

/// One walk in progress: the graph, the nodes still waiting for an answer,
/// the requests already counted, and how deep each node still may expand.
struct CallGraphWalk {
    LightCpp::Workbench::Lsp::CallGraph graph;
    QString rootKey;
    /// Request id -> the item it asked about (echoed back verbatim).
    QHash<int, QJsonObject> inFlight;
    /// The depth still available below each node key.
    QHash<QString, int> remainingDepth;
    /// Requests whose answer has not arrived yet.
    int pending = 0;
    /// A node was dropped because the graph hit the ceiling.
    bool truncated = false;
};

/// The name the graph is titled by: the root function's.
QString graphTitleOf(const LightCpp::Workbench::Lsp::CallGraph& graph,
                    const QString& rootKey)
{
    const int index = graph.indexOf(rootKey);
    return index >= 0 ? graph.nodes.at(index).name : QStringLiteral("calls");
}

QString formatNodeLocation(const LightCpp::Workbench::Lsp::CallGraphNode& node)
{
    if (node.file.isEmpty()) {
        return {};
    }
    return QStringLiteral("%1:%2")
        .arg(QFileInfo(node.file).fileName())
        .arg(node.line + 1);
}

}  // namespace

void MainWindow::showCallGraph()
{
    auto* ed = currentEditor();
    if (ed == nullptr || lsp_ == nullptr || !lsp_->isRunning()) {
        statusBar()->showMessage(tr("Call graph needs the language server"), 4000);
        return;
    }
    const QString path = ed->lintPath();
    if (path.isEmpty() || !isCppLikeFile(path)) {
        statusBar()->showMessage(tr("Call graph needs a C++ file"), 4000);
        return;
    }
    lsp_->changeDocument(path, ed->toPlainText());
    const QTextCursor cursor = ed->textCursor();
    if (lsp_->requestCallHierarchy(path, cursor.blockNumber(),
                                   cursor.positionInBlock())
        <= 0) {
        return;
    }

    auto* dialog = new QDialog(this);
    dialog->setWindowTitle(tr("Call Graph"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->resize(760, 580);
    auto* layout = new QVBoxLayout(dialog);

    auto* summary = new QLabel(tr("Walking the call graph..."), dialog);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto* tree = new QTreeWidget(dialog);
    tree->setHeaderLabels({tr("Call"), tr("Location")});
    tree->setUniformRowHeights(true);
    tree->setRootIsDecorated(true);
    layout->addWidget(tree, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    auto* copyDot = buttons->addButton(tr("Copy DOT"),
                                       QDialogButtonBox::ActionRole);
    auto* saveDot = buttons->addButton(tr("Save DOT..."),
                                       QDialogButtonBox::ActionRole);
    copyDot->setObjectName(QStringLiteral("callGraphCopyDot"));
    saveDot->setObjectName(QStringLiteral("callGraphSaveDot"));
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);

    // Everything below hangs off `walk`, which the dialog owns: closing the
    // dialog drops the connections, and the answers that arrive afterwards
    // are ignored rather than crashing on freed widgets.
    auto* walk = new CallGraphWalk();
    auto* state = new QObject(dialog);
    state->setProperty("walk", QVariant::fromValue<qulonglong>(
                                   reinterpret_cast<qulonglong>(walk)));
    connect(dialog, &QObject::destroyed, [walk] { delete walk; });

    auto rebuild = [tree, summary, walk, dialog](bool finished) {
        const auto& graph = walk->graph;
        tree->clear();
        if (graph.isEmpty()) {
            if (finished) {
                summary->setText(tr("Nothing was found to call."));
            }
            return;
        }
        if (finished) {
            QString text = tr("%n function(s) in this call graph%1.",
                              nullptr, int(graph.nodes.size()))
                               .arg(graph.hasCycleFrom(walk->rootKey)
                                        ? tr(", including a cycle")
                                        : QString());
            if (walk->truncated) {
                text += tr("  Truncated at %1 functions.").arg(kCallGraphNodeLimit);
            }
            summary->setText(text);
            dialog->setWindowTitle(tr("Call Graph — %1")
                                       .arg(graphTitleOf(graph, walk->rootKey)));
        } else {
            summary->setText(tr("Walking the call graph... %n function(s) so far",
                                nullptr, int(graph.nodes.size())));
        }

        const int rootIndex = graph.indexOf(walk->rootKey);
        if (rootIndex < 0) {
            return;
        }
        QSet<int> drawn;
        std::function<void(QTreeWidgetItem*, int, int)> addChildren =
            [&](QTreeWidgetItem* parentRow, int nodeIndex, int depth) {
                if (depth > kCallGraphDepth) {
                    return;
                }
                for (const auto& edge : graph.edges) {
                    if (edge.first != nodeIndex) {
                        continue;
                    }
                    const auto& child = graph.nodes.at(edge.second);
                    auto* row = new QTreeWidgetItem(parentRow);
                    row->setText(1, formatNodeLocation(child));
                    row->setData(0, Qt::UserRole, child.file);
                    row->setData(0, Qt::UserRole + 1, child.line);
                    if (drawn.contains(edge.second)) {
                        // Already drawn above: name it instead of repeating
                        // the subtree. That is what stops a cycle from
                        // becoming an infinite tree.
                        row->setText(0, child.name + tr("  [see above]"));
                        continue;
                    }
                    drawn.insert(edge.second);
                    row->setText(0, child.name);
                    addChildren(row, edge.second, depth + 1);
                }
            };
        const auto& rootNode = graph.nodes.at(rootIndex);
        auto* rootRow = new QTreeWidgetItem(tree);
        rootRow->setText(0, rootNode.name);
        rootRow->setText(1, formatNodeLocation(rootNode));
        rootRow->setData(0, Qt::UserRole, rootNode.file);
        rootRow->setData(0, Qt::UserRole + 1, rootNode.line);
        drawn.insert(rootIndex);
        addChildren(rootRow, rootIndex, 0);
        tree->expandToDepth(1);
    };

    auto finishIfDone = [rebuild, walk, copyDot, saveDot] {
        if (walk->pending > 0) {
            return;
        }
        rebuild(true);
        copyDot->setEnabled(!walk->graph.isEmpty());
        saveDot->setEnabled(!walk->graph.isEmpty());
    };
    copyDot->setEnabled(false);
    saveDot->setEnabled(false);

    connect(copyDot, &QPushButton::clicked, this, [this, walk] {
        QGuiApplication::clipboard()->setText(
            walk->graph.toDot(graphTitleOf(walk->graph, walk->rootKey)));
        statusBar()->showMessage(tr("Call graph copied as Graphviz DOT"), 3000);
    });
    connect(saveDot, &QPushButton::clicked, this, [this, walk] {
        const QString suggested =
            QDir(QFileInfo(walk->graph.nodes.isEmpty()
                               ? QString()
                               : walk->graph.nodes.first().file)
                     .absolutePath())
                .filePath(graphTitleOf(walk->graph, walk->rootKey) + QStringLiteral(".dot"));
        const QString target = QFileDialog::getSaveFileName(
            this, tr("Save Call Graph"), suggested,
            tr("Graphviz DOT (*.dot);;All files (*)"));
        if (target.isEmpty()) {
            return;
        }
        QSaveFile file(target);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            statusBar()->showMessage(
                tr("Cannot write %1").arg(target), 5000);
            return;
        }
        file.write(walk->graph.toDot(graphTitleOf(walk->graph, walk->rootKey))
                       .toUtf8());
        if (file.commit()) {
            statusBar()->showMessage(tr("Saved %1").arg(target), 4000);
        }
    });

    connect(tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem* item, int) {
        if (item == nullptr) {
            return;
        }
        const QString target = item->data(0, Qt::UserRole).toString();
        if (target.isEmpty()) {
            return;
        }
        if (openFileInTab(target) != nullptr) {
            gotoLine(item->data(0, Qt::UserRole + 1).toInt());
        }
    });

    connect(lsp_, &LightCpp::App::LanguageServerClient::rawResponseReady, state,
            [this, walk, rebuild, finishIfDone, state](
                int requestId, const QString& method, const QJsonValue& result) {
        if (method == QLatin1String("textDocument/prepareCallHierarchy")) {
            const QList<LightCpp::Workbench::Lsp::HierarchyItem> items =
                LightCpp::Workbench::Lsp::parseHierarchyItems(result);
            if (items.isEmpty()) {
                walk->pending = 0;
                rebuild(true);
                return;
            }
            const auto& root = items.first();
            walk->rootKey = LightCpp::Workbench::Lsp::nodeKey(root);
            walk->graph.addNode(root);
            walk->remainingDepth.insert(walk->rootKey, kCallGraphDepth);
            const QJsonObject raw = result.toArray().first().toObject();
            walk->inFlight.insert(lsp_->requestOutgoingCalls(raw), raw);
            ++walk->pending;
            state->setProperty("started", true);
            return;
        }
        if (method != QLatin1String("callHierarchy/outgoingCalls")
            || !walk->inFlight.contains(requestId)) {
            return;
        }
        const QJsonObject asked = walk->inFlight.take(requestId);
        --walk->pending;

        const QList<LightCpp::Workbench::Lsp::HierarchyItem> caller =
            LightCpp::Workbench::Lsp::parseHierarchyItems(
                QJsonArray{asked});
        const int depthLeft = caller.isEmpty() || walk->rootKey.isEmpty()
                                  ? 0
                                  : walk->remainingDepth.value(
                                        LightCpp::Workbench::Lsp::nodeKey(
                                            caller.first()), 0);
        for (const auto& edge :
             LightCpp::Workbench::Lsp::parseCallEdges(result)) {
            if (caller.isEmpty()) {
                break;
            }
            walk->graph.addCall(caller.first(), edge.item);
            const QString childKey = LightCpp::Workbench::Lsp::nodeKey(edge.item);
            if (walk->remainingDepth.contains(childKey)) {
                continue;  // already expanded, or already on the queue
            }
            if (depthLeft - 1 <= 0) {
                walk->remainingDepth.insert(childKey, 0);
                continue;
            }
            if (walk->graph.nodes.size() >= kCallGraphNodeLimit) {
                walk->truncated = true;
                walk->remainingDepth.insert(childKey, 0);
                continue;
            }
            walk->remainingDepth.insert(childKey, depthLeft - 1);
            QJsonObject raw;
            raw.insert(QStringLiteral("name"), edge.item.name);
            raw.insert(QStringLiteral("kind"), edge.item.kind);
            raw.insert(QStringLiteral("uri"), edge.item.uri);
            raw.insert(QStringLiteral("detail"), edge.item.detail);
            raw.insert(QStringLiteral("data"), edge.item.data);
            QJsonObject range;
            range.insert(QStringLiteral("start"),
                         QJsonObject{{QStringLiteral("line"),
                                      edge.item.selectionRange.startLine},
                                     {QStringLiteral("character"),
                                      edge.item.selectionRange.startColumn}});
            range.insert(QStringLiteral("end"),
                         QJsonObject{{QStringLiteral("line"),
                                      edge.item.selectionRange.endLine},
                                     {QStringLiteral("character"),
                                      edge.item.selectionRange.endColumn}});
            raw.insert(QStringLiteral("range"), range);
            raw.insert(QStringLiteral("selectionRange"), range);
            walk->inFlight.insert(lsp_->requestOutgoingCalls(raw), raw);
            ++walk->pending;
        }
        if (walk->pending == 0) {
            finishIfDone();
        } else {
            rebuild(false);
        }
    });

    dialog->show();
}

void MainWindow::requestOutline()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || !lsp_->isRunning()) {
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
        return;
    }
    // Push the buffer first: the lint didChange is debounced, so a fresh
    // edit would otherwise produce a stale outline.
    lsp_->changeDocument(lintPath, ed->toPlainText());
    const int reqId = lsp_->requestDocumentSymbols(lintPath);
    if (reqId > 0) {
        latestOutlineRequestId_ = reqId;
    }
    // The outline and the semantic colours are refreshed together: both are
    // answers about the buffer that was just pushed, and asking twice on two
    // different triggers would double the traffic for no extra accuracy.
    requestSemanticTokens();
}

void MainWindow::requestSemanticTokens()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || !lsp_->isRunning()) {
        return;
    }
    if (lsp_->semanticTokenLegend().isEmpty()) {
        // The server has no semanticTokensProvider: keep the lexical colours
        // rather than sending requests that will be refused.
        return;
    }
    if (!ed->semanticHighlightingEnabled()) {
        ed->clearSemanticSpans();
        return;
    }
    const QString lintPath = ed->lintPath();
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
        return;
    }
    const int reqId = lsp_->requestSemanticTokens(lintPath);
    if (reqId > 0) {
        latestSemanticTokensRequestId_ = reqId;
        semanticTokensFilePath_ = lintPath;
    }
}

void MainWindow::applySemanticTokens(const QString& filePath,
                                     const QJsonValue& result)
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || ed->lintPath() != filePath) {
        return;  // the answer describes a tab that is no longer active
    }
    const QJsonArray data = result.toObject().value(QStringLiteral("data")).toArray();
    QString error;
    const QList<LightCpp::Workbench::Lsp::SemanticToken> tokens =
        LightCpp::Workbench::Lsp::decodeSemanticTokens(data, &error);
    if (!error.isEmpty()) {
        // A malformed stream would paint the wrong span in the wrong colour;
        // dropping the whole answer leaves the lexical colours in place, which
        // is a readable document rather than a corrupt one.
        appendLanguageServerLog(tr("Semantic highlighting ignored: %1").arg(error));
        return;
    }
    const LightCpp::Workbench::Lsp::SemanticLegend& legend =
        lsp_->semanticTokenLegend();
    QList<CodeEditor::SemanticSpan> spans;
    spans.reserve(tokens.size());
    for (const auto& token : tokens) {
        CodeEditor::SemanticSpan span;
        span.line = token.line;
        span.column = token.column;
        span.length = token.length;
        span.role = LightCpp::Workbench::Lsp::roleFor(legend.typeName(token.type));
        spans.append(span);
    }
    ed->setSemanticSpans(spans);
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
        const QString message = isCppLikeFile(ed->lintPath())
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
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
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
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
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

CodeEditor* MainWindow::createEditorTab(const QString& title)
{
    auto* editor = new CodeEditor(this);
    // The settings' fonts.editor choice applies to every editor created from
    // now on; the toolbar-font path goes through applyPreferences().
    if (!editorFont_.family().isEmpty()) {
        editor->setEditorFont(editorFont_);
    }
    // A plugin's theme has to reach tabs opened after it ran, not just the
    // ones that existed at the time — otherwise the colours would silently
    // apply to "the editors that happened to be open".
    if (!syntaxColors_.isEmpty()) {
        editor->setSyntaxColors(syntaxColors_);
    }
    if (editorBackground_.isValid() || editorForeground_.isValid()) {
        editor->setEditorColors(editorBackground_, editorForeground_);
    }
    editor->setLongLinesWrap(longLinesWrap_);
    editor->setShowWhitespaces(editorsShowWhitespaces_);
    editor->setShowIndentGuides(editorsShowIndentGuides_);
    editor->setSyntaxHighlightEnabled(editorsSyntaxHighlight_);
    editor->setSemanticHighlightingEnabled(editorsSemanticHighlight_);
    // Highlighting belongs to the language plugin that claims the file, not
    // to the IDE: cpp-base owns the C/C++ grammar, so disabling that plugin
    // leaves the editor plain instead of falling back to a compiled-in copy.
    editor->setHighlighterFactory(
        [this](QTextDocument* document, const QString& path)
            -> QSyntaxHighlighter* {
            if (pluginManager_ == nullptr) {
                return nullptr;
            }
            auto* provider = pluginManager_->highlighterFor(path);
            return provider != nullptr
                       ? provider->createHighlighter(document)
                       : nullptr;
        });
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
        if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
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

    // Hovering an identifier asks the server what it is. Two spec rows hang
    // off this one answer (the type hint and the doc-comment preview), which
    // is why the tooltip renders the signature and the comment differently
    // instead of dumping the raw Markdown.
    connect(editor, &CodeEditor::hoverRequested,
            this, [this, edPtr](int line, int column, const QPoint& globalPos) {
        CodeEditor* ed = edPtr;
        if (ed == nullptr || lsp_ == nullptr || !lsp_->isRunning()) {
            return;
        }
        const QString lintPath = ed->lintPath();
        if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
            return;
        }
        if (!clangdHoverEnabled_ || fileExceeds(lintPath, largeFileParseMB_)) {
            return;
        }
        // No changeDocument here: hover is on the mouse's schedule, not the
        // keyboard's, and pushing the whole buffer on every mouse rest would
        // make moving the mouse across a large file feel like typing.
        const int reqId = lsp_->requestHover(lintPath, line, column);
        if (reqId <= 0) {
            return;
        }
        // The answer is routed by position, not by editor: the mouse may
        // have left this editor by the time the server replies, and a tooltip
        // for the wrong buffer is worse than none.
        pendingHovers_.insert(reqId, {edPtr, globalPos});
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
        if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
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

    // A binary, a log or an image is better shown than edited. The check runs
    // before the text read because reading a binary as text is exactly the
    // failure it prevents (a mangled buffer that a save would write back).
    QWidget* viewer = openInViewer(path);
    if (viewer != nullptr) {
        tabWidget_->setCurrentWidget(viewer);
        noteRecentFile(path);
        return nullptr;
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
    statusLanguage_->setText(languageFromSuffix(path));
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
    if (lsp_->isRunning() && isCppLikeFile(path)) {
        if (fileExceeds(path, largeFileParseMB_)) {
            noteLargeFile(path, tr("parsing"));
        } else {
            lsp_->openDocument(path, languageIdForFile(path),
                               QString::fromUtf8(content.utf8));
        }
    }

    watchEditorFile(editor, true);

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
    if (lsp_->isRunning() && isCppLikeFile(ed->lintPath())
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
        lsp_->start();
        appendLanguageServerLog(
            tr("Starting language server: %1").arg(lsp_->serverPath()));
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

    ProblemEntry entry;
    bool recognised = false;
    // The grammar belongs to the toolchain plugin, not to the IDE. cpp-base
    // is the one that knows GCC/Clang/MSVC wording; when it is not loaded the
    // project library's parser is the last resort so a build still produces
    // navigable errors.
    const LightCpp::Plugin::DiagnosticsParser* parser =
        pluginManager_ != nullptr
            ? pluginManager_->diagnosticsParserFor(QStringLiteral("cpp"))
            : nullptr;
    LightCpp::Plugin::PluginDiagnostic pluginDiagnostic;
    if (parser != nullptr && parser->parseLine(text, &pluginDiagnostic)) {
        recognised = true;
        entry.severity = pluginDiagnostic.severity == 2 ? 2 : 1;
        entry.message = pluginDiagnostic.message;
        entry.line = pluginDiagnostic.line;
        entry.column = pluginDiagnostic.column;
        if (!pluginDiagnostic.file.isEmpty()) {
            entry.filePath = QDir(currentBuildWorkingDir_).absoluteFilePath(
                pluginDiagnostic.file);
        }
    } else {
        const std::optional<LightCpp::Project::CompilerDiagnostic> parsed =
            LightCpp::Project::parseCompilerDiagnostic(text.toStdString());
        if (!parsed.has_value()) {
            return;
        }
        recognised = true;
        entry.severity = parsed->severity == 2 ? 2 : 1;
        entry.message = QString::fromStdString(parsed->message);
        entry.line = parsed->line;
        entry.column = parsed->column;
        if (!parsed->file.empty()) {
            // The compiler prints absolute paths for single-file compiles, but
            // build systems often print paths relative to the step's working
            // directory — resolve those so entries (and editor markers) always
            // point at a real file.
            entry.filePath = QDir(currentBuildWorkingDir_).absoluteFilePath(
                QString::fromStdString(parsed->file));
        }
    }
    if (!recognised) {
        return;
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
    if (formatter_ == nullptr) {
        formatter_ = new LightCpp::App::CodeFormatter(this);
        connect(formatter_, &LightCpp::App::CodeFormatter::formatted, this,
                &MainWindow::onFormatted);
        connect(formatter_, &LightCpp::App::CodeFormatter::failed, this,
                &MainWindow::onFormatFailed);
    }
    // The formatter command line belongs to the language plugin; clang-core
    // owns clang-format's flags. Without a plugin the compiled-in invocation
    // below still works, so a missing plugin degrades rather than breaks.
    formatter_->setProvider(
        pluginManager_ != nullptr ? pluginManager_->formatterFor(ed->filePath())
                                  : nullptr);
    if (!formatter_->isToolAvailable()) {
        const QString message = missingFormatterMessage();
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(message);
        statusBar()->showMessage(message, 6000);
        return;
    }

    // The buffer's own file names the style search; an untitled buffer has
    // none, and clang-format then falls back to the default style, which is
    // what it would do anyway for a file that does not exist yet.
    latestFormatRequest_ =
        formatter_->format(ed->toPlainText(), ed->filePath());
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
    if (!LightCpp::App::CodeFormatter::isAvailable()) {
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

QStringList MainWindow::collectFormatFiles(const QString& dir)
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
        if (excluded || !isCppLikeFile(path)) {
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
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Open Folder"));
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

    const auto descriptor = LightCpp::Project::projectFileIn(dir);
    if (!descriptor.has_value()) {
        // Moving to a folder that is not a project leaves the previous project
        // behind: Build would otherwise keep building something the user has
        // visibly navigated away from.
        if (projectKind_ != ProjectKind::None) {
            const QString previous = projectRootDirectory();
            clearProjectState();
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
    // which is the folder worth showing — and for a .dev it is the same
    // directory, so a project always ends up rooted at its own folder.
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
    QStringList allPatterns{QStringLiteral("CMakeLists.txt")};
    for (const QString& filter : pluginFilters) {
        // "Dev-C++ (*.dev)" → "*.dev", folded into the combined line.
        const qsizetype open = filter.indexOf(QLatin1Char('('));
        const qsizetype close = filter.lastIndexOf(QLatin1Char(')'));
        if (open >= 0 && close > open) {
            allPatterns.append(filter.mid(open + 1, close - open - 1)
                                   .split(QLatin1Char(' '), Qt::SkipEmptyParts));
        }
    }
    QString filter = tr("Projects (%1)").arg(allPatterns.join(QLatin1Char(' ')));
    filter += QStringLiteral(";;CMake (CMakeLists.txt)");
    if (!pluginFilters.isEmpty()) {
        filter += QStringLiteral(";;") + pluginFilters.join(QStringLiteral(";;"));
    }
    filter += QStringLiteral(";;") + tr("All files (*)");
    const QString path =
        QFileDialog::getOpenFileName(this, tr("Open Project"), QString(), filter);
    if (!path.isEmpty()) {
        openProjectFile(path, true);
    }
}

void MainWindow::onCloseProject()
{
    if (projectKind_ == ProjectKind::None) {
        return;
    }
    outputPanel_->showChannel(OutputPanel::ChannelBuild);
    clearProjectState();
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
    cmakeProject_.reset();
    hasDevProject_ = false;
    devSummary_ = {};
    projectPath_.clear();
    lastProjectExe_.clear();
    setWindowTitle(QStringLiteral("LightC++"));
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
    if (projectKind_ != ProjectKind::CMake || !cmakeProject_.has_value()) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(
            tr("Only a CMake project needs configuring — a .dev project is "
               "configured by the file itself."));
        return;
    }
    const LightCpp::Project::BuildConfiguration config = buildConfiguration();
    const LightCpp::Project::CMakeProject& project = *cmakeProject_;
    projectSteps_ = {ProjectStep{
        QStringLiteral("cmake"),
        LightCpp::Project::configureArguments(project, config),
        LightCpp::Project::buildDirectory(project, config),
        tr("Configuring %1 [%2]").arg(project.sourceDir,
                                      LightCpp::Project::toString(config)),
    }};
    startProjectBuildSteps();
}

void MainWindow::onBuildProject()
{
    projectSteps_ = projectBuildSteps();
    if (!projectSteps_.isEmpty()) {
        startProjectBuildSteps();
    }
}

void MainWindow::onRunProject()
{
    if (projectKind_ == ProjectKind::None) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No project is open."));
        return;
    }
    // Ask the build tree rather than trusting a remembered path: the user may
    // have built outside the IDE, or switched configuration in between.
    if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
        const QString tree = LightCpp::Project::buildDirectory(*cmakeProject_,
                                                               buildConfiguration());
        if (const QString preferred =
                LightCpp::Project::preferredExecutable(tree);
            !preferred.isEmpty()) {
            lastProjectExe_ = preferred;
        }
    } else if (projectKind_ == ProjectKind::DevCpp && hasDevProject_
               && pluginManager_ != nullptr) {
        // The backend knows the selected configuration's output layout (Qt
        // Debug/Release directories, Cargo profiles, ...). Ask it instead of
        // holding on to the snapshot taken at open time.
        if (auto* backend = pluginManager_->backendFor(devSummary_.filePath)) {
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
    // the user expects. Compiled binaries run next to their output.
    QStringList arguments;
    QString workDir = QFileInfo(target).absolutePath();
    if (projectKind_ == ProjectKind::DevCpp && hasDevProject_) {
        arguments = devSummary_.runArguments;
        if (!devSummary_.projectDir.isEmpty()) {
            workDir = devSummary_.projectDir;
        }
    }
    startProgram(target, workDir, arguments);
}

QString MainWindow::projectRunTarget() const
{
    if (projectKind_ == ProjectKind::CMake) {
        return lastProjectExe_;
    }
    if (projectKind_ == ProjectKind::DevCpp && hasDevProject_) {
        return devSummary_.runProgram.isEmpty() ? lastProjectExe_
                                                : devSummary_.runProgram;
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

    outputPanel_->showChannel(OutputPanel::ChannelBuild);

    if (info.fileName().compare(QStringLiteral("CMakeLists.txt"),
                                Qt::CaseInsensitive) == 0) {
        auto project = LightCpp::Project::CMakeProject{info.absolutePath()};
        cmakeProject_ = project;
        hasDevProject_ = false;
        devSummary_ = {};
        projectKind_ = ProjectKind::CMake;
        projectPath_ = info.absoluteFilePath();
        lastProjectExe_.clear();
        outputPanel_->appendBuildOutput(
            tr("CMake project opened: %1").arg(project.sourceDir));
        outputPanel_->appendBuildOutput(
            tr("Build trees: %1/<Debug|Release> (selected by the toolbar)")
                .arg(LightCpp::Project::buildDirectory(project, buildConfiguration())));
    } else {
        // Everything that is not a CMakeLists.txt belongs to a project
        // backend plugin. The first backend that claims the file owns it —
        // the IDE core knows no other concrete format itself.
        LightCpp::Plugin::ProjectBackend* backend =
            pluginManager_ == nullptr
                ? nullptr
                : pluginManager_->backendFor(info.absoluteFilePath());
        if (backend == nullptr) {
            outputPanel_->appendBuildOutput(
                tr("Unrecognised project file: %1\n"
                   "Open a CMakeLists.txt, or install a plugin that handles "
                   "this format.")
                    .arg(info.fileName()));
            return;
        }
        QString error;
        LightCpp::Plugin::ProjectSummary summary;
        if (!backend->openProject(info.absoluteFilePath(), &summary, &error)) {
            outputPanel_->appendBuildOutput(
                tr("Cannot read %1: %2").arg(path, error));
            return;
        }
        devSummary_ = summary;
        hasDevProject_ = true;
        cmakeProject_.reset();
        projectKind_ = ProjectKind::DevCpp;
        projectPath_ = info.absoluteFilePath();
        lastProjectExe_ = summary.outputPath;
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

    setWindowTitle(QStringLiteral("LightC++ — %1").arg(projectDisplayName()));
    // The descriptor goes on top of the recent list (the start-up page
    // routes it back through openFromRecent on the next launch).
    noteRecentFile(info.absoluteFilePath());
    updateProjectActions();
    syncGitWorkingDirectory();
    // The project's own config/ directory (if any) now overlays the
    // executable's settings.
    syncSettingsOverlays();
}

QString MainWindow::buildDirectoryPath() const
{
    if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
        return LightCpp::Project::buildDirectory(*cmakeProject_, buildConfiguration());
    }
    return {};
}

QString MainWindow::projectRootDirectory() const
{
    if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
        return cmakeProject_->sourceDir;
    }
    if (projectKind_ == ProjectKind::DevCpp && hasDevProject_) {
        return devSummary_.projectDir;
    }
    return projectPath_.isEmpty() ? QString() : QFileInfo(projectPath_).absolutePath();
}

QString MainWindow::projectDisplayName() const
{
    if (projectPath_.isEmpty()) {
        return {};
    }
    const QFileInfo info(projectPath_);
    if (projectKind_ == ProjectKind::CMake) {
        return info.absolutePath();
    }
    if (hasDevProject_ && !devSummary_.name.isEmpty()) {
        return devSummary_.name;
    }
    return info.fileName();
}

QList<MainWindow::ProjectStep> MainWindow::projectBuildSteps()
{
    outputPanel_->showChannel(OutputPanel::ChannelBuild);

    const LightCpp::Project::BuildConfiguration config = buildConfiguration();

    if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
        const LightCpp::Project::CMakeProject& project = *cmakeProject_;
        QList<ProjectStep> steps;
        // The active kit's cmake when it names one, else whatever is on
        // PATH. The kit's buildToolArgs.cmake are appended to the configure
        // step only — they configure the build tree; the build step's shape
        // stays the project's own.
        QString cmakeProgram = QStringLiteral("cmake");
        QStringList extraConfigureArgs;
        if (const auto kit = activeKit(); kit.has_value()) {
            const QString kitCmake =
                kit->buildTools.value(QStringLiteral("cmake"));
            if (!kitCmake.isEmpty() && QFileInfo::exists(kitCmake)) {
                cmakeProgram = kitCmake;
            }
            extraConfigureArgs =
                settings_
                    ->effectiveBuildConfig(*kit, currentBuildConfigurationName())
                    .buildToolArgs.value(QStringLiteral("cmake"));
        }
        // Configure only when this configuration's tree does not exist yet.
        // Re-running it would overwrite the cache the user may have edited.
        if (!LightCpp::Project::isConfigured(project, config)) {
            steps.append(ProjectStep{
                cmakeProgram,
                LightCpp::Project::configureArguments(project, config)
                    + extraConfigureArgs,
                LightCpp::Project::buildDirectory(project, config),
                tr("Configuring %1 [%2]").arg(project.sourceDir,
                                              LightCpp::Project::toString(config)),
            });
        }
        steps.append(ProjectStep{
            cmakeProgram,
            LightCpp::Project::buildArguments(project, config),
            project.sourceDir,
            tr("Building [%1]").arg(LightCpp::Project::toString(config)),
        });
        return steps;
    }

    if (projectKind_ == ProjectKind::DevCpp && hasDevProject_) {
        // The backend parsed the file when it was opened; it answers with
        // the steps itself (custom makefile, or one compiler invocation over
        // the whole unit list). The IDE only resolves the tools.
        LightCpp::Plugin::ProjectBackend* backend =
            pluginManager_ == nullptr
                ? nullptr
                : pluginManager_->backendFor(devSummary_.filePath);
        if (backend == nullptr) {
            outputPanel_->appendBuildOutput(
                tr("The plugin that opened %1 is no longer loaded — cannot "
                   "build.")
                    .arg(devSummary_.filePath));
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
                    .arg(devSummary_.filePath));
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
        return;
    }
    if (projectSteps_.isEmpty()) {
        return;
    }

    // A fresh project build starts with a fresh problem list, like a
    // single-file compile: the stale entries of the previous run must not
    // resurface mixed into the new ones.
    clearCompilerProblems();
    projectLineTail_.clear();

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
    projectProcess_->setProcessEnvironment(env);
    projectProcess_->setWorkingDirectory(step.workingDirectory);
    projectProcess_->start(step.program, step.arguments);
}

void MainWindow::finishProjectBuild(bool succeeded, int exitCode)
{
    projectSteps_.clear();
    if (succeeded) {
        outputPanel_->appendBuildOutput(tr("--- Project build succeeded ---"));
        // Resolve what to run. The build tree is the authority: the IDE may not
        // have been the one that produced the binary.
        if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
            lastProjectExe_ = LightCpp::Project::preferredExecutable(
                LightCpp::Project::buildDirectory(*cmakeProject_, buildConfiguration()));
        } else if (hasDevProject_) {
            lastProjectExe_ = devSummary_.outputPath;
            if (pluginManager_ != nullptr) {
                if (auto* backend = pluginManager_->backendFor(devSummary_.filePath)) {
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
    } else {
        outputPanel_->appendBuildOutput(
            tr("--- Project build failed (exit %1) ---").arg(exitCode));
        // Failed builds jump the panel to the parsed problem list.
        if (!compilerProblems_.isEmpty()) {
            outputPanel_->showChannel(OutputPanel::ChannelProblemsCompiler);
        }
    }
    updateProjectActions();
}

void MainWindow::updateProjectActions()
{
    const bool hasProject = (projectKind_ != ProjectKind::None);
    // A library project (static/dynamic) has a build output but nothing to
    // run; a backend says so with producesExecutable, and Run stays off even
    // after the output appears on disk.
    const bool runnable = projectKind_ == ProjectKind::CMake
                          || (hasDevProject_ && devSummary_.producesExecutable);
    const QString runTarget = projectRunTarget();
    const bool hasRunTarget = hasProject && runnable && !runTarget.isEmpty()
                              && QFileInfo::exists(runTarget);
    if (actConfigureProject_ != nullptr) {
        actConfigureProject_->setEnabled(projectKind_ == ProjectKind::CMake);
    }
    if (actBuildProject_ != nullptr) {
        actBuildProject_->setEnabled(hasProject);
    }
    if (actRunProject_ != nullptr) {
        actRunProject_->setEnabled(hasRunTarget);
    }
    if (actCloseProject_ != nullptr) {
        actCloseProject_->setEnabled(hasProject);
    }
    if (actFormatProject_ != nullptr) {
        actFormatProject_->setEnabled(hasProject);
    }
}

// ---------------------------------------------------------------------------
// Git
// ---------------------------------------------------------------------------
QString MainWindow::gitWorkingDirectory() const
{
    if (projectKind_ == ProjectKind::CMake && cmakeProject_.has_value()) {
        return cmakeProject_->sourceDir;
    }
    if (projectKind_ == ProjectKind::DevCpp && hasDevProject_) {
        return devSummary_.projectDir;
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
        return;
    }
    if (git_->workingDirectory() == dir) {
        return;
    }
    git_->setWorkingDirectory(dir);
    git_->refreshStatus();
}


// ---------------------------------------------------------------------------
// Blame
// ---------------------------------------------------------------------------

void MainWindow::showBlameForActiveFile()
{
    CodeEditor* ed = currentEditor();
    if (ed == nullptr || ed->filePath().isEmpty() || git_ == nullptr) {
        statusBar()->showMessage(tr("Blame needs a saved file in a repository"), 4000);
        return;
    }
    const QString path = ed->filePath();
    const QString relative = QDir(git_->workingDirectory())
                                 .relativeFilePath(path)
                                 .replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (relative.startsWith(QLatin1String(".."))) {
        statusBar()->showMessage(
            tr("Blame: this file is outside the repository"), 4000);
        return;
    }

    // --porcelain is the only blame format with a stable shape; the default
    // is human-readable and re-parses differently between git versions.
    git_->runForResult(
        LightCpp::Workbench::Git::Commands::blame(relative, 0, 0),
        tr("git blame"),
        [this, relative](const QString& text, int exitCode) {
        outputPanel_->showChannel(OutputPanel::ChannelGit);
        outputPanel_->appendGitOutput(tr("--- git blame %1 ---").arg(relative));
        if (exitCode != 0) {
            outputPanel_->appendGitOutput(text);
            return;
        }
        const QList<LightCpp::Workbench::Git::BlameLine> lines =
            LightCpp::Workbench::Git::parseBlame(text, true);
        // The same parse feeds the gutter: a column beside the code is where
        // "who wrote this line" is actually asked, and the log stays as the
        // transcript for a repository nobody has a tab open in.
        if (CodeEditor* editor = currentEditor();
            editor != nullptr
            && QFileInfo(editor->filePath()) == QFileInfo(git_->workingDirectory() + QLatin1Char('/') + relative)) {
            editor->setBlame(LightCpp::Workbench::Git::BlameLookup(lines));
        }
        const QList<LightCpp::Workbench::Git::BlameBlock> blocks =
            LightCpp::Workbench::Git::groupBlame(lines);
        if (blocks.isEmpty()) {
            outputPanel_->appendGitOutput(tr("(no blame information)"));
            return;
        }
        // One row per block, not per line: a 4000-line file usually has a few
        // dozen blocks, and repeating the author on every line is what makes
        // a blame view unreadable.
        int width = 0;
        for (const auto& block : blocks) {
            width = qMax(width, block.author.size());
        }
        for (const auto& block : blocks) {
            outputPanel_->appendGitOutput(
                QStringLiteral("%1 %2 %3  %4")
                    .arg(block.shortSha.leftJustified(9),
                         block.author.leftJustified(qMin(width, 24)),
                         block.date.left(10),
                         block.summary));
        }
    });
}

void MainWindow::clearBlameGutters()
{
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (auto* editor = qobject_cast<CodeEditor*>(tabWidget_->widget(i))) {
            editor->setBlame(LightCpp::Workbench::Git::BlameLookup{});
        }
    }
}

// ---------------------------------------------------------------------------
// Conflict resolution
// ---------------------------------------------------------------------------

void MainWindow::openConflictResolution(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        statusBar()->showMessage(tr("Cannot open %1").arg(path), 4000);
        return;
    }
    const QString text = QString::fromUtf8(file.readAll());
    file.close();

    const LightCpp::Workbench::Git::MergeFile merge =
        LightCpp::Workbench::Git::parseConflictFile(text);
    if (!merge.hasConflicts) {
        statusBar()->showMessage(
            tr("%1 has no conflict markers").arg(QFileInfo(path).fileName()), 4000);
        return;
    }

    // A small dialog: one row per hunk with the three texts and a choice.
    // A full three-pane editor is the right end state, but the decision a
    // merge needs is exactly this one, and getting the decision right matters
    // more than the layout around it.
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Resolve conflicts — %1").arg(QFileInfo(path).fileName()));
    dialog.resize(760, 520);
    auto* layout = new QVBoxLayout(&dialog);
    auto* hint = new QLabel(
        tr("%1 conflicting hunk(s). Pick the text to keep for each one.")
            .arg(merge.hunks.size()),
        &dialog);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    struct Choice {
        QComboBox* combo = nullptr;
    };
    QList<Choice> choices;
    auto* scroll = new QScrollArea(&dialog);
    scroll->setWidgetResizable(true);
    auto* body = new QWidget(scroll);
    auto* bodyLayout = new QVBoxLayout(body);
    for (int i = 0; i < merge.hunks.size(); ++i) {
        const auto& hunk = merge.hunks.at(i);
        auto* group = new QGroupBox(
            tr("Hunk %1 (line %2)").arg(i + 1).arg(hunk.startLine + 1), body);
        auto* groupLayout = new QVBoxLayout(group);
        auto* ours = new QPlainTextEdit(hunk.ourLines.join(QLatin1Char('\n')), group);
        auto* theirs = new QPlainTextEdit(hunk.theirLines.join(QLatin1Char('\n')), group);
        for (QPlainTextEdit* view : {ours, theirs}) {
            view->setReadOnly(true);
            view->setMaximumHeight(120);
            view->setLineWrapMode(QPlainTextEdit::NoWrap);
        }
        groupLayout->addWidget(new QLabel(
            tr("Ours (%1)").arg(hunk.oursLabel.isEmpty() ? tr("HEAD") : hunk.oursLabel),
            group));
        groupLayout->addWidget(ours);
        groupLayout->addWidget(new QLabel(
            tr("Theirs (%1)").arg(hunk.theirsLabel.isEmpty() ? tr("incoming")
                                                             : hunk.theirsLabel),
            group));
        groupLayout->addWidget(theirs);

        auto* combo = new QComboBox(group);
        combo->addItem(tr("Ours"), int(LightCpp::Workbench::Git::MergeChoice::Ours));
        combo->addItem(tr("Theirs"), int(LightCpp::Workbench::Git::MergeChoice::Theirs));
        combo->addItem(tr("Both (ours first)"),
                       int(LightCpp::Workbench::Git::MergeChoice::Both));
        combo->addItem(tr("Both (theirs first)"),
                       int(LightCpp::Workbench::Git::MergeChoice::BothReversed));
        if (hunk.hasBase) {
            combo->addItem(tr("Base"), int(LightCpp::Workbench::Git::MergeChoice::Base));
        }
        groupLayout->addWidget(combo);
        choices.append(Choice{combo});
        bodyLayout->addWidget(group);
    }
    bodyLayout->addStretch(1);
    scroll->setWidget(body);
    layout->addWidget(scroll, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel,
                                         &dialog);
    // "Save" here means "write the resolved file", not "keep a copy": the file
    // stays plain text and stays versioned by git.
    buttons->button(QDialogButtonBox::Save)->setText(tr("Write resolved file"));
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!QFile::exists(path)) {
            return;
        }
        QString resolved = merge.prefix.join(merge.newline);
        if (!merge.prefix.isEmpty()) {
            resolved += merge.newline;
        }
        for (int i = 0; i < merge.hunks.size(); ++i) {
            const auto choice = static_cast<LightCpp::Workbench::Git::MergeChoice>(
                choices.at(i).combo->currentData().toInt());
            const QStringList kept =
                LightCpp::Workbench::Git::resolveHunk(merge.hunks.at(i), choice);
            if (!kept.isEmpty()) {
                resolved += kept.join(merge.newline) + merge.newline;
            }
            if (i < merge.betweenTexts.size() && !merge.betweenTexts.at(i).isEmpty()) {
                resolved += merge.betweenTexts.at(i) + merge.newline;
            }
        }
        if (!merge.suffix.isEmpty()) {
            resolved += merge.suffix.join(merge.newline);
            resolved += merge.newline;
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)) {
            return;
        }
        out.write(resolved.toUtf8());
        out.commit();
        dialog.accept();
    });
    layout->addWidget(buttons);

    if (dialog.exec() == QDialog::Accepted) {
        // Re-open (or reload) the tab so the editor shows the resolved file
        // rather than the markers it was holding in memory.
        // Reopening the file through the normal path reloads it into the
        // existing tab (openFileInTab focuses a tab that is already open) and
        // refreshes the editor's "text on disk" baseline, which a plain
        // setPlainText() would leave stale.
        openFileInTab(path);
        statusBar()->showMessage(
            tr("Wrote the resolved %1 — stage it when it compiles")
                .arg(QFileInfo(path).fileName()),
            6000);
    }
}


// ---------------------------------------------------------------------------
// Package manager
// ---------------------------------------------------------------------------


// ---------------------------------------------------------------------------
// Hex / log / image viewers
// ---------------------------------------------------------------------------

namespace {

/// A viewer tab: one read-only widget with a small header. Deliberately not a
/// CodeEditor — a hex dump is not a document to edit, and pretending it is
/// would put a caret and a save button on content that must not be saved.
class ViewerTab : public QWidget {
public:
    ViewerTab(const QString& title, QWidget* content, QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(title);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        auto* bar = new QWidget(this);
        bar->setObjectName(QStringLiteral("viewerHeader"));
        auto* barLayout = new QHBoxLayout(bar);
        barLayout->setContentsMargins(8, 4, 8, 4);
        title_ = new QLabel(title, bar);
        title_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        barLayout->addWidget(title_, 1);
        layout->addWidget(bar);
        layout->addWidget(content, 1);
    }

    void setTitle(const QString& title)
    {
        setObjectName(title);
        title_->setText(title);
        title_->setToolTip(title);
    }

private:
    QLabel* title_ = nullptr;
};

/// Cap on what a viewer reads: a 2 GB coredump would otherwise be loaded to
/// be shown, and the first megabyte is where the answer always is.
constexpr qint64 kViewerByteLimit = 8 * 1024 * 1024;

}  // namespace

QWidget* MainWindow::openInViewer(const QString& path)
{
    namespace Viewer = LightCpp::Workbench::Viewer;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return nullptr;
    }
    const QByteArray head = file.read(4096);
    const Viewer::BinaryKind kind = Viewer::sniffBytes(head);
    const bool isImage = Viewer::isImageKind(kind);

    // A log is text that *says* it is a log: level tags, or the usual
    // timestamp shapes, on a good share of its lines. A single "[ERROR]" in
    // prose is not enough.
    bool looksLikeLog = false;
    if (kind == Viewer::BinaryKind::Text) {
        const QByteArray sample = file.peek(qMin<qint64>(256 * 1024, file.size()));
        const QList<Viewer::LogLine> lines =
            Viewer::parseLog(QString::fromUtf8(sample));
        int tagged = 0;
        for (const auto& line : lines) {
            if (line.level != Viewer::Level::Unknown && !line.timestamp.isEmpty()) {
                ++tagged;
            }
        }
        looksLikeLog = lines.size() >= 4 && tagged * 3 >= lines.size();
    }
    const bool hexView = !isImage && kind != Viewer::BinaryKind::Text;
    if (!isImage && !looksLikeLog && !hexView) {
        file.close();
        return nullptr;  // ordinary text: the editor is the right viewer
    }

    if (isImage) {
        file.close();
        auto* view = new QLabel(this);
        view->setAlignment(Qt::AlignCenter);
        QPixmap pixmap;
        // The size cap matters here too: a 30000x30000 PNG is a memory bomb.
        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (reader.canRead()) {
            QSize target = reader.size();
            if (target.isValid() && (target.width() > 4096 || target.height() > 4096)) {
                target.scale(4096, 4096, Qt::KeepAspectRatio);
                reader.setScaledSize(target);
            }
            pixmap = QPixmap::fromImage(reader.read());
        }
        if (pixmap.isNull()) {
            view->setText(tr("Cannot display %1: %2")
                              .arg(QFileInfo(path).fileName(),
                                   reader.errorString()));
        } else {
            view->setPixmap(pixmap);
        }
        view->setObjectName(QStringLiteral("imageViewer"));
        auto* tab = new ViewerTab(QFileInfo(path).fileName(), view, this);
        tabWidget_->addTab(tab, QFileInfo(path).fileName());
        return tab;
    }

    file.seek(0);
    const QByteArray bytes = file.read(kViewerByteLimit);
    const bool truncated = file.size() > bytes.size();
    file.close();

    if (looksLikeLog) {
        const QList<Viewer::LogLine> lines =
            Viewer::parseLog(QString::fromUtf8(bytes));
        auto* view = new QPlainTextEdit(this);
        view->setReadOnly(true);
        view->setLineWrapMode(QPlainTextEdit::NoWrap);
        view->setObjectName(QStringLiteral("logViewer"));
        // Formatting per line, not per document: the point of the viewer is
        // that the eye finds the errors, and a coloured line is how.
        for (const auto& line : lines) {
            QTextCharFormat format;
            switch (line.level) {
            case Viewer::Level::Error:
            case Viewer::Level::Critical:
                format.setForeground(QColor(0xC0, 0x20, 0x20));
                break;
            case Viewer::Level::Warning:
                format.setForeground(QColor(0xB0, 0x70, 0x00));
                break;
            case Viewer::Level::Debug:
                format.setForeground(QColor(0x80, 0x80, 0x80));
                break;
            default:
                break;
            }
            QTextCursor cursor(view->document());
            cursor.movePosition(QTextCursor::End);
            if (cursor.position() > 0) {
                cursor.insertBlock();
            }
            cursor.insertText(line.text, format);
        }
        const Viewer::LevelCounts counts = Viewer::countLevels(lines);
        auto* tab = new ViewerTab(QFileInfo(path).fileName(), view, this);
        tab->setTitle(tr("%1 — %2")
                          .arg(QFileInfo(path).fileName(),
                               Viewer::describeCounts(counts)));
        tabWidget_->addTab(tab, QFileInfo(path).fileName());
        return tab;
    }

    // Hex: the offsets are absolute (row * bytesPerRow), so a truncated read
    // still reports the real file offsets rather than restarting at zero.
    auto* view = new QPlainTextEdit(this);
    view->setReadOnly(true);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    view->setObjectName(QStringLiteral("hexViewer"));
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view->setPlainText(Viewer::hexDumpText(bytes, 0, 16));
    auto* tab = new ViewerTab(
        tr("%1 — %2 bytes%3")
            .arg(QFileInfo(path).fileName())
            .arg(QFileInfo(path).size())
            .arg(truncated ? tr(" (showing the first %1)").arg(bytes.size())
                           : QString()),
        view, this);
    tabWidget_->addTab(tab, QFileInfo(path).fileName());
    return tab;
}


// ---------------------------------------------------------------------------
// Debugger symbol layer
// ---------------------------------------------------------------------------

LightCpp::Workbench::Debug::SymbolSettings MainWindow::symbolSettings() const
{
    using LightCpp::Workbench::Debug::PathMapping;
    using LightCpp::Workbench::Debug::SymbolSettings;

    SymbolSettings settings;
    const LightCpp::Settings::Preferences prefs = settings_->preferences();
    settings.prettyPrinting = prefs.debugger.prettyPrinting;
    settings.showEnumerators = prefs.debugger.showEnumerators;
    settings.dynamicType = prefs.debugger.dynamicType;

    // The settings store alternating from/to entries; the model wants pairs.
    // A dangling `from` is dropped rather than paired with an empty `to`,
    // which would rewrite every path under the source root onto the root
    // itself — a mapping that "works" and points at the wrong files.
    const QStringList& flat = prefs.debugger.sourceMappings;
    for (qsizetype i = 0; i + 1 < flat.size(); i += 2) {
        PathMapping mapping;
        mapping.from = flat.at(i).trimmed();
        mapping.to = flat.at(i + 1).trimmed();
        if (mapping.isValid() && settings.sourceMappings.size() < SymbolSettings::kMaxMappings) {
            settings.sourceMappings.append(mapping);
        }
    }
    for (const QString& path : prefs.debugger.symbolSearchPaths) {
        if (!path.trimmed().isEmpty()
            && settings.symbolSearchPaths.size() < SymbolSettings::kMaxPaths) {
            settings.symbolSearchPaths.append(path.trimmed());
        }
    }
    for (const QString& path : prefs.debugger.natvisFiles) {
        if (!path.trimmed().isEmpty() && settings.natvisFiles.size() < SymbolSettings::kMaxPaths) {
            settings.natvisFiles.append(path.trimmed());
        }
    }
    return settings;
}

void MainWindow::applySymbolSettings()
{
    if (debugger_ == nullptr) {
        return;
    }
    using LightCpp::Workbench::Debug::Backend;
    const LightCpp::App::DebuggerController::Backend raw = debugger_->backend();
    Backend backend = Backend::Unknown;
    switch (raw) {
    case LightCpp::App::DebuggerController::Backend::Gdb:
        backend = Backend::Gdb;
        break;
    case LightCpp::App::DebuggerController::Backend::Lldb:
        backend = Backend::Lldb;
        break;
    case LightCpp::App::DebuggerController::Backend::Cdb:
        backend = Backend::Cdb;
        break;
    case LightCpp::App::DebuggerController::Backend::Unknown:
        break;
    }
    if (backend == Backend::Unknown) {
        return;
    }
    LightCpp::Workbench::Debug::SymbolSettings settings = symbolSettings();
    // natvis is loaded in precedence order, not list order: the last file
    // loaded owns the type, so the user's file has to come after the
    // toolchain's or their visualiser is silently ignored. Origin is decided
    // here because only the IDE knows which list an entry came from.
    QList<LightCpp::Workbench::Debug::NatvisCandidate> candidates;
    for (const QString& path : settings.natvisFiles) {
        LightCpp::Workbench::Debug::NatvisCandidate candidate;
        candidate.path = path;
        candidate.origin = LightCpp::Workbench::Debug::NatvisOrigin::User;
        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            candidate.types = LightCpp::Workbench::Debug::natvisTypesIn(
                QString::fromUtf8(file.readAll()));
        }
        candidates.append(candidate);
    }
    const QList<LightCpp::Workbench::Debug::NatvisFile> ordered =
        LightCpp::Workbench::Debug::orderNatvis(candidates);
    settings.natvisFiles.clear();
    for (const auto& file : ordered) {
        settings.natvisFiles.append(file.path);
    }
    const auto conflicts = LightCpp::Workbench::Debug::natvisConflicts(candidates);
    for (const auto& conflict : conflicts) {
        outputPanel_->appendDebugOutput(
            tr("natvis: %1 is defined in %2 — the last one wins")
                .arg(conflict.first, conflict.second.join(QStringLiteral(", "))));
    }
    const QStringList commands =
        LightCpp::Workbench::Debug::startupCommands(backend, settings);
    if (commands.isEmpty()) {
        return;
    }
    outputPanel_->appendDebugOutput(
        tr("--- symbol settings (%1) ---")
            .arg(LightCpp::Workbench::Debug::backendName(backend)));
    outputPanel_->appendDebugOutput(
        LightCpp::Workbench::Debug::describe(settings));
    // Through the controller, so the single owner of the process is still the
    // only thing writing to it, and the commands land in the log in order.
    debugger_->sendCommands(commands);
}

void MainWindow::showDebugSymbolSettings()
{
    using LightCpp::Workbench::Debug::PathMapping;
    using namespace LightCpp::Workbench;

    const LightCpp::Settings::Preferences prefs = settings_->preferences();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Debugger Symbol Settings"));
    dialog.resize(700, 560);
    auto* layout = new QVBoxLayout(&dialog);

    auto* pretty = new QCheckBox(
        tr("Pretty-print containers and smart pointers"), &dialog);
    pretty->setToolTip(tr(
        "Off: a std::vector prints as its internal pointers.\n"
        "On: it prints as {1, 2, 3}."));
    pretty->setChecked(prefs.debugger.prettyPrinting);
    layout->addWidget(pretty);

    auto* enumerators = new QCheckBox(tr("Show enumerators by name"), &dialog);
    enumerators->setToolTip(tr("Print Color::Red rather than 1."));
    enumerators->setChecked(prefs.debugger.showEnumerators);
    layout->addWidget(enumerators);

    auto* dynamicType = new QCheckBox(
        tr("Resolve dynamic types of polymorphic objects"), &dialog);
    dynamicType->setToolTip(tr(
        "A Base* pointing at a Derived prints its Derived members.\n"
        "Costs a lookup per frame."));
    dynamicType->setChecked(prefs.debugger.dynamicType);
    layout->addWidget(dynamicType);

    // Source mappings: the pair is the whole point, so it is edited as one
    // row. A list of single paths would let the two halves of a rule drift
    // apart, which is the failure this replaces.
    auto* mappingGroup = new QGroupBox(tr("Source path mapping"), &dialog);
    auto* mappingLayout = new QVBoxLayout(mappingGroup);
    auto* mappingHint = new QLabel(
        tr("For binaries built elsewhere: what the debug info says → where the "
           "file is on this machine."),
        mappingGroup);
    mappingHint->setWordWrap(true);
    mappingLayout->addWidget(mappingHint);
    auto* mappingTree = new QTreeWidget(mappingGroup);
    mappingTree->setObjectName(QStringLiteral("debugSourceMappings"));
    mappingTree->setHeaderLabels({tr("Debug info says"), tr("Real path")});
    mappingTree->setRootIsDecorated(false);
    mappingTree->setUniformRowHeights(true);
    const QStringList& flat = prefs.debugger.sourceMappings;
    for (qsizetype i = 0; i + 1 < flat.size(); i += 2) {
        auto* item = new QTreeWidgetItem(mappingTree);
        item->setText(0, flat.at(i));
        item->setText(1, flat.at(i + 1));
        item->setFlags(item->flags() | Qt::ItemIsEditable);
    }
    mappingLayout->addWidget(mappingTree, 1);
    auto* mappingButtons = new QHBoxLayout();
    auto* addMapping = new QPushButton(tr("Add"), mappingGroup);
    auto* removeMapping = new QPushButton(tr("Remove"), mappingGroup);
    mappingButtons->addWidget(addMapping);
    mappingButtons->addWidget(removeMapping);
    mappingButtons->addStretch(1);
    mappingLayout->addLayout(mappingButtons);
    connect(addMapping, &QPushButton::clicked, mappingGroup, [mappingTree] {
        auto* item = new QTreeWidgetItem(mappingTree);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        mappingTree->editItem(item, 0);
    });
    connect(removeMapping, &QPushButton::clicked, mappingGroup, [mappingTree] {
        delete mappingTree->currentItem();
    });
    layout->addWidget(mappingGroup, 1);

    // Symbol search paths and natvis: one path per line. A file dialog per
    // row would be slower than pasting a list for the case these exist for
    // (a build server's symbol directory).
    auto* pathsGroup = new QGroupBox(tr("Extra symbol locations"), &dialog);
    auto* pathsLayout = new QVBoxLayout(pathsGroup);
    pathsLayout->addWidget(new QLabel(
        tr("Directories searched for separate debug information (.debug / .pdb), "
           "one per line:"), pathsGroup));
    auto* symbolPaths = new QPlainTextEdit(
        prefs.debugger.symbolSearchPaths.join(QLatin1Char('\n')), pathsGroup);
    symbolPaths->setMaximumHeight(80);
    pathsLayout->addWidget(symbolPaths);
    pathsLayout->addWidget(new QLabel(
        tr("natvis visualiser files (cdb only), one per line:"), pathsGroup));
    auto* natvis = new QPlainTextEdit(
        prefs.debugger.natvisFiles.join(QLatin1Char('\n')), pathsGroup);
    natvis->setMaximumHeight(80);
    pathsLayout->addWidget(natvis);
    layout->addWidget(pathsGroup, 1);

    auto* summary = new QLabel(&dialog);
    summary->setWordWrap(true);
    summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(summary);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        LightCpp::Settings::Preferences updated = prefs;
        updated.debugger.prettyPrinting = pretty->isChecked();
        updated.debugger.showEnumerators = enumerators->isChecked();
        updated.debugger.dynamicType = dynamicType->isChecked();
        updated.debugger.sourceMappings.clear();
        for (int i = 0; i < mappingTree->topLevelItemCount(); ++i) {
            const QTreeWidgetItem* item = mappingTree->topLevelItem(i);
            const QString from = item->text(0).trimmed();
            const QString to = item->text(1).trimmed();
            if (from.isEmpty() || to.isEmpty()) {
                continue;  // half a rule: drop it rather than store it
            }
            updated.debugger.sourceMappings << from << to;
        }
        const auto lines = [](const QPlainTextEdit* edit) {
            QStringList out;
            for (const QString& line : edit->toPlainText().split(QLatin1Char('\n'))) {
                if (!line.trimmed().isEmpty()) {
                    out.append(line.trimmed());
                }
            }
            return out;
        };
        updated.debugger.symbolSearchPaths = lines(symbolPaths);
        updated.debugger.natvisFiles = lines(natvis);

        // Serialise the whole preferences document with the new values (that
        // is what keeps the JSON shape in one place) and take only the
        // "debugger" subtree out of it — the rest of the file may hold keys
        // this build does not model, and writing them back would either drop
        // them or resurrect stale values.
        const QJsonObject full =
            LightCpp::Settings::toJson(updated);
        const QJsonObject debuggerSection =
            full.value(QStringLiteral("debugger")).toObject();
        if (!persistPreferenceSection(QStringLiteral("debugger"), debuggerSection)) {
            QMessageBox::warning(
                this, tr("Debugger Symbol Settings"),
                tr("Could not write the settings file."));
        }
        dialog.accept();
    });
    layout->addWidget(buttons);

    // The summary is generated from the model, not written by hand, so the
    // dialog cannot describe behaviour the commands do not implement.
    summary->setText(Debug::describe(symbolSettings()));

    if (dialog.exec() == QDialog::Accepted) {
        statusBar()->showMessage(
            tr("Symbol settings saved — they apply at the next session start"),
            5000);
    }
}

// --- external tools (§九 tool.external) ------------------------------------

namespace {

namespace ExtTools = LightCpp::Workbench::ExternalTools;

/// Which shell a template will be expanded for on this host.
ExtTools::Shell hostShell()
{
#ifdef Q_OS_WIN
    return ExtTools::Shell::Windows;
#else
    return ExtTools::Shell::Posix;
#endif
}

/// The editor's selection, or the whole line when nothing is selected. A tool
/// that greps for `${selection}` is nearly always pointed at what the user
/// highlighted; falling back to the line means a bare caret still runs.
QString selectionForTool(CodeEditor* editor)
{
    if (editor == nullptr) {
        return {};
    }
    const QTextCursor cursor = editor->textCursor();
    if (cursor.hasSelection()) {
        return cursor.selectedText();
    }
    const QTextBlock block = cursor.block();
    return block.isValid() ? block.text() : QString();
}

}  // namespace

void MainWindow::rebuildExternalToolMenu()
{
    if (externalToolsMenu_ == nullptr) {
        return;
    }
    externalToolsMenu_->clear();
    const QList<LightCpp::Settings::ExternalTool>& tools =
        settings_->preferences().externalTools;
    for (int i = 0; i < tools.size(); ++i) {
        const auto& tool = tools.at(i);
        auto* action = externalToolsMenu_->addAction(tool.name);
        action->setObjectName(QStringLiteral("actionExternalTool_%1").arg(tool.id));
        // The full command line as the tooltip: the menu entry has to stay
        // one line, but the user needs to see what will actually run.
        action->setStatusTip(ExtTools::describe(tool.command, tool.arguments, 200));
        action->setToolTip(action->statusTip());
        action->setEnabled(!tool.command.trimmed().isEmpty());
        connect(action, &QAction::triggered, this,
                [this, i] { runExternalTool(i); });
    }
    if (!tools.isEmpty()) {
        externalToolsMenu_->addSeparator();
    }
    externalToolsMenu_->addAction(actManageExternalTools_);
}

void MainWindow::runExternalTool(int index)
{
    const QList<LightCpp::Settings::ExternalTool> tools =
        settings_->preferences().externalTools;
    if (index < 0 || index >= tools.size()) {
        return;
    }
    const LightCpp::Settings::ExternalTool tool = tools.at(index);
    CodeEditor* ed = currentEditor();
    ExtTools::Context context;
    context.file = ed != nullptr ? ed->filePath() : QString();
    context.projectRoot = projectRootDirectory();
    context.buildDir = buildDirectoryPath();
    context.selection = selectionForTool(ed);

    QStringList missing;
    const QString command =
        ExtTools::quoteForShell(tool.command.trimmed(), hostShell());
    const QString arguments =
        ExtTools::expand(tool.arguments, context, hostShell(), &missing);
    if (!missing.isEmpty()) {
        // Refusing beats running: `grep "" file` is not an error message a
        // user can act on, and a silently empty argument list can mean the
        // command does something destructive.
        statusBar()->showMessage(
            tr("%1 needs %2, which is not available here.")
                .arg(tool.name, missing.join(QStringLiteral(", "))),
            6000);
        return;
    }

    if (tool.confirmBeforeRun) {
        const auto answer = QMessageBox::question(
            this, tr("Run %1").arg(tool.name),
            tr("%1?\n\nWorking directory: %2")
                .arg(ExtTools::describe(tool.command, arguments, 300),
                     ExtTools::workingDirectoryFor(tool.workingDirectory, context,
                                                   hostShell())));
        if (answer != QMessageBox::Yes) {
            return;
        }
    }

    auto* process = new QProcess(this);
    process->setProgram(tool.command.trimmed());
    // The template is a shell fragment by design (`&&`, redirection, pipes),
    // so it is handed to the shell as one string rather than split on spaces.
    process->setArguments({arguments});
#ifdef Q_OS_WIN
    process->setNativeArguments(arguments);
    process->setProgram(QStringLiteral("cmd.exe"));
    process->setArguments({QStringLiteral("/c"), tool.command.trimmed()});
#endif
    const QString workingDirectory =
        ExtTools::workingDirectoryFor(tool.workingDirectory, context, hostShell());
    if (!workingDirectory.isEmpty()) {
        process->setWorkingDirectory(workingDirectory);
    }
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        outputPanel_->appendProgramOutput(QString::fromLocal8Bit(
            process->readAllStandardOutput()));
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, process] {
        outputPanel_->appendProgramOutput(QString::fromLocal8Bit(
            process->readAllStandardError()));
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process, tool](int exitCode, QProcess::ExitStatus status) {
        outputPanel_->appendProgramOutput(
            status == QProcess::NormalExit
                ? tr("[%1 finished, exit %2]").arg(tool.name).arg(exitCode)
                : tr("[%1 crashed]").arg(tool.name));
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this,
            [this, process, tool](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            outputPanel_->appendProgramOutput(
                tr("[%1 could not start: %2]").arg(tool.name, process->errorString()));
            process->deleteLater();
        }
    });
    outputPanel_->appendProgramOutput(
        tr("$ %1 %2").arg(tool.command, arguments).trimmed());
    process->start();
}

void MainWindow::showExternalToolsDialog()
{
    namespace ExtTools = LightCpp::Workbench::ExternalTools;

    // A local copy: the dialog may be cancelled, and a half-edited list must
    // not reach the settings store.
    QList<LightCpp::Settings::ExternalTool> tools =
        settings_->preferences().externalTools;

    QDialog dialog(this);
    dialog.setWindowTitle(tr("External Tools"));
    auto* layout = new QVBoxLayout(&dialog);

    auto* list = new QListWidget(&dialog);
    list->setObjectName(QStringLiteral("externalToolsList"));
    for (const auto& tool : tools) {
        auto* row = new QListWidgetItem(tool.name, list);
        row->setToolTip(ExtTools::describe(tool.command, tool.arguments, 200));
    }
    layout->addWidget(list, 1);

    auto* editorBox = new QGroupBox(tr("Selected tool"), &dialog);
    auto* form = new QFormLayout(editorBox);
    auto* nameEdit = new QLineEdit(editorBox);
    auto* commandEdit = new QLineEdit(editorBox);
    auto* argumentsEdit = new QLineEdit(editorBox);
    auto* workDirEdit = new QLineEdit(editorBox);
    auto* captureCheck = new QCheckBox(tr("Capture output in the Output panel"), editorBox);
    auto* confirmCheck = new QCheckBox(tr("Ask before running"), editorBox);
    argumentsEdit->setPlaceholderText(
        tr("--dry-run ${file}   (placeholders listed below)"));
    form->addRow(tr("Name:"), nameEdit);
    form->addRow(tr("Command:"), commandEdit);
    form->addRow(tr("Arguments:"), argumentsEdit);
    form->addRow(tr("Working directory:"), workDirEdit);
    form->addRow(QString(), captureCheck);
    form->addRow(QString(), confirmCheck);
    auto* help = new QLabel(
        tr("Placeholders: %1").arg(ExtTools::placeholderNames().join(QStringLiteral("  "))),
        editorBox);
    help->setWordWrap(true);
    form->addRow(QString(), help);
    layout->addWidget(editorBox);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel,
                                         &dialog);
    auto* addButton = buttons->addButton(tr("Add"), QDialogButtonBox::ActionRole);
    auto* removeButton = buttons->addButton(tr("Remove"), QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);

    // Loading a row into the form and reading it back is the only way the
    // dialog and the list can disagree — so both directions go through these
    // two lambdas and nothing else touches the widgets.
    auto loadRow = [&](int index) {
        const bool valid = index >= 0 && index < tools.size();
        editorBox->setEnabled(valid);
        if (!valid) {
            nameEdit->clear();
            commandEdit->clear();
            argumentsEdit->clear();
            workDirEdit->clear();
            return;
        }
        const auto& tool = tools.at(index);
        nameEdit->setText(tool.name);
        commandEdit->setText(tool.command);
        argumentsEdit->setText(tool.arguments);
        workDirEdit->setText(tool.workingDirectory);
        captureCheck->setChecked(tool.captureOutput);
        confirmCheck->setChecked(tool.confirmBeforeRun);
    };
    auto storeRow = [&](int index) {
        if (index < 0 || index >= tools.size()) {
            return;
        }
        auto& tool = tools[index];
        tool.name = nameEdit->text().trimmed();
        tool.command = commandEdit->text().trimmed();
        tool.arguments = argumentsEdit->text();
        tool.workingDirectory = workDirEdit->text().trimmed();
        tool.captureOutput = captureCheck->isChecked();
        tool.confirmBeforeRun = confirmCheck->isChecked();
        if (tool.name.isEmpty()) {
            tool.name = tool.command;
        }
        if (auto* row = list->item(index)) {
            row->setText(tool.name);
            row->setToolTip(ExtTools::describe(tool.command, tool.arguments, 200));
        }
    };

    connect(list, &QListWidget::currentRowChanged, &dialog, [&](int row) {
        loadRow(row);
    });
    connect(addButton, &QPushButton::clicked, &dialog, [&] {
        LightCpp::Settings::ExternalTool tool;
        QStringList existing;
        for (const auto& item : tools) {
            existing << item.id;
        }
        tool.id = ExtTools::makeId(tr("New tool"), existing);
        tool.name = tr("New tool");
        tool.command.clear();
        tools.append(tool);
        list->addItem(tool.name);
        list->setCurrentRow(list->count() - 1);
        commandEdit->setFocus();
    });
    connect(removeButton, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        if (row < 0) {
            return;
        }
        tools.removeAt(row);
        delete list->takeItem(row);
        loadRow(qMin(row, list->count() - 1));
    });
    // Every keystroke updates the model: there is no OK/Cancel pair for the
    // fields, only for the dialog, so an edit must not be lost by clicking
    // another row first.
    for (QLineEdit* edit : {nameEdit, commandEdit, argumentsEdit, workDirEdit}) {
        connect(edit, &QLineEdit::textChanged, &dialog, [&, edit] {
            Q_UNUSED(edit)
            storeRow(list->currentRow());
        });
    }
    for (QCheckBox* box : {captureCheck, confirmCheck}) {
        connect(box, &QCheckBox::toggled, &dialog, [&, box] {
            Q_UNUSED(box)
            storeRow(list->currentRow());
        });
    }
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        // A tool with no command cannot run; dropping it on save is kinder
        // than saving an entry that silently does nothing.
        QJsonArray written;
        for (const auto& tool : tools) {
            if (tool.command.trimmed().isEmpty()) {
                continue;
            }
            written.append(QJsonObject{
                {QStringLiteral("id"), tool.id},
                {QStringLiteral("name"), tool.name},
                {QStringLiteral("command"), tool.command},
                {QStringLiteral("arguments"), tool.arguments},
                {QStringLiteral("workingDirectory"), tool.workingDirectory},
                {QStringLiteral("captureOutput"), tool.captureOutput},
                {QStringLiteral("confirmBeforeRun"), tool.confirmBeforeRun},
            });
        }
        persistPreferenceSection(QStringLiteral("externalTools"), written);
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (list->count() > 0) {
        list->setCurrentRow(0);
    } else {
        loadRow(-1);
    }
    dialog.exec();
    rebuildExternalToolMenu();
}

void MainWindow::showPackageManager()
{
    namespace Pkg = LightCpp::Workbench::Pkg;

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Package Manager"));
    dialog.resize(820, 560);
    auto* layout = new QVBoxLayout(&dialog);

    auto* top = new QHBoxLayout();
    top->addWidget(new QLabel(tr("Manager:"), &dialog));
    auto* managerCombo = new QComboBox(&dialog);
    managerCombo->setObjectName(QStringLiteral("packageManagerCombo"));
    const QList<Pkg::Manager> managers{
        Pkg::Manager::Vcpkg, Pkg::Manager::Conan, Pkg::Manager::Hunter,
        Pkg::Manager::Apt,   Pkg::Manager::Brew,  Pkg::Manager::Winget};
    for (const Pkg::Manager manager : managers) {
        managerCombo->addItem(Pkg::managerName(manager), int(manager));
    }
    top->addWidget(managerCombo);
    top->addWidget(new QLabel(tr("Package:"), &dialog));
    auto* nameEdit = new QLineEdit(&dialog);
    nameEdit->setObjectName(QStringLiteral("packageNameEdit"));
    nameEdit->setPlaceholderText(tr("fmt"));
    top->addWidget(nameEdit, 1);
    auto* searchButton = new QPushButton(tr("Search"), &dialog);
    auto* installButton = new QPushButton(tr("Install"), &dialog);
    auto* removeButton = new QPushButton(tr("Remove"), &dialog);
    top->addWidget(searchButton);
    top->addWidget(installButton);
    top->addWidget(removeButton);
    layout->addLayout(top);

    // The triplet only means something for vcpkg; it is shown, not hidden,
    // because that is where the user finds the CMake flag it has to match.
    auto* tripletRow = new QHBoxLayout();
    tripletRow->addWidget(new QLabel(tr("Triplet:"), &dialog));
    auto* tripletEdit = new QLineEdit(Pkg::hostTriplet(), &dialog);
    tripletRow->addWidget(tripletEdit, 1);
    tripletRow->addWidget(new QLabel(tr("CMake:"), &dialog));
    auto* cmakeFlag = new QLineEdit(&dialog);
    cmakeFlag->setReadOnly(true);
    tripletRow->addWidget(cmakeFlag, 2);
    layout->addLayout(tripletRow);

    auto* output = new QPlainTextEdit(&dialog);
    output->setReadOnly(true);
    output->setLineWrapMode(QPlainTextEdit::NoWrap);
    output->setObjectName(QStringLiteral("packageManagerOutput"));
    layout->addWidget(output, 1);

    auto* hint = new QLabel(&dialog);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    // The tool's own directory is the working directory for every command, so
    // a relative manifest path resolves where the user expects.
    const auto runTool = [this, output](const QString& program,
                                        const QStringList& arguments) {
        if (program.isEmpty()) {
            return;
        }
        auto* process = new QProcess(output);
        process->setProcessChannelMode(QProcess::MergedChannels);
        output->appendPlainText(QStringLiteral("$ %1 %2")
                                    .arg(program, arguments.join(QLatin1Char(' '))));
        QObject::connect(process,
                         QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                         output, [process, output](int code, QProcess::ExitStatus status) {
            const QString text = QString::fromLocal8Bit(process->readAll());
            if (!text.trimmed().isEmpty()) {
                output->appendPlainText(text.trimmed());
            }
            if (code != 0 || status != QProcess::NormalExit) {
                output->appendPlainText(
                    QStringLiteral("(exit %1)").arg(code));
            }
            process->deleteLater();
        });
        QObject::connect(process, &QProcess::errorOccurred, output,
                         [process, output](QProcess::ProcessError) {
            output->appendPlainText(process->errorString());
            process->deleteLater();
        });
        process->start(program, arguments);
    };

    const auto refreshFlag = [managerCombo, cmakeFlag, tripletEdit] {
        const auto manager = static_cast<Pkg::Manager>(
            managerCombo->currentData().toInt());
        const QStringList flags = Pkg::cmakeIntegrationArguments(
            manager, QString(), tripletEdit->text().trimmed());
        cmakeFlag->setText(flags.join(QLatin1Char(' ')));
        cmakeFlag->setToolTip(Pkg::integrationHint(
            manager, QString(), tripletEdit->text().trimmed()));
    };
    connect(managerCombo, &QComboBox::currentIndexChanged, &dialog,
            [refreshFlag, hint, managerCombo](int) {
        refreshFlag();
        const auto manager = static_cast<Pkg::Manager>(
            managerCombo->currentData().toInt());
        hint->setText(Pkg::integrationHint(manager, QString(),
                                           Pkg::hostTriplet()));
    });
    refreshFlag();
    hint->setText(Pkg::integrationHint(
        Pkg::Manager::Vcpkg, QString(), Pkg::hostTriplet()));

    connect(searchButton, &QPushButton::clicked, &dialog,
            [=, this] {
        const auto manager = static_cast<Pkg::Manager>(
            managerCombo->currentData().toInt());
        // Hunter is a CMake module with no CLI at all; saying so is better
        // than starting a process named "hunter" that does not exist.
        if (Pkg::versionArguments(manager).isEmpty()) {
            output->appendPlainText(
                tr("%1 has no command-line tool — add it in CMakeLists.txt.")
                    .arg(Pkg::managerName(manager)));
            return;
        }
        runTool(Pkg::managerName(manager),
                Pkg::searchArguments(manager, nameEdit->text().trimmed()));
    });
    connect(installButton, &QPushButton::clicked, &dialog,
            [=, this] {
        const auto manager = static_cast<Pkg::Manager>(
            managerCombo->currentData().toInt());
        if (nameEdit->text().trimmed().isEmpty()) {
            return;
        }
        runTool(Pkg::managerName(manager),
                Pkg::installArguments(manager, nameEdit->text().trimmed(),
                                      QString(), tripletEdit->text().trimmed()));
        refreshFlag();
    });
    connect(removeButton, &QPushButton::clicked, &dialog,
            [=, this] {
        const auto manager = static_cast<Pkg::Manager>(
            managerCombo->currentData().toInt());
        if (nameEdit->text().trimmed().isEmpty()) {
            return;
        }
        runTool(Pkg::managerName(manager),
                Pkg::removeArguments(manager, nameEdit->text().trimmed()));
    });

    dialog.exec();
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
    refreshGitPanel(summary);
    showGitStatus(summary, gitStatusWantsFileList_);
    gitStatusWantsFileList_ = false;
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
    if (actGitDiff_ != nullptr) {
        actGitDiff_->setEnabled(inRepository_);
    }
    if (actGitDiffStaged_ != nullptr) {
        actGitDiffStaged_->setEnabled(inRepository_);
    }
    if (actGitInit_ != nullptr) {
        actGitInit_->setEnabled(!inRepository_);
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
    bool accepted = false;
    const QString message = QInputDialog::getMultiLineText(
        this, tr("Commit"), tr("Commit message:"), QString(), &accepted);
    if (!accepted || message.trimmed().isEmpty()) {
        return;
    }
    git_->run({QStringLiteral("commit"), QStringLiteral("-m"), message.trimmed()},
              QStringLiteral("git commit"));
}

void MainWindow::onGitLog()
{
    git_->run({QStringLiteral("log"), QStringLiteral("--oneline"),
               QStringLiteral("-n"), QStringLiteral("40")},
              QStringLiteral("git log --oneline -n 40"));
}

void MainWindow::showGitDiff(bool staged)
{
    QStringList args{QStringLiteral("diff")};
    if (staged) {
        args << QStringLiteral("--staged");
    }
    // Narrowing to the active file is what makes the command useful from the
    // editor; with nothing open it shows the whole tree, which is still the
    // right answer to "what have I changed".
    if (CodeEditor* ed = currentEditor(); ed != nullptr && !ed->filePath().isEmpty()) {
        args << QStringLiteral("--") << QDir::fromNativeSeparators(ed->filePath());
    }
    git_->run(args, staged ? tr("git diff --staged") : tr("git diff"));
}

namespace {

/// The item-data role that carries the changed character spans of a diff
/// cell. A QTreeWidgetItem can only paint one background per cell, so the
/// character-level highlight has to be drawn by the delegate — this role is
/// how the spans get from the model to it.
constexpr int kInlineSpanRole = Qt::UserRole + 41;

/// A role payload holding a span list. QVariant has no list-of-struct
/// conversion, so the spans are flattened to (start, length) pairs and
/// rebuilt by the delegate.
QList<int> spanListToVariant(const QList<LightCpp::Workbench::Git::InlineSpan>& spans)
{
    QList<int> flat;
    flat.reserve(spans.size() * 2);
    for (const auto& span : spans) {
        flat.append(span.start);
        flat.append(span.length);
    }
    return flat;
}

/// Paints a diff cell: the text, then the character-level highlight on top of
/// whatever background the row already has. A cell without spans is painted by
/// the base class, so a context row costs nothing extra.
class SideBySideDelegate : public QStyledItemDelegate {
public:
    explicit SideBySideDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);
        const QVariant payload = index.data(kInlineSpanRole);
        if (!payload.isValid()) {
            return;
        }
        const QList<int> flat = payload.value<QList<int>>();
        if (flat.size() < 2) {
            return;
        }
        const QString text = index.data(Qt::DisplayRole).toString();
        if (text.isEmpty()) {
            return;
        }
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QWidget* widget = opt.widget;
        QStyle* style = widget != nullptr ? widget->style() : QApplication::style();
        const QRect textRect =
            style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget)
                .adjusted(opt.fontMetrics.horizontalAdvance(QLatin1Char(' ')), 0, 0, 0);

        QColor highlight(0x8a, 0x28, 0x28);
        if (index.column() == 3) {
            highlight = QColor(0x28, 0x7a, 0x38);
        }
        highlight.setAlpha(200);

        painter->save();
        painter->setClipRect(textRect);
        const QFontMetrics metrics = opt.fontMetrics;
        for (qsizetype i = 0; i + 1 < flat.size(); i += 2) {
            const int start = std::clamp(flat.at(i), 0, int(text.size()));
            const int length = std::max(0, flat.at(i + 1));
            if (length == 0) {
                continue;
            }
            const int left = textRect.left() + metrics.horizontalAdvance(text.left(start));
            const int width =
                metrics.horizontalAdvance(text.mid(start, length));
            painter->fillRect(QRect(left, textRect.top(), std::max(width, 2),
                                    textRect.height()),
                              highlight);
            // Redraw the characters over the highlight: filling over the text
            // would leave the change invisible exactly where it matters.
            painter->setPen(opt.palette.color(QPalette::Text));
            painter->drawText(QRect(left, textRect.top(), width, textRect.height()),
                              Qt::AlignLeft | Qt::AlignVCenter, text.mid(start, length));
        }
        painter->restore();
    }
};

}  // namespace

void MainWindow::showSideBySideDiff(bool staged)
{
    CodeEditor* editor = currentEditor();
    if (editor == nullptr || editor->filePath().isEmpty() || git_ == nullptr) {
        outputPanel_->showChannel(OutputPanel::ChannelGit);
        outputPanel_->appendGitOutput(
            tr("--- Side-by-side diff needs a saved file in a repository ---"));
        return;
    }
    const QString file = editor->filePath();
    const QString relative = QDir(git_->workingDirectory())
                                 .relativeFilePath(file)
                                 .replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (relative.startsWith(QLatin1String(".."))) {
        outputPanel_->showChannel(OutputPanel::ChannelGit);
        outputPanel_->appendGitOutput(tr("--- %1 is outside the repository ---").arg(file));
        return;
    }
    QStringList args{QStringLiteral("diff"), QStringLiteral("-U3")};
    if (staged) {
        args << QStringLiteral("--staged");
    }
    args << QStringLiteral("--") << relative;
    git_->runForResult(args, tr("git diff"), [this, relative](const QString& text, int exitCode) {
        if (exitCode != 0) {
            outputPanel_->showChannel(OutputPanel::ChannelGit);
            outputPanel_->appendGitOutput(text);
            return;
        }
        const QList<LightCpp::Workbench::Git::DiffFile> files =
            LightCpp::Workbench::Git::parseUnifiedDiff(text);
        if (files.isEmpty() || files.first().hunks.isEmpty()) {
            statusBar()->showMessage(
                tr("%1 has no differences to show").arg(relative), 4000);
            return;
        }
        QDialog dialog(this);
        dialog.setObjectName(QStringLiteral("sideBySideDiffDialog"));
        dialog.setWindowTitle(tr("Diff — %1").arg(relative));
        dialog.resize(1100, 700);
        auto* layout = new QVBoxLayout(&dialog);
        auto* summary = new QLabel(&dialog);
        int added = 0;
        int removed = 0;
        for (const auto& file : files) {
            added += file.added;
            removed += file.removed;
        }
        summary->setText(tr("%1 file(s), %2 hunk(s), +%3 / -%4")
                             .arg(files.size())
                             .arg(files.first().hunks.size())
                             .arg(added)
                             .arg(removed));
        layout->addWidget(summary);

        auto* tree = new QTreeWidget(&dialog);
        tree->setObjectName(QStringLiteral("sideBySideDiffTree"));
        tree->setRootIsDecorated(false);
        tree->setUniformRowHeights(true);
        tree->setAlternatingRowColors(true);
        tree->setColumnCount(4);
        tree->setHeaderLabels({tr("Left"), QString(), QString(), tr("Right")});
        tree->setColumnWidth(0, 40);
        tree->setColumnWidth(1, 500);
        tree->setColumnWidth(2, 40);
        tree->setColumnWidth(3, 500);

        const QList<LightCpp::Workbench::Git::SideBySideRow> rows =
            LightCpp::Workbench::Git::alignDiff(files);
        for (const auto& row : rows) {
            auto* item = new QTreeWidgetItem(tree);
            item->setText(0, row.oldLine > 0 ? QString::number(row.oldLine) : QString());
            item->setText(1, row.left);
            item->setText(2, row.newLine > 0 ? QString::number(row.newLine) : QString());
            item->setText(3, row.right);
            if (row.gap) {
                item->setText(1, QString(QChar(0x22EF)));
                item->setFirstColumnSpanned(false);
                continue;
            }
            const QColor removedTint(0x4a, 0x1f, 0x1f);
            const QColor addedTint(0x1f, 0x40, 0x24);
            const QColor removedStrong(0x8a, 0x28, 0x28);
            const QColor addedStrong(0x28, 0x7a, 0x38);
            if (row.leftChanged) {
                item->setBackground(1, removedTint);
            }
            if (row.rightChanged) {
                item->setBackground(3, addedTint);
            }
            if (row.leftChanged && row.rightChanged) {
                // The whole reason the alignment exists: a line that changed
                // by one character should highlight that character, not the
                // line. Without this a typo fix reads as a rewrite.
                QList<LightCpp::Workbench::Git::InlineSpan> leftSpans;
                QList<LightCpp::Workbench::Git::InlineSpan> rightSpans;
                LightCpp::Workbench::Git::inlineDiff(row.left, row.right, &leftSpans,
                                                     &rightSpans);
                if (!leftSpans.isEmpty()) {
                    item->setData(1, kInlineSpanRole,
                                  QVariant::fromValue(spanListToVariant(leftSpans)));
                }
                if (!rightSpans.isEmpty()) {
                    item->setData(3, kInlineSpanRole,
                                  QVariant::fromValue(spanListToVariant(rightSpans)));
                }
            }
        }
        tree->setItemDelegate(new SideBySideDelegate(tree));
        layout->addWidget(tree, 1);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        layout->addWidget(buttons);
        dialog.exec();
    });
}

void MainWindow::onGitInit()
{
    if (inRepository_) {
        return;
    }
    const QString dir = gitWorkingDirectory();
    if (dir.isEmpty()) {
        // Nothing to initialise: no project, no folder, no file. Say so
        // instead of running git in whatever directory the IDE was launched
        // from — that is how a repository ended up in the IDE's own install
        // folder while the window reported the init as successful.
        outputPanel_->showChannel(OutputPanel::ChannelGit);
        outputPanel_->appendGitOutput(
            tr("--- Nothing to initialise: open a folder or a project first ---"));
        return;
    }
    git_->setWorkingDirectory(dir);
    git_->run({QStringLiteral("init")}, QStringLiteral("git init"));
}

void MainWindow::showCloneDialog()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("cloneRepositoryDialog"));
    dialog.setWindowTitle(tr("Clone Repository"));
    auto* layout = new QVBoxLayout(&dialog);

    auto* form = new QFormLayout;
    auto* urlEdit = new QLineEdit(&dialog);
    urlEdit->setObjectName(QStringLiteral("cloneUrl"));
    urlEdit->setPlaceholderText(QStringLiteral("https://github.com/user/repo.git"));
    // A URL pasted from a browser is often a *page* URL; the ".git" guess is
    // what makes the common paste work rather than failing with git's own
    // "repository not found".
    form->addRow(tr("Repository URL"), urlEdit);

    auto* destinationEdit = new QLineEdit(&dialog);
    destinationEdit->setObjectName(QStringLiteral("cloneDestination"));
    auto* browse = new QPushButton(tr("Browse..."), &dialog);
    auto* destinationRow = new QWidget(&dialog);
    auto* destinationLayout = new QHBoxLayout(destinationRow);
    destinationLayout->setContentsMargins(0, 0, 0, 0);
    destinationLayout->addWidget(destinationEdit, 1);
    destinationLayout->addWidget(browse);
    form->addRow(tr("Destination"), destinationRow);

    auto* depthSpin = new QSpinBox(&dialog);
    depthSpin->setObjectName(QStringLiteral("cloneDepth"));
    depthSpin->setRange(0, 10000);
    depthSpin->setSpecialValueText(tr("Full history"));
    depthSpin->setValue(0);
    form->addRow(tr("Depth"), depthSpin);

    auto* singleBranch = new QCheckBox(tr("Only the default branch"), &dialog);
    singleBranch->setObjectName(QStringLiteral("cloneSingleBranch"));
    form->addRow(QString(), singleBranch);

    auto* submodules = new QCheckBox(tr("Initialise submodules"), &dialog);
    submodules->setObjectName(QStringLiteral("cloneSubmodules"));
    form->addRow(QString(), submodules);
    layout->addLayout(form);

    auto* okButton = new QPushButton(tr("Clone"), &dialog);
    okButton->setDefault(true);
    auto* cancelButton = new QPushButton(tr("Cancel"), &dialog);
    auto* buttons = new QDialogButtonBox(&dialog);
    buttons->addButton(okButton, QDialogButtonBox::AcceptRole);
    buttons->addButton(cancelButton, QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);

    connect(browse, &QPushButton::clicked, &dialog, [&] {
        const QString chosen = QFileDialog::getExistingDirectory(
            &dialog, tr("Where to clone into"));
        if (!chosen.isEmpty()) {
            destinationEdit->setProperty("userChosen", true);
            destinationEdit->setText(chosen);
        }
    });
    connect(urlEdit, &QLineEdit::textChanged, &dialog, [&](const QString& text) {
        // Propose "<parent>/<repo name>" as the destination, but never over a
        // directory the user picked themselves — rewriting a chosen path on
        // every keystroke is help that has to be undone.
        if (destinationEdit->property("userChosen").toBool()) {
            return;
        }
        QString name = text.trimmed();
        while (name.endsWith(QLatin1Char('/'))) {
            name.chop(1);
        }
        const qsizetype slash = name.lastIndexOf(QLatin1Char('/'));
        if (slash >= 0) {
            name = name.mid(slash + 1);
        }
        if (name.endsWith(QLatin1String(".git"))) {
            name.chop(4);
        }
        const QString parent = gitWorkingDirectory();
        destinationEdit->setText(name.isEmpty() || parent.isEmpty()
                                     ? QString()
                                     : QDir(parent).absoluteFilePath(name));
    });
    connect(destinationEdit, &QLineEdit::textEdited, &dialog, [&] {
        destinationEdit->setProperty("userChosen", true);
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(okButton, &QPushButton::clicked, &dialog, [&] {
        if (urlEdit->text().trimmed().isEmpty()) {
            urlEdit->setFocus();
            return;
        }
        dialog.accept();
    });

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const QString url = urlEdit->text().trimmed();
    const QString destination = destinationEdit->text().trimmed();
    if (git_ == nullptr) {
        return;
    }
    // Clone runs in the destination's *parent*, because git creates the
    // directory itself and refuses an existing non-empty one.
    const QFileInfo destinationInfo(destination);
    git_->setWorkingDirectory(destination.isEmpty()
                                  ? gitWorkingDirectory()
                                  : destinationInfo.absolutePath());
    if (destination.isEmpty()) {
        outputPanel_->showChannel(OutputPanel::ChannelGit);
        outputPanel_->appendGitOutput(
            tr("--- Choose a destination for the clone ---"));
        return;
    }
    outputPanel_->showChannel(OutputPanel::ChannelGit);
    outputPanel_->appendGitOutput(tr("--- git clone %1 ---").arg(url));
    git_->runForResult(
        LightCpp::Workbench::Git::Commands::clone(url, destination, depthSpin->value(),
                                                  singleBranch->isChecked(),
                                                  submodules->isChecked()),
        tr("git clone"),
        [this, destination](const QString& text, int exitCode) {
            if (exitCode != 0) {
                outputPanel_->appendGitOutput(text);
                statusBar()->showMessage(tr("Clone failed"), 4000);
                return;
            }
            // Opening the new working copy is the point of cloning from an
            // IDE; leaving the user to File ▸ Open afterwards would make the
            // successful case look like a no-op.
            openFolder(destination);
        });
}

void MainWindow::onMarkdownPreview()
{
    CodeEditor* editor = currentEditor();
    if (editor == nullptr) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(tr("No file is open to preview."));
        return;
    }
    const QString path = editor->filePath();
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QLatin1String("md") && suffix != QLatin1String("markdown")
        && suffix != QLatin1String("rst")) {
        outputPanel_->showChannel(OutputPanel::ChannelBuild);
        outputPanel_->appendBuildOutput(
            tr("%1 is not a Markdown or reStructuredText file.").arg(
                path.isEmpty() ? tr("The active buffer") : QFileInfo(path).fileName()));
        return;
    }
    // Render the buffer, not the file on disk: the user wants to see what
    // they just typed, and an unsaved preview is the whole point of a
    // side-by-side Markdown editor.
    const QString text = editor->toPlainText();
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    MarkdownPreviewDialog dialog(path, text, dark, this);
    dialog.exec();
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
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
        return;
    }
    lsp_->changeDocument(lintPath, ed->toPlainText());
    // The buffer just changed on the server side — refresh the outline in
    // the same round trip (cheap; clangd reuses the parsed AST).
    requestOutline();
    if (classBrowserDock_ != nullptr && classBrowserDock_->isVisible()
        && currentEditor() == ed) {
        requestClassBrowser(lintPath);
    }
}

void MainWindow::scheduleLint(CodeEditor* editor)
{
    pendingLintEditor_ = editor;
    lintDebounceTimer_->start();
}

bool MainWindow::isCppLikeFile(const QString& path)
{
    const QString suf = QFileInfo(path).suffix().toLower();
    return suf == "c" || suf == "cpp" || suf == "cc" || suf == "cxx"
           || suf == "h" || suf == "hpp" || suf == "hh" || suf == "hxx"
           || suf == "inl" || suf == "ipp";
}

QString MainWindow::languageIdForFile(const QString& path)
{
    const QString suf = QFileInfo(path).suffix().toLower();
    if (suf == "c") return QStringLiteral("c");
    if (suf == "h") return QStringLiteral("c");  // ambiguous; clangd detects
    return QStringLiteral("cpp");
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
    // The binary always sits next to its source, so Run looks exactly where
    // the last build wrote without having to remember anything.
#ifdef Q_OS_WIN
    const QString executableSuffix = QStringLiteral(".exe");
#else
    const QString executableSuffix;
#endif
    target.exePath = QDir(QFileInfo(target.srcPath).absolutePath())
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
    const bool terminalRunning = ptySessionRunning()
        || (terminalRunner_ != nullptr
            && terminalRunner_->state() != QProcess::NotRunning);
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
        if (ptySessionRunning()) {
            // A pty session ends the way a closed window does: SIGHUP to the
            // session, which is what lets a program with a trap clean up.
            closeTerminalSession();
        } else if (terminalRunner_ != nullptr) {
            terminalRunner_->kill();
        }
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
            outputPanel_->setProgramInputEnabled(false);
            updateRunActionStates();
        });
    }
    return runner_;
}

TerminalWidget* MainWindow::ensureTerminalWidget(const QString& title)
{
    if (terminalWidget_ != nullptr) {
        return terminalWidget_;
    }
    terminalWidget_ = new TerminalWidget(title, outputPanel_);
    terminalWidget_->setObjectName(QStringLiteral("terminalScreen"));
    // Keys leave the grid already encoded for a terminal (CR for Enter,
    // CSI sequences for the arrows, ^C for Ctrl+C). Writing those bytes
    // verbatim is what lets the shell's own line editor — and a
    // full-screen program like vim — behave the way they do in a real
    // terminal: on Windows QProcess pipes binary through a CRT stream, so
    // CR must be in the byte stream rather than relying on a newline
    // translation that is not there.
    connect(terminalWidget_, &TerminalWidget::bytesTyped, this,
            [this](const QByteArray& bytes) {
                if (bytes.isEmpty()) {
                    return;
                }
                // A pty session receives the keys as the bytes a keyboard
                // would send: that is what lets the shell's own line editor
                // and a full-screen program like vim react to them.
                if (ptySessionRunning()) {
                    ptySession_->write(bytes);
                    return;
                }
                if (terminalRunner_ == nullptr
                    || terminalRunner_->state() == QProcess::NotRunning
                    || bytes.isEmpty()) {
                    return;
                }
                terminalRunner_->write(bytes);
            });
    connect(terminalWidget_, &TerminalWidget::commandEntered, this,
            [this](const QString& text) {
                const QString trimmed = text.trimmed();
                if (trimmed.isEmpty()) {
                    return;
                }
                // Consecutive repeats collapse: pressing Up in a shell that
                // already remembers the line should not double the entry.
                if (terminalHistory_.isEmpty() || terminalHistory_.last() != trimmed) {
                    terminalHistory_.append(trimmed);
                    while (terminalHistory_.size() > 200) {
                        terminalHistory_.removeFirst();
                    }
                }
                terminalHistoryCursor_ = -1;
            });
    connect(terminalWidget_, &TerminalWidget::gridResized, this,
            [this](int columns, int rows) {
                if (!ptySessionRunning()) {
                    return;
                }
                // Both calls are cheap; the ioctl is what makes the kernel
                // raise SIGWINCH, so the child does not have to poll.
                ptySession_->resize(columns, rows);
            });
    connect(terminalWidget_, &TerminalWidget::titleChanged, this,
            [this](const QString& newTitle) {
                if (terminalChannel_ < 0 || newTitle.isEmpty()) {
                    return;
                }
                // The drop-down entry follows the shell the way a tab in a
                // terminal emulator follows `vim`: that title is the only
                // thing that says what the session is *doing*.
                outputPanel_->setChannelTitle(terminalChannel_, newTitle);
            });
    outputPanel_->setTerminalScreen(terminalWidget_);
    return terminalWidget_;
}

void MainWindow::feedTerminalGrid(const QString& text)
{
    if (terminalWidget_ == nullptr) {
        // No grid means no session ever opened one; the transcript is then
        // the honest destination rather than a dropped byte.
        outputPanel_->appendTerminalOutput(text);
        return;
    }
    terminalWidget_->feed(text.toUtf8());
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
                feedTerminalGrid(text);
            }
        });
        connect(terminalRunner_, &QProcess::started, this, [this] {
            outputPanel_->setTerminalInputEnabled(true);
        });
        connect(terminalRunner_, &QProcess::errorOccurred, this,
                [this](QProcess::ProcessError e) {
            if (terminalRunner_ == nullptr) return;
            if (e == QProcess::FailedToStart) {
                if (terminalWidget_ != nullptr) {
                    terminalWidget_->setExitedWithError(
                        tr("Failed to start the terminal"));
                }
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
                feedTerminalGrid(tail);
            }
            // The grid says "exited" in its own status strip, where the
            // user is looking; the transcript keeps the banner because a
            // transcript is what it is for.
            if (terminalWidget_ != nullptr) {
                terminalWidget_->setExited(status == QProcess::NormalExit ? code : -1);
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
                              const QStringList& arguments)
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
        startWithConsolePauser(exePath, workDir, arguments);
        return;
    }
    if (programOutputMode_ != QLatin1String("program")) {
        startInTerminal(exePath, workDir, arguments);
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
    // Which process heads the tree differs between the two sessions: the pty
    // shell is a QProcess-free child of the IDE, the pipe shell is not. The
    // tree walk is the same once the root is known, and the root is the one
    // that answers "what did that shell start".
    unsigned long root = 0;
    if (ptySessionRunning()) {
        root = static_cast<unsigned long>(ptySession_->processId());
    } else if (terminalRunner_ != nullptr) {
        root = static_cast<unsigned long>(terminalRunner_->processId());
    }
    if (root == 0) {
        return;
    }
    const QStringList stayed = LightCpp::App::stopProcessTree(
        LightCpp::App::snapshotProcesses(), root);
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
                                        const QStringList& arguments)
{
    outputPanel_->showChannel(OutputPanel::ChannelProgram);
#ifndef Q_OS_WIN
    Q_UNUSED(exePath);
    Q_UNUSED(workDir);
    Q_UNUSED(arguments);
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

bool MainWindow::ptySessionRunning() const
{
    return ptySession_ != nullptr && ptySession_->isRunning();
}

void MainWindow::closeTerminalSession()
{
    if (ptySession_ == nullptr) {
        return;
    }
    // Handlers first: the session calls them from a queued relay, and the
    // grid they write into must not be reached after this returns.
    ptySession_->setDataHandler({});
    ptySession_->setFinishHandler({});
    ptySession_->setFailureHandler({});
    // The destructor stops the child and joins the reader; there is nothing
    // left to do by hand.
    ptySession_.reset();
    ptyPending_.clear();
}

bool MainWindow::startTerminalSession(const QString& program,
                                      const QStringList& arguments,
                                      const QString& workDir,
                                      const QProcessEnvironment& env)
{
    using LightCpp::Workbench::Terminal::PtyCommand;
    using LightCpp::Workbench::Terminal::PtyProcess;

    if (!PtyProcess::isSupported()) {
        return false;
    }
    closeTerminalSession();

    PtyCommand command;
    command.program = program;
    command.arguments = arguments;
    command.workingDirectory = workDir;
    // The environment the rest of the IDE just built (the toolchain's bin
    // directory on PATH, first) is the one the user's program must see.
    if (!env.isEmpty()) {
        command.environment.clear();
        const QStringList names = env.keys();
        for (const QString& name : names) {
            command.environment.append(name + QLatin1Char('=') + env.value(name));
        }
    }

    const QSize cells = terminalWidget_ != nullptr ? terminalWidget_->gridSize()
                                                   : QSize(80, 24);
    auto session = std::make_unique<PtyProcess>();
    PtyProcess* raw = session.get();

    raw->setDataHandler([this](const QByteArray& chunk) {
        // Decode across chunk boundaries: an escape sequence or a multi-byte
        // character can be split by the pty, and decoding each half on its own
        // prints a replacement glyph where the program expected a cursor move.
        ptyPending_ += chunk;
        const QString text = terminalStreamDecoder_.decode(ptyPending_);
        ptyPending_.clear();
        if (!text.isEmpty()) {
            feedTerminalGrid(text);
        }
    });
    raw->setFinishHandler([this](int code) {
        const QString tail = terminalStreamDecoder_.flush();
        if (!tail.isEmpty()) {
            feedTerminalGrid(tail);
        }
        if (terminalWidget_ != nullptr) {
            terminalWidget_->setExited(code);
        }
        outputPanel_->appendTerminalOutput(
            code < 0 ? tr("\n--- Terminal ended on signal %1 ---\n").arg(-code)
                     : tr("\n--- Terminal exited with code %1 ---\n").arg(code));
        outputPanel_->setTerminalInputEnabled(false);
        updateRunActionStates();
    });
    raw->setFailureHandler([this](const QString& reason) {
        if (terminalWidget_ != nullptr) {
            terminalWidget_->setExitedWithError(reason);
        }
        outputPanel_->appendTerminalOutput(reason + QLatin1Char('\n'));
        outputPanel_->setTerminalInputEnabled(false);
        updateRunActionStates();
    });

    if (!raw->start(command, cells.width(), cells.height())) {
        outputPanel_->appendTerminalOutput(raw->lastError() + QLatin1Char('\n'));
        return false;
    }
    ptySession_ = std::move(session);
    ptyPending_.clear();
    outputPanel_->setTerminalInputEnabled(true);
    return true;
}

void MainWindow::startInTerminal(const QString& exePath, const QString& workDir,
                                 const QStringList& arguments)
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

    const QString terminalLabel =
        runTerminalName_.isEmpty() ? program : runTerminalName_;
    if (runTerminalEmbedded_) {
        // Embedded, Windows Terminal style: every session opens its own
        // channel in the output drop-down, named after the selected
        // terminal. The shell's bytes land there raw — no decoding probes,
        // no line reassembly — so an unfinished prompt such as "D:\>" shows
        // up exactly the way a real console prints it, including the one
        // after the program exits.
        const bool shellUp = ptySessionRunning()
            || (terminalRunner_ != nullptr
                && terminalRunner_->state() != QProcess::NotRunning);
        // Only a live *program* blocks a run: the shell (cmd /k, pwsh …)
        // intentionally outlives the program, and typing the program path
        // again into the same session is the natural rerun.
        if (shellUp && terminalProgramRunning_) {
            outputPanel_->appendTerminalOutput(
                tr("A program is already running in the terminal.\n"));
            return;
        }
        const bool reopen = !shellUp && !ptySessionRunning();
        ensureTerminalWidget(terminalLabel);
        if (reopen) {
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
        // On a host with a pty there is only one honest way to run a shell:
        // in a pty, so the program it starts sees isatty() true, gets
        // SIGWINCH when the grid is resized, and stops on Ctrl+C because the
        // terminal delivers a signal rather than a byte into a buffer.
        if (LightCpp::Workbench::Terminal::PtyProcess::isSupported()
            && (ptySessionRunning() || !shellUp)) {
            if (!ptySessionRunning()) {
                if (!startTerminalSession(program, args, workDir, env)) {
                    // The pty could not be opened; the pipe is still a
                    // terminal the user can type into, so fall through to it
                    // rather than leaving the channel dead.
                    outputPanel_->appendTerminalOutput(
                        tr("--- Falling back to a pipe session ---\n"));
                } else {
                    outputPanel_->appendTerminalOutput(
                        tr("--- Running in %1: %2 ---\n")
                            .arg(terminalLabel, QFileInfo(exePath).absoluteFilePath()));
                    startTerminalProgramWatch(exePath);
                    ptySession_->write(firstInput.toLocal8Bit() + QByteArray("\r\n"));
                    updateRunActionStates();
                    return;
                }
            } else {
                outputPanel_->appendTerminalOutput(
                    tr("--- Running in %1: %2 ---\n")
                        .arg(terminalLabel, QFileInfo(exePath).absoluteFilePath()));
                startTerminalProgramWatch(exePath);
                ptySession_->write(firstInput.toLocal8Bit() + QByteArray("\r\n"));
                updateRunActionStates();
                return;
            }
        }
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
    if (actDebugStop_)  actDebugStop_->setEnabled(debugging);
    if (actDebugContinue_) actDebugContinue_->setEnabled(debugging);
    if (actDebugStepOver_) actDebugStepOver_->setEnabled(debugging);
    if (actDebugStepInto_) actDebugStepInto_->setEnabled(debugging);
    if (actDebugStepOut_)  actDebugStepOut_->setEnabled(debugging);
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
    const QString key = path + QLatin1Char(':') + QString::number(line);
    if (breakpointKeys_.contains(key)) {
        breakpointKeys_.remove(key);
        // The model is what the panel shows and what the next session replays;
        // the controller is the live session. Both are updated, in that order.
        if (const auto* existing = breakpoints_.findLine(path, line)) {
            breakpoints_.remove(existing->id);
        }
        if (debugger_ != nullptr) {
            debugger_->removeBreakpoint({path, line});
        }
    } else {
        breakpointKeys_.insert(key);
        if (breakpoints_.findLine(path, line) == nullptr) {
            LightCpp::App::Debug::Breakpoint bp;
            bp.kind = LightCpp::App::Debug::BreakpointKind::Line;
            bp.file = path;
            bp.line = line;
            breakpoints_.add(bp);
        }
        if (debugger_ != nullptr) {
            debugger_->addBreakpoint({path, line});
        }
    }
    syncBreakpointMarkers();
    if (debugPanel_ != nullptr) {
        debugPanel_->refreshBreakpoints();
    }
}

void MainWindow::syncBreakpointMarkers()
{
    for (int i = 0; i < tabWidget_->count(); ++i) {
        auto* ed = qobject_cast<CodeEditor*>(tabWidget_->widget(i));
        if (ed == nullptr) {
            continue;
        }
        const QString path = QDir::fromNativeSeparators(ed->lintPath());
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
    const QString exe = lastProjectExe_.isEmpty() ? lastBuildExe_
                                                  : lastProjectExe_;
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
               "GDB/LLDB (or the Windows SDK cdb debugger for MSVC kits)."));
        outputPanel_->showChannel(OutputPanel::ChannelDebug);
        return;
    }
    debugger_->setDebuggerPath(debugger);

    // The model is the session's breakpoint list: it carries the eight kinds,
    // the conditions and the ignore counts that the controller's own
    // file:line list cannot express. Fall back to the gutter keys only when
    // the model is empty, which is the state of a session started before any
    // model entry existed.
    QList<LightCpp::App::DebugBreakpoint> breakpoints;
    if (!breakpoints_.isEmpty()) {
        for (const LightCpp::App::Debug::Breakpoint& bp : breakpoints_.enabledItems()) {
            if (bp.kind == LightCpp::App::Debug::BreakpointKind::Line && !bp.file.isEmpty()) {
                breakpoints.append({bp.file, bp.line});
            }
        }
    } else {
        breakpoints.reserve(breakpointKeys_.size());
        for (const QString& key : std::as_const(breakpointKeys_)) {
            const qsizetype sep = key.lastIndexOf(QLatin1Char(':'));
            if (sep > 0) {
                breakpoints.append({key.left(sep), key.mid(sep + 1).toInt()});
            }
        }
    }
    debugger_->start(exe, QFileInfo(exe).absolutePath(), breakpoints);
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
    if (debugPanel_ != nullptr) {
        debugPanel_->sessionEnded();
    }
    updateRunActionStates();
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
    if (debugPanel_ != nullptr) {
        debugPanel_->sessionStoppedAt(file, line);
    }
    // Pause/step states re-enable the stepping actions implicitly — they are
    // enabled for the whole session and the debugger itself ignores stepping
    // while the target runs.
}

QString MainWindow::resolveDebuggerPath() const
{
    // 1) The active kit's debugger field.
    if (const auto kit = activeKit(); kit.has_value()
        && !kit->debugger.isEmpty()) {
        const QFileInfo debuggerInfo(kit->debugger);
        if (debuggerInfo.isFile() && debuggerInfo.isExecutable()) {
            return debuggerInfo.absoluteFilePath();
        }
    }
    // 2) The active kit's compiler directory (MSYS2: gdb.exe lives next to
    // g++.exe).
    if (const auto kit = activeKit(); kit.has_value()
        && !kit->cppCompiler.isEmpty()) {
        const QString bin = QFileInfo(kit->cppCompiler).absolutePath();
        for (const QString& name : {QStringLiteral("gdb"),
                                    QStringLiteral("gdb.exe"),
                                    QStringLiteral("lldb"),
                                    QStringLiteral("lldb.exe")}) {
            const QString candidate = QDir(bin).filePath(name);
            const QFileInfo candidateInfo(candidate);
            if (candidateInfo.isFile() && candidateInfo.isExecutable()) {
                return candidateInfo.absoluteFilePath();
            }
        }
    }
    // 2b) The debugger plugins publish which executables they know and in
    // which order. Consult them with the kit's own bin directory first, so a
    // toolchain-matched gdb still wins; resolveDebugger() falls back to PATH.
    // cdb is never chosen for a non-MSVC kit (it cannot read those symbols)
    // and an MSVC kit only accepts cdb.
    if (pluginManager_ != nullptr) {
        const bool msvcKit = activeKitIsMsvc();
        QStringList searchDirectories;
        if (const auto kit = activeKit(); kit.has_value()
            && !kit->cppCompiler.isEmpty()) {
            searchDirectories << QFileInfo(kit->cppCompiler).absolutePath();
        }
        searchDirectories << QCoreApplication::applicationDirPath();
        for (const LightCpp::Plugin::DebuggerProfile& profile :
             pluginManager_->debuggerProfiles()) {
            const bool isCdb =
                profile.id.compare(QStringLiteral("cdb"),
                                   Qt::CaseInsensitive) == 0;
            if (isCdb != msvcKit) {
                continue;
            }
            const QString resolved =
                pluginManager_->resolveDebugger(profile.id, searchDirectories);
            if (!resolved.isEmpty()) {
                return resolved;
            }
        }
    }
#ifdef Q_OS_WIN
    // 3) MSVC kits: the Windows SDK debuggers (cdb.exe), read from the same
    // KitsRoot10 registry value the MSVC toolchain detection uses.
    QSettings kitsRoot(
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots"),
        QSettings::NativeFormat);
    const QString kitsDir = kitsRoot.value(QStringLiteral("KitsRoot10")).toString();
    if (!kitsDir.isEmpty()) {
        const QString candidate =
            QDir(kitsDir).filePath(QStringLiteral("Debuggers/x64/cdb.exe"));
        const QFileInfo candidateInfo(candidate);
        if (candidateInfo.isFile() && candidateInfo.isExecutable()) {
            return candidateInfo.absoluteFilePath();
        }
    }
#endif
    if (activeKitIsMsvc()) {
        return {};  // never launch an unrelated GDB/LLDB against an MSVC kit
    }
    // GDB and LLDB may be installed independently of the compiler directory
    // (especially on macOS, where LLDB ships with the developer tools).
    for (const QString& name : {QStringLiteral("gdb"),
                                QStringLiteral("gdb.exe"),
                                QStringLiteral("lldb"),
                                QStringLiteral("lldb.exe")}) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return QString();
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
    outputPanel_->appendBuildOutput(
        toolchain.isValid()
            ? tr("MSVC toolchain: %1").arg(toolchain.label)
            : tr("No MSVC toolchain: %1").arg(toolchain.problem));

    // clangd needs the MSVC headers to parse against; when the server is
    // already up, applyToolchainHeaders() restarts it, which is exactly the
    // path a late-arriving toolchain needs.
    applyToolchainHeaders();
}

void MainWindow::applyToolchainHeaders()
{
    // Only MSVC needs saying: clangd's own defaults already are the MSYS2 GCC
    // headers, which is what both MinGW toolchains compile against.
    LightCpp::App::ToolchainHeaders headers;
    if (activeKitIsMsvc() && msvcToolchain_.isValid()) {
        headers = LightCpp::App::Msvc::clangdHeaders(msvcToolchain_);
    }
    if (headers == lsp_->toolchainHeaders()) {
        return;  // GCC and Clang both mean "leave clangd alone"
    }
    lsp_->setToolchainHeaders(headers);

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

    // clangd reads its include paths once, when it starts, so a server that is
    // already up keeps answering from the old ones until it is restarted.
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

void MainWindow::refreshLanguageServerLaunch()
{
    if (lsp_ == nullptr) {
        return;
    }
    CodeEditor* editor = currentEditor();
    const QString filePath = editor != nullptr ? editor->lintPath() : QString();
    // A probe name lets the provider's pattern matching answer even when the
    // window has no editor open (a menu-triggered start).
    const QString probePath =
        filePath.isEmpty() ? QStringLiteral("x.cpp") : filePath;

    LightCpp::Plugin::LanguageServerProvider* provider = nullptr;
    if (pluginManager_ != nullptr
        && completionBackend_ != QStringLiteral("libclang")) {
        provider =
            pluginManager_->languageServerFor(probePath, completionBackend_);
    }
    if (provider == nullptr) {
        // No plugin claims the file: keep the host's built-in command line.
        lsp_->setLaunch({});
        return;
    }

    LightCpp::Plugin::LanguageServerContext context;
    context.rootPath = projectRootDirectory();
    if (context.rootPath.isEmpty()) {
        context.rootPath = QDir::currentPath();
    }
    context.filePath = filePath;
    // The host resolves the executable it would have used for this engine;
    // the plugin may still prefer its own when this is empty.
    context.toolPath = resolveCompletionServerPath(provider->id());
    context.projectDatabaseDirectory =
        LightCpp::App::CompileDatabase::findProjectDirectory(context.rootPath);
    const LightCpp::App::ToolchainHeaders headers = lsp_->toolchainHeaders();
    if (!headers.target.isEmpty()) {
        context.toolchainArguments << QStringLiteral("-target") << headers.target;
    }
    for (const QString& include : headers.includeDirs) {
        context.toolchainArguments << QStringLiteral("-isystem") << include;
    }
    context.toolchainArguments.append(headers.extraFlags);
    context.scratchDirectory =
        QDir(QDir::tempPath())
            .filePath(QStringLiteral("lightcpp-lsp/%1").arg(provider->id()));

    LightCpp::Plugin::LanguageServerLaunch launch = provider->launch(context);
    // The named engine can be loaded while its executable is missing (ccls is
    // optional). Asking without a preference returns an available engine, so
    // the fallback is a real substitution rather than the same plugin again.
    if (!launch.isValid()
        && provider->id().compare(completionBackend_, Qt::CaseInsensitive) == 0) {
        if (LightCpp::Plugin::LanguageServerProvider* fallback =
                pluginManager_->languageServerFor(probePath, QString());
            fallback != nullptr && fallback != provider) {
            LightCpp::Plugin::LanguageServerLaunch candidate =
                fallback->launch(context);
            if (candidate.isValid()) {
                launch = candidate;
            }
        }
    }
    for (const QString& note : launch.notes) {
        appendLanguageServerLog(note);
    }
    lsp_->setLaunch(launch);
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
    if (lintPath.isEmpty() || !isCppLikeFile(lintPath)) {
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
    if (!lsp_->isStarting()) {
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
            && !lsp_->isRunning() && !lsp_->isStarting()) {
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
        // again.
        if (!lsp_->isStarting()) {
            lsp_->start();
        }
        if (lsp_->isRunning()) {
            requestLspCompletion(editor);
            return;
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

QString MainWindow::resolveCompletionServerPath(const QString& backend) const
{
    // clangd keeps its existing resolution: whatever defaults.clangdPath
    // names (or the built-in fallback the settings store computes).
    const QString clangdPath = settings_->clangdPath();
    if (backend != QStringLiteral("ccls")) {
        return clangdPath;
    }
    const QStringList executableNames = {
        QStringLiteral("ccls"), QStringLiteral("ccls.exe")
    };
    QStringList candidates;
    // ccls usually sits in the same toolchain directory as clangd.
    if (!clangdPath.isEmpty()) {
        const QString bin = QFileInfo(clangdPath).absolutePath();
        for (const QString& name : executableNames) {
            candidates << QDir(bin).filePath(name);
        }
    }
    for (const QString& name : executableNames) {
        candidates << QDir(QCoreApplication::applicationDirPath()).filePath(name);
        const QString onPath = QStandardPaths::findExecutable(name);
        if (!onPath.isEmpty()) {
            return onPath;
        }
    }
    for (const QString& candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.isFile() && info.isExecutable()) {
            return info.absoluteFilePath();
        }
    }
    return QStringLiteral("ccls");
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

void MainWindow::applyPreferences()
{
    const LightCpp::Settings::Preferences prefs = settings_->preferences();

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
    QFont outputFont;
    if (prefs.outputFont.isValid()) {
        outputFont = QFont(prefs.outputFont.family);
        outputFont.setPointSizeF(prefs.outputFont.size);
    }
    outputPanel_->setOutputFont(outputFont);
    if (terminalWidget_ != nullptr && !outputFont.family().isEmpty()) {
        // The grid and the log must share a font: a terminal rendered in a
        // proportional face stops lining up after the first wide character.
        terminalWidget_->setTerminalFont(outputFont);
    }

    // --- files ----------------------------------------------------------
    const auto parsedEncoding =
        LightCpp::Text::fromName(prefs.defaultEncoding.toUtf8());
    defaultEncodingName_ = parsedEncoding.has_value()
        ? QString::fromLatin1(LightCpp::Text::toName(*parsedEncoding))
        : QStringLiteral("UTF-8");
    lineEndingForSaving_ = settings_->lineEndingForSaving();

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
    // Hover is documentation, not navigation — but it is the same clangd
    // process, so it goes dark when diagnostics do (the preference group
    // that governs what the server is asked for at all).
    clangdHoverEnabled_ = prefs.clangd.diagnostics;
    // A kit's own clangdFallbackStyle wins over the global preference.
    QString clangdStyle = prefs.clangd.fallbackStyle;
    if (const auto kit = activeKit();
        kit.has_value() && !kit->clangdFallbackStyle.isEmpty()) {
        clangdStyle = kit->clangdFallbackStyle;
    }
    lsp_->setFallbackStyle(clangdStyle);
    lsp_->setServerPath(settings_->clangdPath());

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
        const QString serverPath = resolveCompletionServerPath(completionBackend_);
        // Compare BEFORE overwriting: the running process is still the old
        // server, and that difference is what says a restart is needed.
        const bool serverChanged = lsp_->serverPath() != serverPath;
        if (serverChanged) {
            lsp_->setServerPath(serverPath);
        }
        // The engine plugin decides the command line (clangd flags, ccls'
        // --init JSON, initializationOptions). The host only supplies the
        // context; clearing the override falls back to the built-in line.
        const LightCpp::Plugin::LanguageServerLaunch previousLaunch = lsp_->launch();
        refreshLanguageServerLaunch();
        const LightCpp::Plugin::LanguageServerLaunch currentLaunch = lsp_->launch();
        const bool launchChanged = previousLaunch.program != currentLaunch.program
                                   || previousLaunch.arguments != currentLaunch.arguments
                                   || previousLaunch.initializationOptions
                                          != currentLaunch.initializationOptions;
        const bool needsRestart = serverChanged || launchChanged;
        // A language-server backend is useless while the process is down —
        // most visibly when coming back from libclang with syntax check off,
        // which left completion silently answering nothing. Bring it up (and
        // restart it, so the switch takes effect at once when it is already
        // running the previous server).
        if (actSyntaxCheck_ != nullptr && actSyntaxCheck_->isChecked()) {
            if (lsp_->isRunning() && needsRestart) {
                lsp_->stop();
            }
            if (!lsp_->isRunning()) {
                lsp_->start();
            }
        }
        if (serverChanged) {
            appendServerProcessLog(
                tr("Language server: %1")
                    .arg(QDir::toNativeSeparators(serverPath)));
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
    actFormat_->setEnabled(clangFormatEnabled_);
    actFormatFolder_->setEnabled(clangFormatEnabled_);
    actFormatProject_->setEnabled(clangFormatEnabled_);
    if (formatter_ != nullptr) {
        formatter_->setToolPath(settings_->clangFormatPath());
        formatter_->setFallbackStyle(clangFormatFallbackStyle_);
    }
    if (batchFormatter_ != nullptr) {
        batchFormatter_->setToolPath(settings_->clangFormatPath());
        batchFormatter_->setFallbackStyle(clangFormatFallbackStyle_);
    }

    // --- tool paths --------------------------------------------------------
    git_->setToolPath(resolvedGitPath());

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

void MainWindow::onReloadSettings()
{
    settings_->reload();
    applyPreferences();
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
    LightCpp::App::SettingsDialog dialog(this);
    // The dialog is built here, long after any plugin loaded. Apply the text
    // maps now, before exec(), so a language pack can translate it.
    applyPluginWidgetTexts(&dialog);
    dialog.setBaseDirectory(
        LightCpp::Settings::SettingsStore::baseConfigDirectory());
    const QString overlay = overlayConfigDirectory();
    if (!overlay.isEmpty()) {
        dialog.setOverlayDirectory(overlay);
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
