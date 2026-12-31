#pragma once

#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Settings/SettingsTypes.hpp"

#include <QDialog>
#include <QHash>
#include <QJsonObject>
#include <QPair>
#include <QString>
#include <QStringList>

#include <atomic>
#include <functional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QEvent;
class QFontComboBox;
class QGroupBox;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QThread;

namespace LightCpp::Plugin {
class SettingsPageProvider;
}

namespace LightCpp::App {

class PluginSettingsPage;

/// Modal editor for the IDE's configuration documents.
///
/// The four document kinds the settings system understands are edited on
/// four pages: defaults, the toolchain registries, the kits and the
/// preferences. The dialog reads and writes one *layer* at a time — the
/// base layer (<exe dir>/config) or the open project's own config/
/// overlay — using the same four standard file names the starter writer
/// produces (toolchains.json, kits.json, defaults.json, preferences.json).
/// Other files in the directory are neither read nor touched, so the dialog
/// can never destroy configuration it does not understand.
///
/// Round-tripping goes through SettingsJson's typed (de)serialisation: a
/// document is parsed into the structs, the structs fill the widgets, and
/// saving converts the widgets back through toJson(). That means unknown
/// JSON keys inside the four standard files are dropped on save — the same
/// trade-off the default-config writer already makes.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    /// Which config layer the dialog edits. The base layer lives next to
    /// the executable; the overlay is the open project's config/ directory.
    enum class Scope { Base, Overlay };

    explicit SettingsDialog(QWidget* parent = nullptr);
    ~SettingsDialog() override;  // stops a running folder scan

    /// Required before exec(): the base layer directory (…/config). Resets
    /// anything loaded for the base layer and re-reads it from the new
    /// directory.
    void setBaseDirectory(const QString& dir);

    /// Optional: the project overlay directory (…/config). Passing an empty
    /// string (or never calling this) hides the overlay scope entirely.
    void setOverlayDirectory(const QString& dir);

    /// Open the dialog editing `scope` (default: the base layer).
    void setInitialScope(Scope scope);

    /// Select the page whose navigation title matches `title` (case
    /// insensitive); no-op when no page matches or `title` is empty.
    void selectPageByTitle(const QString& title);

    /// Append plugin-contributed pages after the built-in three. Each
    /// provider builds its own widget; its applySettings() runs with the
    /// dialog's OK / Apply, before the settings are re-read.
    void setPluginPageProviders(
        const QList<LightCpp::Plugin::SettingsPageProvider*>& providers);

    /// The file types a new Untitled buffer can start as. The host builds
    /// this from the loaded language plugins; "plaintext" is always first.
    void setFileTypeChoices(const QList<QPair<QString, QString>>& choices);

    /// Append declarative pages offered by plugins that do not link Qt
    /// Widgets (the ToolchainProvider's settingsSchema()). Values are read
    /// from and written to <base>/plugins/<pluginId>/<fileName>, and the
    /// tool-role fields are copied into the default kit on save so a
    /// compiler path chosen here is what the next build uses.
    void setPluginSettingsSchemas(
        const QList<LightCpp::Plugin::PluginSettingsSchema>& schemas);

    /// Where a plugin page's "Download..." button sends its URL. The handler
    /// must confirm with the user and own the download; empty hides nothing,
    /// it just makes the button a no-op in hosts without downloads.
    void setDownloadHandler(
        std::function<void(const QString& url,
                           const QString& suggestedFileName)> handler);

    /// Write `scope`'s working state to its four standard files, creating
    /// the directory when needed. Returns false and fills `errorMessage`
    /// when the directory is unknown or a file could not be written.
    bool saveScope(Scope scope, QString* errorMessage = nullptr);

