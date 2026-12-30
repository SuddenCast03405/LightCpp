// TestExplorerTests — the Tests panel, without a framework or a process.
//
// The widget's job is to show what the controller reported and to emit what
// the user asked for, so the tests can drive both halves directly: setCases /
// setOutcomes for the first, button clicks and signal counters for the second.
// What is worth pinning is the mapping — a failure row must carry the file it
// jumps to, a suite row must not be selectable ("Run Selected" on a heading
// would run nothing), and the filter must not hide the suite of a match.

#include "LightCpp/App/TestExplorer.hpp"

#include <gtest/gtest.h>

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTreeWidget>

using LightCpp::App::TestExplorer;
using LightCpp::Plugin::CoverageReport;
using LightCpp::Plugin::FileCoverage;
using LightCpp::Plugin::TestCase;
using LightCpp::Plugin::TestOutcome;
using LightCpp::Plugin::TestStatus;

namespace {

TestCase makeCase(const QString& suite, const QString& name)
{
    TestCase testCase;
    testCase.suite = suite;
    testCase.name = name;
    return testCase;
}

TestOutcome makeOutcome(const QString& name, TestStatus status)
{
    TestOutcome outcome;
    outcome.name = name;
    outcome.status = status;
    outcome.durationMs = 5;
    return outcome;
}

QTreeWidget* treeOf(TestExplorer& explorer)
{
    return explorer.findChild<QTreeWidget*>(QStringLiteral("testTree"));
}

}  // namespace

TEST(TestExplorerTest, FrameworksFillTheComboAndSelectionRoundTrips)
{
    TestExplorer explorer;
    explorer.setFrameworks({{QStringLiteral("gtest"), QStringLiteral("GoogleTest")},
                            {QStringLiteral("ctest"), QStringLiteral("CTest")}});
    EXPECT_EQ(explorer.currentFramework(), QStringLiteral("gtest"));

    explorer.setCurrentFramework(QStringLiteral("ctest"));
    EXPECT_EQ(explorer.currentFramework(), QStringLiteral("ctest"));

    // An unknown id (a disabled plugin) must not clear the selection.
    explorer.setCurrentFramework(QStringLiteral("catch2"));
    EXPECT_EQ(explorer.currentFramework(), QStringLiteral("ctest"));
}

TEST(TestExplorerTest, ThePresetRowAppearsOnlyWhenTheBuildTreeHasPresets)
{
    TestExplorer explorer;
    auto* row = explorer.findChild<QWidget*>(QStringLiteral("testRunOptionsRow"));
    auto* combo = explorer.findChild<QComboBox*>(QStringLiteral("testPresetCombo"));
    ASSERT_NE(row, nullptr);
    ASSERT_NE(combo, nullptr);
    // A binary project has no CMakePresets.json, and a control that can only
    // say "none" is noise in a 260 px sidebar.
    EXPECT_FALSE(row->isVisibleTo(&explorer));
    EXPECT_TRUE(explorer.currentPreset().isEmpty());

    explorer.setRunPresets({QStringLiteral("fast"), QStringLiteral("ci")});
    EXPECT_TRUE(row->isVisibleTo(&explorer));
    EXPECT_EQ(combo->count(), 3);  // "(no preset)" + the two from the file
    EXPECT_TRUE(explorer.currentPreset().isEmpty());

    combo->setCurrentIndex(combo->findData(QStringLiteral("ci")));
    EXPECT_EQ(explorer.currentPreset(), QStringLiteral("ci"));

    // Reading the presets again keeps the selection instead of resetting it
    // to "no preset" every time the executable field is edited.
    explorer.setRunPresets({QStringLiteral("fast"), QStringLiteral("ci")});
    EXPECT_EQ(explorer.currentPreset(), QStringLiteral("ci"));

    explorer.setRunPresets({});
    EXPECT_FALSE(row->isVisibleTo(&explorer));
    EXPECT_TRUE(explorer.currentPreset().isEmpty());
}

