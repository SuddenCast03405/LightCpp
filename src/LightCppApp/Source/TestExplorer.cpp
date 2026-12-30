#include "LightCpp/App/TestExplorer.hpp"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>
#include <QVariant>

namespace LightCpp::App {

namespace {

/// Roles on the tree item: the case's identity, and where a failure points.
constexpr int kNameRole = Qt::UserRole;
constexpr int kFileRole = Qt::UserRole + 1;
constexpr int kLineRole = Qt::UserRole + 2;

QString statusText(LightCpp::Plugin::TestStatus status)
{
    switch (status) {
    case LightCpp::Plugin::TestStatus::Passed:
        return QStringLiteral("Passed");
    case LightCpp::Plugin::TestStatus::Failed:
        return QStringLiteral("Failed");
    case LightCpp::Plugin::TestStatus::Skipped:
        return QStringLiteral("Skipped");
    case LightCpp::Plugin::TestStatus::Error:
        break;
    }
    return QStringLiteral("Error");
}

QColor statusColour(LightCpp::Plugin::TestStatus status)
{
    switch (status) {
    case LightCpp::Plugin::TestStatus::Passed:
        return QColor(0x2e, 0x7d, 0x32);
    case LightCpp::Plugin::TestStatus::Failed:
        return QColor(0xc6, 0x28, 0x28);
    case LightCpp::Plugin::TestStatus::Skipped:
        return QColor(0x75, 0x75, 0x75);
    case LightCpp::Plugin::TestStatus::Error:
        break;
    }
    return QColor(0xef, 0x6c, 0x00);
}

QString durationText(qint64 ms)
{
    if (ms < 0) {
        return {};
    }
    if (ms < 1000) {
        return QStringLiteral("%1 ms").arg(ms);
    }
    return QStringLiteral("%1 s").arg(ms / 1000.0, 0, 'f', 2);
}

}  // namespace

TestExplorer::TestExplorer(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void TestExplorer::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    // --- setup row ---------------------------------------------------------
    frameworkCombo_ = new QComboBox(this);
    frameworkCombo_->setObjectName(QStringLiteral("testFrameworkCombo"));
    frameworkCombo_->setToolTip(tr("Which adapter reads this binary's output"));
    connect(frameworkCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { emit setupChanged(); });

    executableEdit_ = new QLineEdit(this);
    executableEdit_->setObjectName(QStringLiteral("testExecutableEdit"));
    executableEdit_->setPlaceholderText(
        tr("Test binary, or build directory for CTest"));
    connect(executableEdit_, &QLineEdit::editingFinished, this,
            [this] { emit setupChanged(); });

    browseButton_ = new QPushButton(tr("..."), this);
    browseButton_->setObjectName(QStringLiteral("testBrowseButton"));
    browseButton_->setFixedWidth(32);
    connect(browseButton_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Select the test executable"), executableEdit_->text());
        if (!path.isEmpty()) {
            executableEdit_->setText(path);
            emit setupChanged();
        }
    });

