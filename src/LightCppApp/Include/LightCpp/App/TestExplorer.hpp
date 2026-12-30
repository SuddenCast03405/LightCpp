// TestExplorer — the Tests panel: setup, tree, log, coverage summary.
//
// A plain widget, like DebugView: it shows what the controller reported and
// emits what the user asked for, and it owns no process. That is also what
// makes it testable without a framework: setCases()/setOutcomes() are enough
// to check the tree, and the buttons are checked by looking at the signals
// they emit.

#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

#include "LightCpp/Plugin/TestFramework.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class QTreeWidgetItem;

namespace LightCpp::App {

class TestExplorer : public QWidget {
    Q_OBJECT
public:
    explicit TestExplorer(QWidget* parent = nullptr);

    /// Fill the framework combo: (id, label) pairs, in plugin load order.
    void setFrameworks(const QList<QPair<QString, QString>>& frameworks);
    /// Select `id` in the combo; unknown ids leave the current selection.
    void setCurrentFramework(const QString& id);
    [[nodiscard]] QString currentFramework() const;

    /// Restore the setup saved from a previous session. Suppresses
    /// setupChanged for the whole call and emits it once at the end, so a
    /// listener can persist the panel without ever seeing a partial state.
    void restoreSetup(const QString& framework, const QString& executable,
                      int timeoutMs);

    void setExecutable(const QString& path);
    [[nodiscard]] QString executable() const;
    void setWorkingDirectory(const QString& dir);
    [[nodiscard]] QString workingDirectory() const;
    void setTimeoutMs(int ms);
    [[nodiscard]] int timeoutMs() const;

    /// The CTest presets the build tree offers, by name. An empty list hides
    /// the preset row: a project without `CMakePresets.json` should not grow a
    /// control that can only ever say "none".
    void setRunPresets(const QStringList& names);
    /// The selected preset name, or empty for "no preset".
    [[nodiscard]] QString currentPreset() const;
    /// How many cases the runner may execute at once; 0 means "the runner's
    /// default", which the label spells out.
    void setParallelJobs(int jobs);
    [[nodiscard]] int parallelJobs() const;

    /// Replace the tree with `cases`; every row starts out "not run".
    void setCases(const QList<LightCpp::Plugin::TestCase>& cases);
    /// Apply a run's results. A result whose case is not in the tree is added
    /// (an adapter may name a row the discovery never printed, e.g. the
    /// "(whole run)" row of a binary that cannot list itself).
    void setOutcomes(const QList<LightCpp::Plugin::TestOutcome>& outcomes);
    /// Put the tree back to "not run", keeping the cases.
    void clearOutcomes();
    [[nodiscard]] QList<LightCpp::Plugin::TestCase> cases() const;

    /// Busy = a discovery or a run is in flight: the run buttons go dark and
    /// Stop comes alive.
    void setBusy(bool busy);
    [[nodiscard]] bool isBusy() const { return busy_; }

    void appendLog(const QString& line);
    void clearLog();
    [[nodiscard]] QString logText() const;

    /// Show the coverage summary line. An empty report clears it.
    void setCoverage(const LightCpp::Plugin::CoverageReport& report);

    /// The case the user selected, or empty.
    [[nodiscard]] QString selectedCase() const;

signals:
    void discoverRequested();
    void runAllRequested();
    void runCaseRequested(const QString& name);
    void rerunRequested();
    /// Run only the cases that failed in the last run. Separate from
    /// rerunRequested because it is a different question ("what broke?") and
    /// it is only meaningful once a run has produced a failure.
    void rerunFailedRequested();
    void stopRequested();
    /// The user asked to see a failure: open `file` at `line` (1-based).
    void caseActivated(const QString& file, int line);
    /// A case row is selected (or the selection was cleared / landed on a
    /// suite heading). Both the Run Selected button and the menu action
    /// follow this.
    void caseSelectionChanged(bool hasCase);
    /// The setup changed in a way worth persisting (combo or path).
    void setupChanged();
    /// The preset or the job count changed. Separate from setupChanged
    /// because these are per-run knobs, not part of the saved project setup.
    void runOptionsChanged();

private:
    void buildUi();
    void applyFilter(const QString& text);
    QTreeWidgetItem* itemFor(const QString& name) const;
    void updateSummary();
    void onItemActivated(QTreeWidgetItem* item);

    QComboBox* frameworkCombo_ = nullptr;
    QLineEdit* executableEdit_ = nullptr;
    QPushButton* browseButton_ = nullptr;
    QPushButton* discoverButton_ = nullptr;
    QPushButton* runAllButton_ = nullptr;
    QPushButton* runCaseButton_ = nullptr;
    QPushButton* rerunButton_ = nullptr;
    QPushButton* rerunFailedButton_ = nullptr;
    QPushButton* stopButton_ = nullptr;
    QLineEdit* filterEdit_ = nullptr;
    QSpinBox* timeoutSpin_ = nullptr;
    /// Preset combo + job count, on their own row that is hidden until the
    /// build tree actually has presets.
    QWidget* runOptionsRow_ = nullptr;
    QComboBox* presetCombo_ = nullptr;
    QSpinBox* jobsSpin_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QLabel* summaryLabel_ = nullptr;
    QLabel* coverageLabel_ = nullptr;

    QString workingDirectory_;
    bool busy_ = false;
    /// Set while the three setup setters restore saved state. Each of them
    /// would otherwise emit setupChanged, whose handler writes the panel
    /// back to disk — persisting half-restored values (notably an empty
    /// executable) over the very file being read.
    bool restoringSetup_ = false;
    int passed_ = 0;
    int failed_ = 0;
    int skipped_ = 0;
    qint64 elapsedMs_ = 0;
    bool hasRun_ = false;
};

}  // namespace LightCpp::App