    void accept() override;
    void reject() override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    /// Emitted after Apply wrote the config files. Apply does not close the
    /// dialog, so without this the main window would never re-read and
    /// re-apply them — the changes would land on disk but stay inert until
    /// the next OK or restart.
    void settingsApplied();

private:
    /// Working state of one layer. `loaded` is set once the layer has been
    /// read from disk (lazily, on first switch); `modified` marks layers
    /// with edits that have not been written yet.
    struct ScopeState {
        LightCpp::Settings::GlobalDefaults defaults;
        QList<LightCpp::Settings::Toolchain> toolchains;
        LightCpp::Settings::Preferences preferences;
        QList<LightCpp::Settings::Kit> kits;
        bool loaded = false;
        bool modified = false;
        /// `defaults` / `preferences` exactly as this layer's own documents
        /// had them when they were read. Saving compares against this, so a
        /// field the user never touched is left out of the file instead of
        /// being written as its struct default — which would override the
        /// layer below it (R2-05: a project layer must not blank the global
        /// settings it does not mention).
        QJsonObject loadedDefaults;
        QJsonObject loadedPreferences;
    };

    /// RAII over loading_: while >0, programmatic widget updates do not
    /// mark the layer dirty and selection handlers skip their commits.
    struct LoadGuard;

    // --- page builders ------------------------------------------------------
    QWidget* buildGeneralPage();
    QWidget* buildGeneralOptionsSection(QWidget* parent);
    QWidget* buildDefaultsSection(QWidget* parent);
    QWidget* buildPreferencesSection(QWidget* parent);
    QWidget* buildToolchainsPage();
    QWidget* buildKitsPage();
    /// The per-backend debugger page (launch arguments, symbol paths,
    /// environment, pretty printing).
    QWidget* buildDebuggerPage();
    /// The Build page: compiler options, parallelism, the compiler launcher
    /// (ccache/sccache), the cross toolchain and the build log.
    QWidget* buildBuildPage();
    /// Wrap a page in a frameless, resizable scroll area.
    QWidget* wrapInScroll(QWidget* page);
    /// The scope combo changed: offer to save the layer being left, then
    /// load the target layer into the widgets.
    void handleScopeChanged(int index);

    // --- widget factories (wire markDirty) ----------------------------------
    QLineEdit* makeLine(const QString& objectName);
    QPlainTextEdit* makeTextEdit(const QString& objectName, int fixedHeight);
    QComboBox* makeCombo(const QString& objectName, bool editable);
    QCheckBox* makeCheck(const QString& objectName, const QString& text);
    /// Ignore wheel events on closed combo boxes in this dialog so scrolling
    /// a form never edits a setting by accident.
    void installWheelGuard(QWidget* root);

    // --- state <-> ui -------------------------------------------------------
    ScopeState& state(Scope scope) { return states_[static_cast<int>(scope)]; }
    [[nodiscard]] const ScopeState& state(Scope scope) const
    {
        return states_[static_cast<int>(scope)];
    }
    QList<LightCpp::Settings::Kit>& kits() { return state(currentScope_).kits; }
    [[nodiscard]] const QString& directoryFor(Scope scope) const;
    void loadScopeStateFromDisk(Scope scope);
    void loadScopeToUi(Scope scope);
    void commitUiToState();