TEST(TestExplorerTest, TheJobCountReportsZeroAsTheSerialDefault)
{
    TestExplorer explorer;
    auto* spin = explorer.findChild<QSpinBox*>(QStringLiteral("testJobsSpin"));
    ASSERT_NE(spin, nullptr);
    EXPECT_EQ(explorer.parallelJobs(), 0);
    explorer.setParallelJobs(8);
    EXPECT_EQ(explorer.parallelJobs(), 8);
    // Negative input is "no preference", not a negative -j.
    explorer.setParallelJobs(-2);
    EXPECT_EQ(explorer.parallelJobs(), 0);
}

TEST(TestExplorerTest, ThePresetAndJobCountAnnounceThemselves)
{
    TestExplorer explorer;
    explorer.setRunPresets({QStringLiteral("fast")});
    int changes = 0;
    QObject::connect(&explorer, &TestExplorer::runOptionsChanged, [&changes] {
        ++changes;
    });
    auto* combo = explorer.findChild<QComboBox*>(QStringLiteral("testPresetCombo"));
    ASSERT_NE(combo, nullptr);
    combo->setCurrentIndex(combo->findData(QStringLiteral("fast")));
    EXPECT_EQ(changes, 1);
    explorer.setParallelJobs(4);
    // setParallelJobs() is the programmatic path: it must not look like a
    // user edit, or restoring a setup would announce a change it did not make.
    EXPECT_EQ(changes, 1);
    auto* spin = explorer.findChild<QSpinBox*>(QStringLiteral("testJobsSpin"));
    ASSERT_NE(spin, nullptr);
    spin->setValue(2);
    EXPECT_EQ(changes, 2);
}

TEST(TestExplorerTest, CasesAreGroupedUnderTheirSuite)
{
    TestExplorer explorer;
    explorer.setCases({makeCase(QStringLiteral("Math"), QStringLiteral("Math.Adds")),
                       makeCase(QStringLiteral("Math"), QStringLiteral("Math.Divides")),
                       makeCase(QString(), QStringLiteral("loose"))});

    QTreeWidget* tree = treeOf(explorer);
    ASSERT_NE(tree, nullptr);
    ASSERT_EQ(tree->topLevelItemCount(), 2);
    EXPECT_EQ(tree->topLevelItem(0)->text(0), QStringLiteral("Math"));
    EXPECT_EQ(tree->topLevelItem(0)->childCount(), 2);
    EXPECT_EQ(tree->topLevelItem(1)->text(0), QStringLiteral("loose"));

    // The suite heading is not a case: selecting it must not offer a run.
    EXPECT_FALSE(tree->topLevelItem(0)->flags() & Qt::ItemIsSelectable);

    const QList<TestCase> roundTrip = explorer.cases();
    ASSERT_EQ(roundTrip.size(), 3);
    EXPECT_EQ(roundTrip.at(1).name, QStringLiteral("Math.Divides"));
}

TEST(TestExplorerTest, OutcomesLandOnTheirRowAndCarryTheFailureLocation)
{
    TestExplorer explorer;
    explorer.setCases({makeCase(QStringLiteral("Math"), QStringLiteral("Math.Adds")),
                       makeCase(QStringLiteral("Math"), QStringLiteral("Math.Divides"))});

    TestOutcome failure = makeOutcome(QStringLiteral("Math.Divides"), TestStatus::Failed);
    failure.file = QStringLiteral("/src/math_test.cpp");
    failure.line = 14;
    failure.message = QStringLiteral("Expected equality");
    explorer.setOutcomes({makeOutcome(QStringLiteral("Math.Adds"), TestStatus::Passed),
                          failure});

    QTreeWidget* tree = treeOf(explorer);
    QTreeWidgetItem* row = tree->topLevelItem(0)->child(1);
    EXPECT_EQ(row->text(1), QStringLiteral("Failed"));
    EXPECT_EQ(row->text(2), QStringLiteral("5 ms"));
    // The jump target survives on the item — that is what double-click uses.
    EXPECT_EQ(row->data(0, Qt::UserRole + 1).toString(),
              QStringLiteral("/src/math_test.cpp"));
    EXPECT_EQ(row->data(0, Qt::UserRole + 2).toInt(), 14);

    auto* summary = explorer.findChild<QLabel*>(QStringLiteral("testSummary"));
    ASSERT_NE(summary, nullptr);
    EXPECT_NE(summary->text().indexOf(QStringLiteral("1 passed")), -1);
    EXPECT_NE(summary->text().indexOf(QStringLiteral("1 failed")), -1);
}

