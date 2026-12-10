#pragma once

#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Settings/SettingsTypes.hpp"

#include <QDialog>
#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <atomic>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QFormLayout;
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

namespace LightCpp::App {

/// One tool row the Toolchains page offers. A plain struct (not a nested one)
/// so MainWindow can hand the plugin-collected list over without the dialog
/// having to know how it was gathered.
struct PluginToolRole {
    QString role;   ///< "g++", "clangd", "cmake" — the key in toolchains.json
    QString label;  ///< "GCC C++ compiler", shown in the form
    QString group;  ///< "compiler" | "debugger" | "language-tool" | "build"
    QString name;   ///< program name ("g++"), shown after the path
};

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

    /// Add one page per plugin settings schema.
    ///
    /// Only *enabled* plugins are passed in: the host asks the loaded
    /// plugins, so disabling a plugin removes its page on the next open
    /// while the file underneath is left untouched. Values are read from
    /// and written to `storageRoot/<plugin id>/<schema.fileName>` — never
    /// into the IDE's own preferences — which is what makes "the C/C++
    /// settings live in the C++ plugin's file" true rather than nominal.
    void setPluginPages(
        const QList<LightCpp::Plugin::PluginSettingsSchema>& schemas,
        const QString& storageRoot);

    /// Declare which tool roles the loaded plugins know, and how they should
    /// read. Each row is `role`, `label`, `group` ("compiler" | "debugger" |
    /// "language-tool" | "build") and `name` (the program name, shown next to
    /// a path so "g++" stays readable even though the core never spells it).
    ///
    /// This is what keeps "gcc / g++ / clang / clang++ / cl / gdb / lldb /
    /// clangd / clang-format / cmake / ninja / make / msbuild" out of the host:
    /// with no C/C++ plugin loaded, the Toolchains page has no compiler rows
    /// at all instead of a form full of names nothing can resolve.
    void setToolRoles(const QList<PluginToolRole>& roles);

    /// Write `scope`'s working state to its four standard files, creating
    /// the directory when needed. Returns false and fills `errorMessage`
    /// when the directory is unknown or a file could not be written.
    bool saveScope(Scope scope, QString* errorMessage = nullptr);

    void accept() override;
    void reject() override;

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
    QWidget* buildDefaultsSection(QWidget* parent);
    QWidget* buildPreferencesSection(QWidget* parent);
    QWidget* buildToolchainsPage();
    QWidget* buildKitsPage();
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
    /// Sync the run-output combo with the terminal table: the two fixed
    /// entries stay first, then one entry per table row (data = terminal id).
    /// The current selection survives when its id is still present.
    void rebuildRunTerminalCombo();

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
    /// Snapshot the kit's own tool-field values (what the widgets show right
    /// before inheritance display takes over). Restored when the user unticks
    /// "Inherit toolchain" so uncommitted edits survive the round trip.
    void saveKitToolFieldsSnapshot();
    /// Show, per tool field, what actually takes effect: the kit's own value
    /// when set, else the referenced toolchain's value (mirrors
    /// SettingsStore::applyToolchainInheritance). Fields stay disabled.
    void applyKitInheritanceDisplay();
    void clearConfigWidgets(bool enabled);

    // --- save ----------------------------------------------------------------
    [[nodiscard]] bool validateScope(Scope scope, QString* errorMessage) const;
    /// Commit the widgets into the working state, then validate and save
    /// every layer the user edited. Shows an error box and returns false on
    /// the first failure.
    bool saveModifiedScopes();
    void markDirty();
    /// Write every plugin page back to its own folder. Returns false and
    /// fills `errorMessage` when one of them cannot be written.
    [[nodiscard]] bool savePluginPages(QString* errorMessage);
    void setStatus(const QString& text);
    [[nodiscard]] QString scopeDisplayName(Scope scope) const;
    void restoreScopeCombo();
    [[nodiscard]] QString uniqueKitId(const QString& base);
    [[nodiscard]] QString uniqueToolchainId(const QString& base);
    [[nodiscard]] QString uniqueConfigName(const QString& base);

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
    /// 插件设置页（每个启用的插件一页）；空的 storageRoot 表示宿主没有
    /// 提供存储目录，此时页面仍然可编辑但保存会报错。
    QString pluginStorageRoot_;
    QList<QWidget*> pluginPages_;
    QLabel* statusLabel_ = nullptr;