    void loadDefaultsPage(const LightCpp::Settings::GlobalDefaults& defaults);
    void commitDefaultsPage(LightCpp::Settings::GlobalDefaults* defaults);
    void loadToolchainsPage(const QList<LightCpp::Settings::Toolchain>& toolchains);
    void commitToolchainsPage(QList<LightCpp::Settings::Toolchain>* toolchains);
    void loadPreferencesPage(const LightCpp::Settings::Preferences& prefs);
    void commitPreferencesPage(LightCpp::Settings::Preferences* prefs);
    /// Fill/read the Debugger page's widgets for `debuggerBackendId_`. The
    /// page edits one backend at a time; the block being left is committed on
    /// every switch, so values do not bleed between backends.
    void loadDebuggerPage(const LightCpp::Settings::DebuggerService& service);
    void commitDebuggerPage(LightCpp::Settings::DebuggerService* service);
    /// Explain what the selected backend will actually do (cdb has no
    /// pretty-printer) under the fields.
    void updateDebuggerHints();
    /// Fill/read the Build page's widgets.
    void loadBuildPage(const LightCpp::Settings::BuildService& build);
    void commitBuildPage(LightCpp::Settings::BuildService* build);
    /// Look for ccache/sccache and write what was found into the launcher
    /// field and its hint.
    void detectBuildLaunchers();
    /// Write the cross toolchain file the fields describe, fill the path when
    /// it was empty, and report the outcome in the page's hint.
    void generateCrossToolchainFile();
    /// `config/toolchains/<name>.cmake` for a toolchain the user has not
    /// given a path to.
    [[nodiscard]] QString defaultCrossToolchainPath(
        const LightCpp::Settings::CrossBuildSettings& cross) const;
    /// Write `cross` to `path` through the workbench generator. Returns false
    /// and shows why in the page's hint when the fields are incomplete or the
    /// file cannot be written.
    bool writeCrossToolchainFile(
        const QString& path, const LightCpp::Settings::CrossBuildSettings& cross);
    /// Say why a cross build will not happen, or what it will do.
    void updateBuildHints();
    /// Sync the run-output combo with the terminal table: the two fixed
    /// entries stay first, then one entry per table row (data = terminal id).
    /// The current selection survives when its id is still present.
    void rebuildRunTerminalCombo();

    // --- debug symbols ------------------------------------------------------
    void loadDebugSymbols(const LightCpp::Settings::DebugSymbols& symbols);
    /// Read the controls back into `symbols`.
    void commitDebugSymbols(LightCpp::Settings::DebugSymbols* symbols);
    /// Show what the controls currently ask for, and warn about a type two
    /// natvis files both visualise (the "why is my visualiser ignored?"
    /// question, answered before it is asked).
    void refreshDebugSymbolSummary();
    // --- toolchain master-detail --------------------------------------------
    void loadToolchainForm(int toolchainIndex);
    void commitToolchainForm();
    void rebuildToolchainList(int selectRow);
    void addToolchain();
    void removeToolchain();
    void checkCurrentToolchain();
    void identifyToolchainFolder();
    /// A background folder scan finished: fold its findings into the
    /// toolchain list (or say that there was nothing to find).
    void onToolchainScanFinished(
        const QList<LightCpp::Settings::Toolchain>& found);

    // --- kit master-detail --------------------------------------------------
    void loadKitForm(int kitIndex);
    void commitKitForm();
    void loadConfigForm(int configIndex);
    void commitConfigForm();
    void rebuildKitList(int selectRow);
    void rebuildConfigList(int selectRow);
    void addKit();
    void duplicateKit();
    void removeKit();
    void addBuildConfiguration();
    void removeBuildConfiguration();
    void updateKitSuggestions();
    /// The toolchains the user actually has: this layer's, plus the other
    /// layer's when editing the project layer — merged the way the runtime
    /// merges them. "This layer does not define it" is not "it does not
    /// exist": a project kit inheriting a global toolchain is normal (R2-36).
    ///
    /// **Returns a temporary list.** A pointer taken to one of its entries is
    /// dead as soon as the statement that produced it ends; callers that need
    /// one entry keep a copy (`Settings::toolchainById`).
    [[nodiscard]] QList<LightCpp::Settings::Toolchain> visibleToolchains(
        Scope scope) const;
    /// Fill the Toolchain drop-down from visibleToolchains() and select
    /// `storedId` even when nothing defines it — the combo is not editable,
    /// so setCurrentText() on an unknown value leaves it standing at -1 and
    /// answering "" (R2-32).
    void populateKitToolchainCombo(const QString& storedId);
    void updateDefaultsKitItems();
    void updateKitInheritanceUi();
    /// Show, per tool field, what actually takes effect as placeholder text
    /// when the kit inherits: the referenced toolchain's value (mirrors
    /// SettingsStore::applyToolchainInheritance). Fields stay editable so a
    /// single field can still be overridden by typing a path.
    void applyKitInheritanceDisplay();
    void clearConfigWidgets(bool enabled);