TEST(TestExplorerTest, AnOutcomeTheDiscoveryNeverPrintedIsStillShown)
{
    // A binary that cannot list itself runs as one row; the panel must not
    // silently drop a result just because the tree was empty.
    TestExplorer explorer;
    explorer.setCases({});
    TestOutcome outcome = makeOutcome(QStringLiteral("(whole run)"), TestStatus::Failed);
    outcome.message = QStringLiteral("the test binary crashed");
    explorer.setOutcomes({outcome});

    QTreeWidget* tree = treeOf(explorer);
    ASSERT_EQ(tree->topLevelItemCount(), 1);
    EXPECT_EQ(tree->topLevelItem(0)->text(0), QStringLiteral("(whole run)"));
    EXPECT_EQ(tree->topLevelItem(0)->text(1), QStringLiteral("Failed"));
}

TEST(TestExplorerTest, TheFilterHidesNonMatchingCasesButKeepsTheSuite)
{
    TestExplorer explorer;
    explorer.setCases({makeCase(QStringLiteral("Math"), QStringLiteral("Math.Adds")),
                       makeCase(QStringLiteral("Math"), QStringLiteral("Math.Divides"))});

    auto* filter = explorer.findChild<QLineEdit*>(QStringLiteral("testFilterEdit"));
    ASSERT_NE(filter, nullptr);
    filter->setText(QStringLiteral("div"));

    QTreeWidget* tree = treeOf(explorer);
    QTreeWidgetItem* suite = tree->topLevelItem(0);
    EXPECT_FALSE(suite->isHidden());
    EXPECT_TRUE(suite->child(0)->isHidden());
    EXPECT_FALSE(suite->child(1)->isHidden());

    // A filter that matches nothing hides the suite too, rather than leaving
    // an empty heading behind.
    filter->setText(QStringLiteral("zzz"));
    EXPECT_TRUE(suite->isHidden());
}

TEST(TestExplorerTest, TheRunButtonsEmitAndGoDarkWhileBusy)
{
    TestExplorer explorer;
    int runAll = 0;
    int stop = 0;
    int discover = 0;
    QObject::connect(&explorer, &TestExplorer::runAllRequested,
                     [&runAll] { ++runAll; });
    QObject::connect(&explorer, &TestExplorer::stopRequested, [&stop] { ++stop; });
    QObject::connect(&explorer, &TestExplorer::discoverRequested,
                     [&discover] { ++discover; });

    auto* runButton = explorer.findChild<QPushButton*>(QStringLiteral("testRunAllButton"));
    auto* stopButton = explorer.findChild<QPushButton*>(QStringLiteral("testStopButton"));
    auto* discoverButton =
        explorer.findChild<QPushButton*>(QStringLiteral("testDiscoverButton"));
    ASSERT_NE(runButton, nullptr);
    ASSERT_NE(stopButton, nullptr);
    ASSERT_NE(discoverButton, nullptr);

    runButton->click();
    discoverButton->click();
    EXPECT_EQ(runAll, 1);
    EXPECT_EQ(discover, 1);
    // Stop is meaningless while nothing runs, so it starts disabled.
    stopButton->click();
    EXPECT_EQ(stop, 0);

    explorer.setBusy(true);
    EXPECT_FALSE(runButton->isEnabled());
    EXPECT_TRUE(stopButton->isEnabled());
    stopButton->click();
    EXPECT_EQ(stop, 1);
}