    // --- defaults section (general page) --------------------------------------
    QComboBox* defaultsKitId_ = nullptr;
    QComboBox* defaultsBuildConfig_ = nullptr;
    QLineEdit* defaultsGitPath_ = nullptr;
    QLineEdit* defaultsClangdPath_ = nullptr;
    QLineEdit* defaultsClangFormatPath_ = nullptr;

    // --- toolchains page: toolchain form ----------------------------------------
    QListWidget* toolchainList_ = nullptr;
    QWidget* toolchainFormContainer_ = nullptr;
    QLineEdit* toolchainId_ = nullptr;
    QLineEdit* toolchainName_ = nullptr;
    /// Spec key (a tool role, "g++" / "cmake" / ...) -> its path line edit.
    QHash<QString, QLineEdit*> toolchainToolEdits_;
    /// Spec key -> the label in front of its row, hidden together with it.
    QHash<QString, QLabel*> toolchainToolRows_;
    /// The form the tool rows are added to (owned by the page).
    QFormLayout* toolchainFormLayout_ = nullptr;
    /// Rows the loaded plugins asked for, in their order; empty means the
    /// built-in fallback list (so a bare host still has *something*).
    QList<PluginToolRole> toolRoles_;
    /// Rebuild the row list from toolRoles_.
    void rebuildToolchainRows();
    /// Show only the rows a loaded plugin declares (all of them when none do).
    void applyToolchainRowVisibility();
    /// What the form shows for `key` ("GCC C++ compiler (g++)"), or the role
    /// itself when the row is not built yet.
    [[nodiscard]] QString toolRowLabel(const QString& key) const;
    /// Whether `key` may be edited: hidden rows are read-only.
    [[nodiscard]] bool toolRoleVisible(const QString& key) const;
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
    QComboBox* kitCppStandard_ = nullptr;
    QPlainTextEdit* kitCompileFlags_ = nullptr;
    QPlainTextEdit* kitLinkFlags_ = nullptr;
    QLineEdit* kitGitPath_ = nullptr;
    QPlainTextEdit* kitGitArgs_ = nullptr;
    QComboBox* kitClangFormatStyle_ = nullptr;
    QComboBox* kitClangdFallbackStyle_ = nullptr;
    int currentKitIndex_ = -1;
    /// Tool-field texts captured while inheritance display replaces them.
    QHash<QComboBox*, QString> kitToolFieldsBackup_;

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
    /// "scroll" | "wrap" — what a line too long for the editor does.
    QComboBox* longLineMode_ = nullptr;
    QCheckBox* showWhitespaces_ = nullptr;
    QCheckBox* showIndentGuides_ = nullptr;
    QCheckBox* checkCompilersAtStartup_ = nullptr;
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
    QCheckBox* clangdEnabledByDefault_ = nullptr;
    QCheckBox* clangdCompletion_ = nullptr;
    QCheckBox* clangdDiagnostics_ = nullptr;
    QCheckBox* clangdIndexing_ = nullptr;
    QComboBox* clangdFallbackStyle_ = nullptr;
    QComboBox* completionBackend_ = nullptr;
    QSpinBox* completionRetry_ = nullptr;
    QCheckBox* clangFormatEnabled_ = nullptr;
    QCheckBox* clangFormatOnSave_ = nullptr;
    QComboBox* clangFormatStyle_ = nullptr;
    QComboBox* formattingGlobalStyle_ = nullptr;
    QPlainTextEdit* formattingDefaultStyleContent_ = nullptr;
};

}  // namespace LightCpp::App