    // --- save ----------------------------------------------------------------
    [[nodiscard]] bool validateScope(Scope scope, QString* errorMessage) const;
    /// Commit the widgets into the working state, then validate and save
    /// every layer the user edited. Shows an error box and returns false on
    /// the first failure.
    bool saveModifiedScopes();
    /// Write every declarative plugin page and copy its tool-role values
    /// into the default kit. Returns false and fills `errorMessage` when a
    /// file cannot be written.
    bool savePluginSchemaPages(QString* errorMessage);
    void markDirty();
    void setStatus(const QString& text);
    [[nodiscard]] QString scopeDisplayName(Scope scope) const;
    void restoreScopeCombo();
    [[nodiscard]] QString uniqueKitId(const QString& base);
    [[nodiscard]] QString uniqueToolchainId(const QString& base);
    [[nodiscard]] QString uniqueConfigName(const QString& base);

    // --- plugin schema pages ------------------------------------------------
    struct PluginSchemaPage {
        LightCpp::Plugin::PluginSettingsSchema schema;
        PluginSettingsPage* page = nullptr;
    };
    QList<PluginSchemaPage> pluginSchemaPages_;
    std::function<void(const QString&, const QString&)> downloadHandler_;

    // --- scope / working state ----------------------------------------------
    ScopeState states_[2];
    Scope currentScope_ = Scope::Base;
    QString baseDir_;
    QString overlayDir_;
    int loading_ = 0;  ///< >0 while widgets are being filled programmatically

    // --- shell ---------------------------------------------------------------
    QComboBox* scopeCombo_ = nullptr;
    QListWidget* nav_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    /// Plugin-contributed pages, applied with OK / Apply.
    QList<LightCpp::Plugin::SettingsPageProvider*> pluginPages_;

    // --- defaults section (general page) --------------------------------------
    QComboBox* defaultsKitId_ = nullptr;
    QComboBox* defaultsBuildConfig_ = nullptr;
    QLineEdit* defaultsGitPath_ = nullptr;
    QWidget* toolchainsPage_ = nullptr;
    bool toolchainsHosted_ = false;

    // --- toolchains page: toolchain form ----------------------------------------
    QListWidget* toolchainList_ = nullptr;
    QWidget* toolchainFormContainer_ = nullptr;
    QLineEdit* toolchainId_ = nullptr;
    QLineEdit* toolchainName_ = nullptr;
    /// Spec key ("cCompiler", ..., "cmake", ...) -> its path line edit.
    QHash<QString, QLineEdit*> toolchainToolEdits_;
    int currentToolchainIndex_ = -1;
    /// The "Find Compilers…" button, disabled while a scan runs.
    QPushButton* toolchainScanButton_ = nullptr;
    /// The folder walk runs on its own thread — a deep scan of a big drive
    /// takes far too long for the GUI thread. Null when nothing is running.
    QThread* toolchainScanThread_ = nullptr;
    /// Set when the dialog goes away so the walk gives up between
    /// directories instead of holding the teardown for minutes.
    std::atomic<bool> toolchainScanAbort_{false};
    /// Where the running scan started and how deep it was asked to go —
    /// kept for the completion message, which runs after the local scope.
    QString toolchainScanRoot_;
    int toolchainScanDepth_ = 0;