TEST(TestExplorerTest, RerunFailedOnlyComesAliveAfterAFailure)
{
    // The button asks a different question from "Rerun": only what broke. It
    // is meaningless before a run and after a green one, and clicking it must
    // not be possible then — a disabled button is the honest state.
    TestExplorer explorer;
    explorer.setCases({makeCase(QString(), QStringLiteral("Math.Adds")),
                       makeCase(QString(), QStringLiteral("Math.Divides"))});

    int requested = 0;
    QObject::connect(&explorer, &TestExplorer::rerunFailedRequested,
                     [&requested] { ++requested; });

    auto* button =
        explorer.findChild<QPushButton*>(QStringLiteral("testRerunFailedButton"));
    ASSERT_NE(button, nullptr);
    EXPECT_FALSE(button->isEnabled());

    explorer.setOutcomes({makeOutcome(QStringLiteral("Math.Adds"),
                                      TestStatus::Passed),
                          makeOutcome(QStringLiteral("Math.Divides"),
                                      TestStatus::Passed)});
    EXPECT_FALSE(button->isEnabled());

    explorer.setOutcomes({makeOutcome(QStringLiteral("Math.Divides"),
                                      TestStatus::Failed)});
    EXPECT_TRUE(button->isEnabled());
    button->click();
    EXPECT_EQ(requested, 1);

    // A discovery puts the tree back to "not run", so there is nothing to
    // re-run any more.
    explorer.clearOutcomes();
    EXPECT_FALSE(button->isEnabled());
}

TEST(TestExplorerTest, DoubleClickingAFailureAsksForItsSourceLine)
{
    TestExplorer explorer;
    explorer.setCases({makeCase(QString(), QStringLiteral("Math.Divides"))});
    TestOutcome failure = makeOutcome(QStringLiteral("Math.Divides"), TestStatus::Failed);
    failure.file = QStringLiteral("/src/math_test.cpp");
    failure.line = 14;
    explorer.setOutcomes({failure});

    QString openedFile;
    int openedLine = 0;
    QObject::connect(&explorer, &TestExplorer::caseActivated,
                     [&openedFile, &openedLine](const QString& file, int line) {
                         openedFile = file;
                         openedLine = line;
                     });

    QTreeWidget* tree = treeOf(explorer);
    QTreeWidgetItem* row = tree->topLevelItem(0);
    ASSERT_TRUE(QMetaObject::invokeMethod(tree, "itemDoubleClicked",
                                          Q_ARG(QTreeWidgetItem*, row),
                                          Q_ARG(int, 0)));
    EXPECT_EQ(openedFile, QStringLiteral("/src/math_test.cpp"));
    EXPECT_EQ(openedLine, 14);
}

TEST(TestExplorerTest, ACoverageReportBecomesASummaryLine)
{
    TestExplorer explorer;
    CoverageReport report;
    report.format = QStringLiteral("lcov");
    report.totalLines = 10;
    report.totalHit = 7;
    FileCoverage file;
    file.path = QStringLiteral("/src/math.cpp");
    file.linesFound = 10;
    file.linesHit = 7;
    report.files.append(file);

    explorer.setCoverage(report);
    auto* label = explorer.findChild<QLabel*>(QStringLiteral("testCoverage"));
    ASSERT_NE(label, nullptr);
    EXPECT_NE(label->text().indexOf(QStringLiteral("70.0%")), -1);
    EXPECT_NE(label->text().indexOf(QStringLiteral("7/10")), -1);
    // The per-file breakdown is the tooltip, not more columns.
    EXPECT_NE(label->toolTip().indexOf(QStringLiteral("math.cpp")), -1);

    explorer.setCoverage(CoverageReport{});
    EXPECT_TRUE(label->text().isEmpty());
}

TEST(TestExplorerTest, TheTimeoutIsAUserControlNotAConstant)
{
    TestExplorer explorer;
    EXPECT_EQ(explorer.timeoutMs(), 120000);

    auto* spin = explorer.findChild<QSpinBox*>(QStringLiteral("testTimeoutSpin"));
    ASSERT_NE(spin, nullptr);

    int changes = 0;
    QObject::connect(&explorer, &TestExplorer::setupChanged, [&changes] { ++changes; });
    spin->setValue(5);
    EXPECT_EQ(explorer.timeoutMs(), 5000);
    EXPECT_EQ(changes, 1);

    explorer.setTimeoutMs(30000);
    EXPECT_EQ(spin->value(), 30);
}

TEST(TestExplorerTest, LogKeepsTheTranscriptAndCanBeCleared)
{
    TestExplorer explorer;
    explorer.appendLog(QStringLiteral("[ RUN      ] Math.Adds"));
    explorer.appendLog(QStringLiteral("[       OK ] Math.Adds"));
    EXPECT_EQ(explorer.logText().count(QLatin1Char('\n')), 1);
    explorer.clearLog();
    EXPECT_TRUE(explorer.logText().isEmpty());
}