    // The timeout is a real control, not a constant: a suite that needs two
    // minutes and one that deadlocks in ten seconds are the same setting to
    // the process, and the user is the only one who knows which they have.
    timeoutSpin_ = new QSpinBox(this);
    timeoutSpin_->setObjectName(QStringLiteral("testTimeoutSpin"));
    timeoutSpin_->setRange(1, 3600);
    timeoutSpin_->setValue(120);
    timeoutSpin_->setSuffix(tr(" s"));
    timeoutSpin_->setToolTip(tr("Kill a discovery or run that takes longer"));
    connect(timeoutSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) { emit setupChanged(); });

    // Two rows instead of one: the panel is a sidebar (about 260 px of
    // content), and four controls on one line clipped the executable path
    // and timeout to unreadable fragments.
    auto* setupRow1 = new QHBoxLayout;
    setupRow1->addWidget(frameworkCombo_, 1);
    setupRow1->addWidget(timeoutSpin_, 0);
    layout->addLayout(setupRow1);

    auto* setupRow2 = new QHBoxLayout;
    setupRow2->addWidget(executableEdit_, 1);
    setupRow2->addWidget(browseButton_, 0);
    layout->addLayout(setupRow2);

    // --- run options row ---------------------------------------------------
    // A build tree that ships CMakePresets.json already says how its tests are
    // meant to be run; picking the preset here is what makes the IDE run them
    // the same way. Hidden when there is nothing to pick, so a plain binary
    // project keeps the two-row setup it had.
    runOptionsRow_ = new QWidget(this);
    runOptionsRow_->setObjectName(QStringLiteral("testRunOptionsRow"));
    auto* runOptionsLayout = new QHBoxLayout(runOptionsRow_);
    runOptionsLayout->setContentsMargins(0, 0, 0, 0);
    runOptionsLayout->setSpacing(4);

    presetCombo_ = new QComboBox(runOptionsRow_);
    presetCombo_->setObjectName(QStringLiteral("testPresetCombo"));
    presetCombo_->setToolTip(
        tr("Test preset from CMakePresets.json / CTestPresets.json"));
    connect(presetCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { emit runOptionsChanged(); });

    jobsSpin_ = new QSpinBox(runOptionsRow_);
    jobsSpin_->setObjectName(QStringLiteral("testJobsSpin"));
    jobsSpin_->setRange(0, 64);
    jobsSpin_->setValue(0);
    jobsSpin_->setSpecialValueText(tr("serial"));
    jobsSpin_->setToolTip(tr("Cases run at once (ctest -j); 0 runs them serially"));
    connect(jobsSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) { emit runOptionsChanged(); });

    runOptionsLayout->addWidget(presetCombo_, 1);
    runOptionsLayout->addWidget(jobsSpin_, 0);
    runOptionsRow_->setVisible(false);
    layout->addWidget(runOptionsRow_);

    // --- action row --------------------------------------------------------
    discoverButton_ = new QPushButton(tr("Refresh"), this);
    discoverButton_->setObjectName(QStringLiteral("testDiscoverButton"));
    discoverButton_->setToolTip(tr("Ask the binary for its list of cases"));
    connect(discoverButton_, &QPushButton::clicked, this,
            [this] { emit discoverRequested(); });

    runAllButton_ = new QPushButton(tr("Run All"), this);
    runAllButton_->setObjectName(QStringLiteral("testRunAllButton"));
    connect(runAllButton_, &QPushButton::clicked, this,
            [this] { emit runAllRequested(); });

    runCaseButton_ = new QPushButton(tr("Run Selected"), this);
    runCaseButton_->setObjectName(QStringLiteral("testRunSelectedButton"));
    runCaseButton_->setEnabled(false);
    connect(runCaseButton_, &QPushButton::clicked, this, [this] {
        const QString name = selectedCase();
        if (!name.isEmpty()) {
            emit runCaseRequested(name);
        }
    });

    rerunFailedButton_ = new QPushButton(tr("Rerun Failed"), this);
    rerunFailedButton_->setObjectName(QStringLiteral("testRerunFailedButton"));
    rerunFailedButton_->setToolTip(
        tr("Run only the cases that failed in the last run"));
    rerunFailedButton_->setEnabled(false);
    connect(rerunFailedButton_, &QPushButton::clicked, this,
            [this] { emit rerunFailedRequested(); });

    rerunButton_ = new QPushButton(tr("Rerun"), this);
    rerunButton_->setObjectName(QStringLiteral("testRerunButton"));
    rerunButton_->setToolTip(tr("Repeat the last run, including its filter"));
    connect(rerunButton_, &QPushButton::clicked, this,
            [this] { emit rerunRequested(); });

    stopButton_ = new QPushButton(tr("Stop"), this);
    stopButton_->setObjectName(QStringLiteral("testStopButton"));
    stopButton_->setEnabled(false);
    connect(stopButton_, &QPushButton::clicked, this, [this] { emit stopRequested(); });

    // A grid keeps every button on screen at sidebar width: five buttons on
    // one line needed ~350 px and got cut to "Run Selec…" / "St…".
    auto* actionRow = new QGridLayout;
    actionRow->setHorizontalSpacing(4);
    actionRow->setVerticalSpacing(4);
    actionRow->addWidget(discoverButton_, 0, 0);
    actionRow->addWidget(runAllButton_, 0, 1);
    actionRow->addWidget(runCaseButton_, 1, 0, 1, 2);
    actionRow->addWidget(rerunButton_, 2, 0);
    actionRow->addWidget(rerunFailedButton_, 2, 1);
    actionRow->addWidget(stopButton_, 3, 0, 1, 2);
    actionRow->setColumnStretch(0, 1);
    actionRow->setColumnStretch(1, 1);
    layout->addLayout(actionRow);

    // --- tree + log --------------------------------------------------------
    filterEdit_ = new QLineEdit(this);
    filterEdit_->setObjectName(QStringLiteral("testFilterEdit"));
    filterEdit_->setPlaceholderText(tr("Filter cases"));
    filterEdit_->setClearButtonEnabled(true);
    connect(filterEdit_, &QLineEdit::textChanged, this,
            [this](const QString& text) { applyFilter(text); });

    tree_ = new QTreeWidget(this);
    tree_->setObjectName(QStringLiteral("testTree"));
    tree_->setColumnCount(3);
    tree_->setHeaderLabels({tr("Test"), tr("Status"), tr("Time")});
    tree_->setRootIsDecorated(true);
    tree_->setUniformRowHeights(true);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    connect(tree_, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem* item, int) { onItemActivated(item); });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, [this] {
        const bool hasCase = !selectedCase().isEmpty();
        runCaseButton_->setEnabled(hasCase && !busy_);
        emit caseSelectionChanged(hasCase);
    });

    log_ = new QPlainTextEdit(this);
    log_->setObjectName(QStringLiteral("testLog"));
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(20000);

    auto* treeSide = new QWidget(this);
    auto* treeLayout = new QVBoxLayout(treeSide);
    treeLayout->setContentsMargins(0, 0, 0, 0);
    treeLayout->setSpacing(2);
    treeLayout->addWidget(filterEdit_);
    treeLayout->addWidget(tree_, 1);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(treeSide);
    splitter->addWidget(log_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    layout->addWidget(splitter, 1);

    // --- summary -----------------------------------------------------------
    summaryLabel_ = new QLabel(tr("No tests discovered yet."), this);
    summaryLabel_->setObjectName(QStringLiteral("testSummary"));
    coverageLabel_ = new QLabel(QString(), this);
    coverageLabel_->setObjectName(QStringLiteral("testCoverage"));
    auto* summaryRow = new QHBoxLayout;
    summaryRow->addWidget(summaryLabel_, 1);
    summaryRow->addWidget(coverageLabel_, 0);
    layout->addLayout(summaryRow);

    setBusy(false);
}