    // --- kits page: kit form -------------------------------------------------
    QListWidget* kitList_ = nullptr;
    QWidget* kitFormContainer_ = nullptr;
    QLineEdit* kitId_ = nullptr;
    QLineEdit* kitName_ = nullptr;
    QCheckBox* kitEnabled_ = nullptr;
    QCheckBox* kitIsDefault_ = nullptr;
    QCheckBox* kitInheritToolchain_ = nullptr;
    QComboBox* kitToolchainId_ = nullptr;
    QComboBox* kitCompilerFamily_ = nullptr;  ///< gcc | llvm | msvc | else
    QWidget* kitToolsBox_ = nullptr;
    QComboBox* kitCCompiler_ = nullptr;
    QComboBox* kitCppCompiler_ = nullptr;
    QComboBox* kitDebugger_ = nullptr;
    QComboBox* kitClangd_ = nullptr;
    QComboBox* kitClangFormat_ = nullptr;
    QComboBox* kitToolCmake_ = nullptr;
    QComboBox* kitToolNinja_ = nullptr;
    QComboBox* kitToolGnuMake_ = nullptr;
    QComboBox* kitToolMsbuild_ = nullptr;
    QComboBox* kitCmakeGenerator_ = nullptr;
    QComboBox* kitCppStandard_ = nullptr;
    QPlainTextEdit* kitCompileFlags_ = nullptr;
    QPlainTextEdit* kitLinkFlags_ = nullptr;
    QLineEdit* kitGitPath_ = nullptr;
    QPlainTextEdit* kitGitArgs_ = nullptr;
    QComboBox* kitClangFormatStyle_ = nullptr;
    QComboBox* kitClangdFallbackStyle_ = nullptr;
    int currentKitIndex_ = -1;

    // --- kits page: build-configuration form ---------------------------------
    QGroupBox* configGroup_ = nullptr;  // needed by QGroupBox forward decl? no — include
    QWidget* configFormContainer_ = nullptr;
    QListWidget* configList_ = nullptr;
    QLineEdit* configName_ = nullptr;
    QCheckBox* configInherit_ = nullptr;
    QPlainTextEdit* configCompileFlags_ = nullptr;
    QPlainTextEdit* configLinkFlags_ = nullptr;
    QComboBox* configCppStandard_ = nullptr;
    QPlainTextEdit* configArgsCmake_ = nullptr;
    QPlainTextEdit* configArgsNinja_ = nullptr;
    QPlainTextEdit* configArgsGnuMake_ = nullptr;
    QPlainTextEdit* configArgsMsbuild_ = nullptr;
    int currentConfigIndex_ = -1;

    // --- preferences page ----------------------------------------------------
    QFontComboBox* toolbarFontFamily_ = nullptr;
    QDoubleSpinBox* toolbarFontSize_ = nullptr;
    QFontComboBox* editorFontFamily_ = nullptr;
    QDoubleSpinBox* editorFontSize_ = nullptr;
    QFontComboBox* outputFontFamily_ = nullptr;
    QDoubleSpinBox* outputFontSize_ = nullptr;
    QComboBox* encodingDefault_ = nullptr;
    QPlainTextEdit* encodingPriority_ = nullptr;
    QComboBox* lineEndingDefault_ = nullptr;
    /// files.defaultFileType — id of the plugin-provided type a new
    /// Untitled buffer starts as ("plaintext" is always present).
    QComboBox* fileTypeDefault_ = nullptr;
    /// "scroll" | "wrap" — what a line too long for the editor does.
    QComboBox* longLineMode_ = nullptr;
    QCheckBox* showWhitespaces_ = nullptr;
    QCheckBox* showIndentGuides_ = nullptr;
    QCheckBox* checkCompilersAtStartup_ = nullptr;
    QComboBox* language_ = nullptr;
    QCheckBox* showStartupPage_ = nullptr;
    QCheckBox* restoreSession_ = nullptr;
    QCheckBox* checkToolchainsAtStartup_ = nullptr;
    QCheckBox* autoSave_ = nullptr;
    QSpinBox* autoSaveSeconds_ = nullptr;
    /// run.output: Program Output (captured) vs Console Pauser (external).
    QComboBox* runOutputMode_ = nullptr;
    /// Editable terminal list (Name / Command / Embedded); Program Output
    /// and Console Pauser are fixed and live outside this table.
    QTableWidget* runTerminals_ = nullptr;
    /// false while the terminal table is being filled programmatically so
    /// itemChanged does not treat the load as a user edit.
    bool runTerminalsLoaded_ = false;
    QKeySequenceEdit* shortcutClangd_ = nullptr;
    QKeySequenceEdit* shortcutClangFormat_ = nullptr;
    QSpinBox* largeFileHighlight_ = nullptr;
    QSpinBox* largeFileIndex_ = nullptr;
    QSpinBox* largeFileParse_ = nullptr;
    /// build.singleFileOutputDirectory — empty = next to the source file.
    QLineEdit* singleFileOutputDir_ = nullptr;
    /// The core's "Language services" group. Hidden when a plugin page
    /// declares that it replaces it, so the same C/C++ toggles do not appear
    /// twice.
    QGroupBox* languageServicesGroup_ = nullptr;
    QCheckBox* clangdEnabledByDefault_ = nullptr;
    QCheckBox* clangdCompletion_ = nullptr;
    QCheckBox* clangdDiagnostics_ = nullptr;
    QCheckBox* clangdIndexing_ = nullptr;
    QCheckBox* clangdTidy_ = nullptr;
    QComboBox* clangdFallbackStyle_ = nullptr;
    QComboBox* completionBackend_ = nullptr;
    QSpinBox* completionRetry_ = nullptr;
    QCheckBox* clangFormatEnabled_ = nullptr;
    QCheckBox* clangFormatOnSave_ = nullptr;
    QComboBox* clangFormatStyle_ = nullptr;
    QComboBox* formattingGlobalStyle_ = nullptr;
    QPlainTextEdit* formattingDefaultStyleContent_ = nullptr;