// Regression: restoring the saved setup field by field emitted setupChanged
// after the first setter, and the handler that persists the panel wrote the
// still-empty executable over the value that had just been read. The path
// then lasted exactly one launch. restoreSetup() must announce the finished
// state once, and a listener must never observe a half-restored panel.
TEST(TestExplorerTest, RestoringTheSetupNeverAnnouncesAPartialState)
{
    TestExplorer explorer;
    explorer.setFrameworks(
        {{QStringLiteral("gtest"), QStringLiteral("GoogleTest")},
         {QStringLiteral("ctest"), QStringLiteral("CTest")}});

    QStringList seenFramework;
    QStringList seenExecutable;
    QObject::connect(&explorer, &TestExplorer::setupChanged, [&] {
        seenFramework.append(explorer.currentFramework());
        seenExecutable.append(explorer.executable());
    });

    explorer.restoreSetup(QStringLiteral("ctest"),
                          QStringLiteral("/tmp/b2/tests/LightCppAppTests"),
                          30000);

    EXPECT_EQ(explorer.currentFramework(), QStringLiteral("ctest"));
    EXPECT_EQ(explorer.executable(), QStringLiteral("/tmp/b2/tests/LightCppAppTests"));
    EXPECT_EQ(explorer.timeoutMs(), 30000);

    // Exactly one notification, and it already carries every restored value.
    ASSERT_EQ(seenFramework.size(), 1);
    ASSERT_EQ(seenExecutable.size(), 1);
    EXPECT_EQ(seenFramework.first(), QStringLiteral("ctest"));
    EXPECT_EQ(seenExecutable.first(), QStringLiteral("/tmp/b2/tests/LightCppAppTests"));
}

TEST(TestExplorerTest, RestoreAcceptsAnEmptyExecutableWithoutLosingTheFramework)
{
    // A first launch has nothing saved: the panel opens on its defaults and
    // must not turn that into a "no adapter" state.
    TestExplorer explorer;
    explorer.setFrameworks({{QStringLiteral("gtest"), QStringLiteral("GoogleTest")}});
    explorer.restoreSetup(QString(), QString(), 0);
    EXPECT_EQ(explorer.currentFramework(), QStringLiteral("gtest"));
    EXPECT_TRUE(explorer.executable().isEmpty());
    EXPECT_EQ(explorer.timeoutMs(), 120000);
}

// Regression: at sidebar width the five action buttons used to sit on one
// row and were cut to "Run Selec…" / "St…", and the setup row clipped the
// path. Two setup rows plus a two-column action grid must fit 226 px.
TEST(TestExplorerTest, SidebarWidthFitsEveryControlWithoutClipping)
{
    TestExplorer explorer;
    explorer.setFrameworks({{QStringLiteral("gtest"), QStringLiteral("GoogleTest")}});
    explorer.setCases({makeCase(QStringLiteral("Math"),
                                QStringLiteral("Math.Adds"))});
    explorer.setFixedWidth(226);
    explorer.resize(226, 600);
    explorer.show();
    QApplication::processEvents();

    EXPECT_EQ(explorer.width(), 226);
    for (QPushButton* button : explorer.findChildren<QPushButton*>()) {
        if (button->objectName() == QLatin1String("testBrowseButton")) {
            continue;  // deliberately a 32 px "..." button
        }
        EXPECT_TRUE(button->isVisible());
        EXPECT_GE(button->width(), button->sizeHint().width())
            << button->text().toStdString();
        EXPECT_LE(button->mapTo(&explorer, QPoint(button->width(), 0)).x(),
                  explorer.width())
            << button->text().toStdString();
    }
    auto* combo = explorer.findChild<QComboBox*>(
        QStringLiteral("testFrameworkCombo"));
    ASSERT_NE(combo, nullptr);
    EXPECT_GE(combo->width(), combo->sizeHint().width());
    auto* spin = explorer.findChild<QSpinBox*>(
        QStringLiteral("testTimeoutSpin"));
    ASSERT_NE(spin, nullptr);
    EXPECT_GE(spin->width(), spin->sizeHint().width());
}