void TestExplorer::setFrameworks(
    const QList<QPair<QString, QString>>& frameworks)
{
    const QString previous = currentFramework();
    frameworkCombo_->blockSignals(true);
    frameworkCombo_->clear();
    for (const auto& entry : frameworks) {
        frameworkCombo_->addItem(entry.second, entry.first);
    }
    frameworkCombo_->blockSignals(false);
    if (!previous.isEmpty()) {
        const int index = frameworkCombo_->findData(previous);
        if (index >= 0) {
            frameworkCombo_->setCurrentIndex(index);
        }
    }
}

QString TestExplorer::currentFramework() const
{
    return frameworkCombo_->currentData().toString();
}

void TestExplorer::setCurrentFramework(const QString& id)
{
    if (id.isEmpty()) {
        return;
    }
    const int index = frameworkCombo_->findData(id);
    if (index >= 0) {
        const QSignalBlocker blocker(frameworkCombo_);
        frameworkCombo_->setCurrentIndex(index);
        if (!restoringSetup_) {
            emit setupChanged();
        }
    }
}

void TestExplorer::setExecutable(const QString& path)
{
    executableEdit_->setText(path);
}

void TestExplorer::restoreSetup(const QString& framework,
                                const QString& executable, int timeoutMs)
{
    // One signal at the end, never a partial state: persisting between the
    // three setters is how the saved path used to be replaced by an empty
    // string on the next launch.
    restoringSetup_ = true;
    setCurrentFramework(framework);
    setExecutable(executable);
    setTimeoutMs(timeoutMs);
    restoringSetup_ = false;
    emit setupChanged();
}