    // --- preferences page: debugger symbol layer ------------------------------
    // Pretty-printing and the symbol search paths are not here: they are per
    // backend and live on the Debugger page (see the members below).
    QCheckBox* debugShowEnumerators_ = nullptr;
    QCheckBox* debugDynamicType_ = nullptr;
    /// from -> to rows of debug.symbols.sourceMappings.
    QTableWidget* debugSourceMappings_ = nullptr;
    /// path + origin rows of debug.symbols.natvisFiles.
    QTableWidget* debugNatvis_ = nullptr;
    QPlainTextEdit* debugSymbolFiles_ = nullptr;
    QLabel* debugSymbolSummary_ = nullptr;
    /// false while the controls are being filled, so the natvis origin combos
    /// and the table rows do not look like user edits.
    bool debugSymbolsLoaded_ = false;

    // --- debugger page -------------------------------------------------------
    /// Which backend's block the four fields below are showing.
    QString debuggerBackendId_ = QStringLiteral("gdb");
    QComboBox* debuggerBackend_ = nullptr;
    QPlainTextEdit* debuggerArguments_ = nullptr;
    QPlainTextEdit* debuggerSymbolPaths_ = nullptr;
    QPlainTextEdit* debuggerEnvironment_ = nullptr;
    QCheckBox* debuggerPretty_ = nullptr;
    QLabel* debuggerHint_ = nullptr;

    // --- build page ----------------------------------------------------------
    /// One entry per line, like the kit's flag editors.
    QPlainTextEdit* buildDefines_ = nullptr;
    QPlainTextEdit* buildIncludePaths_ = nullptr;
    QPlainTextEdit* buildLibraryPaths_ = nullptr;
    QPlainTextEdit* buildLibraries_ = nullptr;
    QPlainTextEdit* buildFlags_ = nullptr;
    QCheckBox* buildParallel_ = nullptr;
    QSpinBox* buildJobs_ = nullptr;
    QCheckBox* buildLauncherEnabled_ = nullptr;
    QLineEdit* buildLauncherPath_ = nullptr;
    QLabel* buildLauncherHint_ = nullptr;
    QCheckBox* buildCrossEnabled_ = nullptr;
    QLineEdit* buildCrossName_ = nullptr;
    QLineEdit* buildCrossSystemName_ = nullptr;
    QLineEdit* buildCrossProcessor_ = nullptr;
    QLineEdit* buildCrossCCompiler_ = nullptr;
    QLineEdit* buildCrossCxxCompiler_ = nullptr;
    QLineEdit* buildCrossSysroot_ = nullptr;
    QLineEdit* buildCrossToolchainFile_ = nullptr;
    QLabel* buildCrossHint_ = nullptr;
    QCheckBox* buildSaveLog_ = nullptr;
    QLineEdit* buildLogDirectory_ = nullptr;
};

}  // namespace LightCpp::App