QString TestExplorer::executable() const
{
    return executableEdit_->text().trimmed();
}

void TestExplorer::setWorkingDirectory(const QString& dir)
{
    // Not shown as a field: for a binary it is its own directory and for
    // CTest it is the build directory the user already typed. Kept as state
    // so the controller can be handed something explicit.
    workingDirectory_ = dir;
}

QString TestExplorer::workingDirectory() const
{
    return workingDirectory_;
}

void TestExplorer::setTimeoutMs(int ms)
{
    if (ms > 0) {
        const QSignalBlocker blocker(timeoutSpin_);
        timeoutSpin_->setValue(ms / 1000);
        if (!restoringSetup_) {
            emit setupChanged();
        }
    }
}

int TestExplorer::timeoutMs() const
{
    return timeoutSpin_->value() * 1000;
}

void TestExplorer::setRunPresets(const QStringList& names)
{
    const QString previous = currentPreset();
    const QSignalBlocker blocker(presetCombo_);
    presetCombo_->clear();
    if (!names.isEmpty()) {
        // The empty first entry is "no preset": the file's presets are
        // suggestions, and a run that selects none must stay possible.
        presetCombo_->addItem(tr("(no preset)"), QString());
        for (const QString& name : names) {
            presetCombo_->addItem(name, name);
        }
    }
    if (!previous.isEmpty()) {
        const int index = presetCombo_->findData(previous);
        if (index >= 0) {
            presetCombo_->setCurrentIndex(index);
        }
    }
    runOptionsRow_->setVisible(!names.isEmpty());
    // The job count belongs to the same row: with no presets there is still a
    // meaningful `ctest -j`, but it is noise for the other three frameworks,
    // so it is shown exactly when a CTest-style preset row is.
    jobsSpin_->setVisible(!names.isEmpty());
}

QString TestExplorer::currentPreset() const
{
    return presetCombo_->currentData().toString();
}

void TestExplorer::setParallelJobs(int jobs)
{
    const QSignalBlocker blocker(jobsSpin_);
    jobsSpin_->setValue(jobs > 0 ? jobs : 0);
}

int TestExplorer::parallelJobs() const
{
    return jobsSpin_->value();
}

void TestExplorer::setCases(const QList<LightCpp::Plugin::TestCase>& cases)
{
    tree_->clear();
    QHash<QString, QTreeWidgetItem*> suites;
    for (const LightCpp::Plugin::TestCase& testCase : cases) {
        QTreeWidgetItem* parent = tree_->invisibleRootItem();
        if (!testCase.suite.isEmpty()) {
            if (!suites.contains(testCase.suite)) {
                auto* suiteItem = new QTreeWidgetItem(tree_);
                suiteItem->setText(0, testCase.suite);
                // A suite row is a heading: not selectable, so "Run Selected"
                // never fires with an empty name.
                suiteItem->setFlags(Qt::ItemIsEnabled);
                suiteItem->setExpanded(true);
                suites.insert(testCase.suite, suiteItem);
            }
            parent = suites.value(testCase.suite);
        }
        auto* item = new QTreeWidgetItem(parent);
        item->setText(0, testCase.name);
        item->setData(0, kNameRole, testCase.name);
        item->setData(0, kFileRole, testCase.file);
        item->setData(0, kLineRole, testCase.line);
        item->setText(1, tr("not run"));
        item->setForeground(1, QBrush(QColor(0x75, 0x75, 0x75)));
    }
    passed_ = failed_ = skipped_ = 0;
    elapsedMs_ = 0;
    hasRun_ = false;
    updateSummary();
    rerunFailedButton_->setEnabled(false);
    applyFilter(filterEdit_->text());
}

QTreeWidgetItem* TestExplorer::itemFor(const QString& name) const
{
    QTreeWidgetItemIterator it(tree_);
    for (; *it != nullptr; ++it) {
        if ((*it)->data(0, kNameRole).toString() == name) {
            return *it;
        }
    }
    return nullptr;
}

void TestExplorer::setOutcomes(
    const QList<LightCpp::Plugin::TestOutcome>& outcomes)
{
    passed_ = failed_ = skipped_ = 0;
    elapsedMs_ = 0;
    hasRun_ = true;
    for (const LightCpp::Plugin::TestOutcome& outcome : outcomes) {
        QTreeWidgetItem* item = itemFor(outcome.name);
        if (item == nullptr) {
            item = new QTreeWidgetItem(tree_);
            item->setText(0, outcome.name);
            item->setData(0, kNameRole, outcome.name);
        }
        item->setText(1, statusText(outcome.status));
        item->setForeground(1, QBrush(statusColour(outcome.status)));
        item->setText(2, durationText(outcome.durationMs));
        if (outcome.durationMs > 0) {
            elapsedMs_ += outcome.durationMs;
        }
        if (!outcome.file.isEmpty()) {
            item->setData(0, kFileRole, outcome.file);
            item->setData(0, kLineRole, outcome.line);
        }
        QString tooltip = outcome.message;
        if (outcome.status == LightCpp::Plugin::TestStatus::Failed &&
            !outcome.file.isEmpty()) {
            tooltip = QStringLiteral("%1:%2\n%3")
                          .arg(outcome.file)
                          .arg(outcome.line)
                          .arg(outcome.message);
        }
        item->setToolTip(0, tooltip);
        item->setToolTip(1, tooltip);
        switch (outcome.status) {
        case LightCpp::Plugin::TestStatus::Passed:
            ++passed_;
            break;
        case LightCpp::Plugin::TestStatus::Failed:
            ++failed_;
            break;
        case LightCpp::Plugin::TestStatus::Skipped:
            ++skipped_;
            break;
        case LightCpp::Plugin::TestStatus::Error:
            ++failed_;
            break;
        }
        // A failure is worth seeing without scrolling.
        if (outcome.status == LightCpp::Plugin::TestStatus::Failed) {
            tree_->setCurrentItem(item);
        }
    }
    updateSummary();
    // "Rerun Failed" only means something once something failed.
    rerunFailedButton_->setEnabled(!busy_ && failed_ > 0);
}

void TestExplorer::clearOutcomes()
{
    QTreeWidgetItemIterator it(tree_);
    for (; *it != nullptr; ++it) {
        (*it)->setText(1, QString());
        (*it)->setText(2, QString());
        (*it)->setToolTip(0, QString());
        (*it)->setToolTip(1, QString());
    }
    passed_ = failed_ = skipped_ = 0;
    elapsedMs_ = 0;
    hasRun_ = false;
    updateSummary();
    rerunFailedButton_->setEnabled(false);
}

QList<LightCpp::Plugin::TestCase> TestExplorer::cases() const
{
    QList<LightCpp::Plugin::TestCase> result;
    QTreeWidgetItemIterator it(tree_);
    for (; *it != nullptr; ++it) {
        const QString name = (*it)->data(0, kNameRole).toString();
        if (name.isEmpty()) {
            continue;
        }
        LightCpp::Plugin::TestCase testCase;
        testCase.name = name;
        testCase.file = (*it)->data(0, kFileRole).toString();
        testCase.line = (*it)->data(0, kLineRole).toInt();
        result.append(testCase);
    }
    return result;
}

void TestExplorer::setBusy(bool busy)
{
    busy_ = busy;
    discoverButton_->setEnabled(!busy);
    runAllButton_->setEnabled(!busy);
    rerunButton_->setEnabled(!busy);
    rerunFailedButton_->setEnabled(!busy && failed_ > 0);
    stopButton_->setEnabled(busy);
    frameworkCombo_->setEnabled(!busy);
    executableEdit_->setEnabled(!busy);
    browseButton_->setEnabled(!busy);
    timeoutSpin_->setEnabled(!busy);
    runCaseButton_->setEnabled(!busy && !selectedCase().isEmpty());
}

void TestExplorer::appendLog(const QString& line)
{
    log_->appendPlainText(line);
}

void TestExplorer::clearLog()
{
    log_->clear();
}

QString TestExplorer::logText() const
{
    return log_->toPlainText();
}

void TestExplorer::setCoverage(const LightCpp::Plugin::CoverageReport& report)
{
    if (report.isEmpty()) {
        coverageLabel_->clear();
        coverageLabel_->setToolTip(QString());
        return;
    }
    coverageLabel_->setText(tr("Coverage %1% (%2/%3 lines)")
                                .arg(report.percent(), 0, 'f', 1)
                                .arg(report.totalHit)
                                .arg(report.totalLines));
    QStringList detail;
    detail.reserve(report.files.size());
    for (const LightCpp::Plugin::FileCoverage& file : report.files) {
        detail.append(QStringLiteral("%1: %2%")
                          .arg(QFileInfo(file.path).fileName())
                          .arg(file.percent(), 0, 'f', 0));
    }
    coverageLabel_->setToolTip(detail.join(QLatin1Char('\n')));
}

QString TestExplorer::selectedCase() const
{
    QTreeWidgetItem* item = tree_->currentItem();
    if (item == nullptr) {
        return {};
    }
    return item->data(0, kNameRole).toString();
}

void TestExplorer::applyFilter(const QString& text)
{
    const QString needle = text.trimmed();
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        QTreeWidgetItem* top = tree_->topLevelItem(i);
        if (top->childCount() > 0) {
            int visible = 0;
            for (int j = 0; j < top->childCount(); ++j) {
                QTreeWidgetItem* child = top->child(j);
                const bool match =
                    needle.isEmpty() ||
                    child->text(0).contains(needle, Qt::CaseInsensitive);
                child->setHidden(!match);
                visible += match ? 1 : 0;
            }
            top->setHidden(visible == 0);
        } else {
            top->setHidden(!needle.isEmpty() &&
                           !top->text(0).contains(needle, Qt::CaseInsensitive));
        }
    }
}

void TestExplorer::updateSummary()
{
    if (!hasRun_) {
        summaryLabel_->setText(
            tree_->topLevelItemCount() == 0
                ? tr("No tests discovered yet.")
                : tr("%1 case(s) — not run").arg(cases().size()));
        return;
    }
    QString text = tr("%1 passed").arg(passed_);
    if (failed_ > 0) {
        text += tr(", %1 failed").arg(failed_);
    }
    if (skipped_ > 0) {
        text += tr(", %1 skipped").arg(skipped_);
    }
    if (elapsedMs_ > 0) {
        text += tr(" — %1").arg(durationText(elapsedMs_));
    }
    summaryLabel_->setText(text);
}

void TestExplorer::onItemActivated(QTreeWidgetItem* item)
{
    if (item == nullptr) {
        return;
    }
    const QString file = item->data(0, kFileRole).toString();
    if (file.isEmpty()) {
        return;
    }
    emit caseActivated(file, item->data(0, kLineRole).toInt());
}

}  // namespace LightCpp::App
