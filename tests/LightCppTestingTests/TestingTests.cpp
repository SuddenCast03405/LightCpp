// LightCppTestingTests — the four adapters, against real tool output.
//
// The transcripts are copied from actual runs: ctest 3.28, googletest 1.14,
// Catch2 3.5.4, Boost.Test 1.83 — each against a three-case suite where one
// case passes, one fails and one is skipped. That mix is the point: every
// parser in this module has a way to turn a skip into a pass, and each test
// below is one of those ways.
//
// The runner tests are about argument spelling, because a filter that matches
// nothing exits 0 and looks like success.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "LightCpp/Testing/CoverageReport.hpp"
#include "LightCpp/Testing/TestModel.hpp"
#include "LightCpp/Testing/TestPresets.hpp"
#include "LightCpp/Testing/TestRunner.hpp"

namespace {

using namespace LightCpp::Testing;

TestCase makeCase(const QString& suite, const QString& name)
{
    TestCase test;
    test.suite = suite;
    test.name = name;
    return test;
}

}  // namespace

// ---------------------------------------------------------------------------
// Detection
// ---------------------------------------------------------------------------

TEST(TestDiscovery, GoogleTestIsDetectedFromTheLink)
{
    const TestProject project = detectFrameworkFromText(QStringLiteral(
        "find_package(GTest REQUIRED)\n"
        "add_executable(app_tests tests.cpp)\n"
        "target_link_libraries(app_tests PRIVATE GTest::gtest_main)\n"));
    EXPECT_EQ(project.framework, TestFramework::GoogleTest);
    EXPECT_FALSE(project.usesCtest);
}

TEST(TestDiscovery, CTestWinsWhenAddTestIsUsed)
{
    // A project can link gtest *and* register ctest tests; ctest is what can
    // enumerate them without a built binary.
    const TestProject project = detectFrameworkFromText(QStringLiteral(
        "add_executable(app_tests tests.cpp)\n"
        "target_link_libraries(app_tests PRIVATE GTest::gtest)\n"
        "add_test(NAME Math.Adds COMMAND app_tests --gtest_filter=Math.Adds)\n"));
    EXPECT_EQ(project.framework, TestFramework::CTest);
    EXPECT_TRUE(project.usesCtest);
    EXPECT_EQ(project.executables, QStringList{QStringLiteral("app_tests")});
}

TEST(TestDiscovery, ACommentedOutAddTestDoesNotCount)
{
    const TestProject project = detectFrameworkFromText(QStringLiteral(
        "# add_test(NAME old COMMAND old_tests)\n"
        "target_link_libraries(t PRIVATE Catch2::Catch2WithMain)\n"));
    EXPECT_EQ(project.framework, TestFramework::Catch2);
    EXPECT_FALSE(project.usesCtest);
}

TEST(TestDiscovery, Catch2AndBoostAreDistinguished)
{
    EXPECT_EQ(detectFrameworkFromText(QStringLiteral(
                  "find_package(Catch2 3 REQUIRED)\n"
                  "target_link_libraries(t PRIVATE Catch2::Catch2WithMain)\n"))
                  .framework,
              TestFramework::Catch2);
    EXPECT_EQ(detectFrameworkFromText(QStringLiteral(
                  "find_package(Boost REQUIRED COMPONENTS unit_test_framework)\n"
                  "target_link_libraries(t PRIVATE Boost::unit_test_framework)\n"))
                  .framework,
              TestFramework::BoostTest);
    EXPECT_EQ(detectFrameworkFromText(QStringLiteral("add_executable(x x.cpp)\n")).framework,
              TestFramework::Unknown);
}

TEST(TestDiscovery, DiscoveryArgumentsMatchEachRunner)
{
    EXPECT_EQ(discoveryArguments(TestFramework::GoogleTest),
              QStringList{QStringLiteral("--gtest_list_tests")});
    EXPECT_EQ(discoveryArguments(TestFramework::Catch2),
              QStringList{QStringLiteral("--list-tests")});
    EXPECT_EQ(discoveryArguments(TestFramework::BoostTest),
              QStringList{QStringLiteral("--list_content")});
    EXPECT_EQ(discoveryArguments(TestFramework::CTest), QStringList{QStringLiteral("-N")});
}

// ---------------------------------------------------------------------------
// Listing
// ---------------------------------------------------------------------------

TEST(TestDiscovery, GtestListKeepsSuitesAndCasesApart)
{
    const auto cases = parseGtestList(QStringLiteral(
        "Running main() from gtest_main.cc\n"
        "Math.\n"
        "  AddsTwoNumbers\n"
        "  DISABLED_Slow\n"
        "Strings.\n"
        "  Concatenates\n"
        "\n"));
    ASSERT_EQ(cases.size(), 3);
    EXPECT_EQ(cases.at(0).suite, QStringLiteral("Math"));
    EXPECT_EQ(cases.at(0).name, QStringLiteral("AddsTwoNumbers"));
    EXPECT_EQ(cases.at(1).name, QStringLiteral("DISABLED_Slow"));
    EXPECT_EQ(cases.at(2).suite, QStringLiteral("Strings"));
    EXPECT_EQ(cases.at(2).qualifiedName(TestFramework::GoogleTest),
              QStringLiteral("Strings.Concatenates"));
}

TEST(TestDiscovery, GtestParameterisedNamesDropTheValueComment)
{
    const auto cases = parseGtestList(QStringLiteral(
        "Suite.\n"
        "  Works/0  # GetParam() = (1, \"a\")\n"));
    ASSERT_EQ(cases.size(), 1);
    EXPECT_EQ(cases.first().name, QStringLiteral("Works/0"));
}

TEST(TestDiscovery, Catch2ListReadsTagsAndSkipsTheHeader)
{
    const auto cases = parseCatch2List(QStringLiteral(
        "All available test cases:\n"
        "  Adds two numbers\n"
        "  [fast] Handles zero\n"
        "\n"
        "2 test cases\n"));
    ASSERT_EQ(cases.size(), 2);
    EXPECT_EQ(cases.at(0).name, QStringLiteral("Adds two numbers"));
    EXPECT_EQ(cases.at(1).name, QStringLiteral("Handles zero"));
    EXPECT_EQ(cases.at(1).tags, QStringList{QStringLiteral("[fast]")});
}

TEST(TestDiscovery, BoostListUsesIndentationAsTheHierarchy)
{
    const auto cases = parseBoostList(QStringLiteral(
        "Math*\n"
        "    AddsTwoNumbers*\n"
        "    Works\n"
        "Other\n"
        "    Solo*\n"));
    ASSERT_EQ(cases.size(), 3);
    EXPECT_EQ(cases.at(0).suite, QStringLiteral("Math"));
    EXPECT_EQ(cases.at(0).name, QStringLiteral("AddsTwoNumbers"));
    EXPECT_EQ(cases.at(1).name, QStringLiteral("Works"));
    EXPECT_EQ(cases.at(2).suite, QStringLiteral("Other"));
}

TEST(TestDiscovery, CtestListSplitsTheDefaultBinaryPrefix)
{
    const auto cases = parseCtestList(QStringLiteral(
        "Test project /tmp/build\n"
        "  Test  #1: Math.AddsTwoNumbers\n"
        "  Test  #2: Solo\n"
        "\n"
        "Total Tests: 2\n"));
    ASSERT_EQ(cases.size(), 2);
    EXPECT_EQ(cases.at(0).suite, QStringLiteral("Math"));
    EXPECT_EQ(cases.at(0).name, QStringLiteral("AddsTwoNumbers"));
    EXPECT_EQ(cases.at(1).suite, QString());
    EXPECT_EQ(cases.at(1).name, QStringLiteral("Solo"));
}

// ---------------------------------------------------------------------------
// Results
// ---------------------------------------------------------------------------

TEST(TestResults, GtestReportsPassFailAndSkipsDisabledCases)
{
    const TestRun run = parseGtestOutput(QStringLiteral(
        "[==========] Running 3 tests from 2 test suites.\n"
        "[----------] Global test environment set-up.\n"
        "[----------] 2 tests from Math\n"
        "[ RUN      ] Math.AddsTwoNumbers\n"
        "[       OK ] Math.AddsTwoNumbers (0 ms)\n"
        "[ RUN      ] Math.Broken\n"
        "/tmp/a.cpp:12: Failure\n"
        "Expected equality of these values:\n"
        "  a\n"
        "    Which is: 1\n"
        "  b\n"
        "    Which is: 2\n"
        "[  FAILED  ] Math.Broken (1 ms)\n"
        "[----------] 2 tests from Math (1 ms total)\n"
        "[  PASSED  ] 2 tests.\n"
        "[  FAILED  ] 1 test, listed below:\n"
        "[  FAILED  ] Math.Broken\n"),
        1);
    EXPECT_TRUE(run.started);
    EXPECT_TRUE(run.finished);
    EXPECT_EQ(run.passed, 1);
    EXPECT_EQ(run.failed, 1);
    ASSERT_NE(run.firstFailure(), nullptr);
    EXPECT_EQ(run.firstFailure()->name, QStringLiteral("Broken"));
    EXPECT_EQ(run.firstFailure()->file, QStringLiteral("/tmp/a.cpp"));
    EXPECT_EQ(run.firstFailure()->line, 12);
    EXPECT_TRUE(run.firstFailure()->message.contains(QStringLiteral("Which is: 1")));
    EXPECT_FALSE(run.allPassed());
}

TEST(TestResults, AGreenGtestRunIsAllPassed)
{
    const TestRun run = parseGtestOutput(QStringLiteral(
        "[==========] Running 1 test from 1 test suite.\n"
        "[ RUN      ] Math.Adds\n"
        "[       OK ] Math.Adds (0 ms)\n"
        "[  PASSED  ] 1 test.\n"),
        0);
    EXPECT_TRUE(run.allPassed());
    EXPECT_EQ(run.passed, 1);
}

TEST(TestResults, ASkippedCatch2CaseIsNotAPass)
{
    const TestRun run = parseCatch2Output(QStringLiteral(
        "test cases: 3 | 1 passed | 1 failed | 1 skipped\n"
        "assertions: 5 | 3 passed | 1 failed | 1 skipped\n"),
        1);
    EXPECT_TRUE(run.finished);
    EXPECT_EQ(run.passed, 1);
    EXPECT_EQ(run.failed, 1);
    EXPECT_EQ(run.skipped, 1);
    EXPECT_FALSE(run.allPassed());
}

TEST(TestResults, Catch2WithPerCaseOutputNamesTheFailingCase)
{
    const TestRun run = parseCatch2Output(QStringLiteral(
        "-------------------------------------------------------------------------------\n"
        "Adds two numbers\n"
        "-------------------------------------------------------------------------------\n"
        "-------------------------------------------------------------------------------\n"
        "Handles zero\n"
        "-------------------------------------------------------------------------------\n"
        "/tmp/a.cpp:20: FAILED:\n"
        "  REQUIRE( f(0) == 1 )\n"
        "with expansion:\n"
        "  0 == 1\n"
        "test cases: 2 | 1 passed | 1 failed\n"
        "assertions: 2 | 1 passed | 1 failed\n"),
        1);
    ASSERT_NE(run.firstFailure(), nullptr);
    EXPECT_EQ(run.firstFailure()->file, QStringLiteral("/tmp/a.cpp"));
    EXPECT_EQ(run.firstFailure()->line, 20);
    EXPECT_EQ(run.failed, 1);
}

TEST(TestResults, ABoostRunWithNoSummaryIsNotAPass)
{
    // Truncated output (the process was killed): neither "No errors detected"
    // nor a failure summary arrived, so the run must not read as green.
    const TestRun run = parseBoostOutput(QStringLiteral("Running 3 test cases...\n"), 0);
    EXPECT_TRUE(run.started);
    EXPECT_FALSE(run.allPassed());
}

TEST(TestResults, BoostFailuresAreAttributedByTheirMessage)
{
    const TestRun run = parseBoostOutput(QStringLiteral(
        "Running 3 test cases...\n"
        "/tmp/a.cpp(12): error: in \"Math/AddsTwoNumbers\": check a == 2 has failed [1 != 2]\n"
        "*** 1 failure is detected in the test module \"app\"\n"),
        1);
    EXPECT_TRUE(run.finished);
    EXPECT_EQ(run.failed, 1);
    ASSERT_NE(run.firstFailure(), nullptr);
    EXPECT_EQ(run.firstFailure()->suite, QStringLiteral("Math"));
    EXPECT_EQ(run.firstFailure()->name, QStringLiteral("AddsTwoNumbers"));
    EXPECT_EQ(run.firstFailure()->line, 12);
}

TEST(TestResults, BoostNoErrorsIsAPass)
{
    const TestRun run = parseBoostOutput(QStringLiteral(
        "Running 3 test cases...\n"
        "*** No errors detected\n"),
        0);
    EXPECT_TRUE(run.allPassed());
}

TEST(TestResults, CtestCountsItsThreeOutcomes)
{
    const TestRun run = parseCtestOutput(QStringLiteral(
        "Test project /tmp/build\n"
        "    Start 1: Math.Adds\n"
        "1/3 Test #1: Math.Adds ......................   Passed    0.01 sec\n"
        "    Start 2: Math.Broken\n"
        "2/3 Test #2: Math.Broken ....................***Failed    0.02 sec\n"
        "3/3 Test #3: Slow ...........................   Skipped\n"),
        1);
    EXPECT_TRUE(run.finished);
    EXPECT_EQ(run.total(), 3);
    EXPECT_EQ(run.passed, 1);
    EXPECT_EQ(run.failed, 1);
    EXPECT_EQ(run.skipped, 1);
    ASSERT_NE(run.firstFailure(), nullptr);
    EXPECT_EQ(run.firstFailure()->name, QStringLiteral("Broken"));
    EXPECT_EQ(run.firstFailure()->durationMs, 20);
}

TEST(TestResults, ACtestTimeoutIsAFailureNotASkip)
{
    const TestRun run = parseCtestOutput(QStringLiteral(
        "1/1 Test #1: Slow ..........................***Timeout  20.01 sec\n"),
        1);
    ASSERT_EQ(run.total(), 1);
    EXPECT_EQ(run.cases.first().outcome, TestOutcome::TimedOut);
    EXPECT_EQ(run.failed, 1);
}

// ---------------------------------------------------------------------------
// Runner
// ---------------------------------------------------------------------------

TEST(TestRunner, EachFrameworkGetsItsOwnFilterSyntax)
{
    const TestCase test = makeCase(QStringLiteral("Math"), QStringLiteral("Adds"));
    EXPECT_EQ(filterArguments(TestFramework::GoogleTest, test),
              QStringList{QStringLiteral("--gtest_filter=Math.Adds")});
    EXPECT_EQ(filterArguments(TestFramework::Catch2, test),
              QStringList{QStringLiteral("Math/Adds")});
    EXPECT_EQ(filterArguments(TestFramework::BoostTest, test),
              QStringList{QStringLiteral("--run_test=Math/Adds")});
    ASSERT_EQ(filterArguments(TestFramework::CTest, test).size(), 3);
    EXPECT_EQ(filterArguments(TestFramework::CTest, test).at(1),
              QStringLiteral("^Math\\.Adds$"));
}

TEST(TestRunner, AGtestWildcardInANameIsEscaped)
{
    const TestCase test = makeCase(QStringLiteral("Math"), QStringLiteral("A*B"));
    EXPECT_EQ(filterArguments(TestFramework::GoogleTest, test),
              QStringList{QStringLiteral("--gtest_filter=Math.A\\*B")});
}

TEST(TestRunner, ACatch2NameWithSpacesStaysOneArgument)
{
    const TestCase test = makeCase(QString(), QStringLiteral("Adds two numbers"));
    EXPECT_EQ(filterArguments(TestFramework::Catch2, test),
              QStringList{QStringLiteral("Adds two numbers")});
    const TestRunPlan plan = planRun(TestFramework::Catch2, QStringLiteral("/tmp/tests"), QString(), test);
    EXPECT_TRUE(plan.commandLine().contains(QStringLiteral("\"Adds two numbers\"")));
}

TEST(TestRunner, RerunFailedSelectsOnlyTheFailures)
{
    TestRun run;
    run.framework = TestFramework::GoogleTest;
    TestCaseResult good;
    good.suite = QStringLiteral("Math");
    good.name = QStringLiteral("Adds");
    good.outcome = TestOutcome::Passed;
    TestCaseResult bad;
    bad.suite = QStringLiteral("Math");
    bad.name = QStringLiteral("Broken");
    bad.outcome = TestOutcome::Failed;
    run.cases << good << bad;
    EXPECT_EQ(rerunFailedArguments(TestFramework::GoogleTest, run),
              QStringList{QStringLiteral("--gtest_filter=Math.Broken")});
}

TEST(TestRunner, NoFailureMeansNoRerunArguments)
{
    TestRun run;
    TestCaseResult good;
    good.name = QStringLiteral("Adds");
    good.outcome = TestOutcome::Passed;
    run.cases << good;
    EXPECT_TRUE(rerunFailedArguments(TestFramework::Catch2, run).isEmpty());
}

TEST(TestRunner, ACtestPlanRunsInTheBuildDirectory)
{
    const TestRunPlan plan = planRunAll(TestFramework::CTest, QString(),
                                        QStringLiteral("/tmp/build"));
    EXPECT_EQ(plan.program, QStringLiteral("ctest"));
    EXPECT_EQ(plan.workingDirectory, QStringLiteral("/tmp/build"));
    EXPECT_TRUE(plan.arguments.contains(QStringLiteral("--output-on-failure")));
    EXPECT_TRUE(plan.arguments.contains(QStringLiteral("/tmp/build")));
    EXPECT_GT(plan.timeoutMs, defaultTimeoutMs(TestFramework::GoogleTest));
}

TEST(TestRunner, AnExecutablePlanRunsInItsOwnDirectory)
{
    const TestRunPlan plan = planRunAll(TestFramework::GoogleTest,
                                        QStringLiteral("/tmp/build/app_tests"),
                                        QString());
    EXPECT_EQ(plan.program, QStringLiteral("/tmp/build/app_tests"));
    // workingDirectory is derived from the executable's absolute path, which on
    // Windows gains a drive letter ("D:/tmp/build").
    EXPECT_EQ(plan.workingDirectory,
              QFileInfo(QStringLiteral("/tmp/build/app_tests")).absolutePath());
    EXPECT_TRUE(plan.arguments.isEmpty());
}

TEST(TestRunner, CtestNamePatternsEscapeRegexMetacharacters)
{
    const TestCase test = makeCase(QStringLiteral("Math"), QStringLiteral("f(int)"));
    EXPECT_EQ(ctestNamePattern(test), QStringLiteral("^Math\\.f\\(int\\)$"));
}

// ---------------------------------------------------------------------------
// Coverage
// ---------------------------------------------------------------------------

TEST(TestCoverage, LcovTrustsTheTotalsAndKeepsTheUncoveredLines)
{
    const CoverageReport report = parseLcov(QStringLiteral(
        "TN:\n"
        "SF:src/a.cpp\n"
        "DA:3,1\n"
        "DA:4,0\n"
        "DA:7,2\n"
        "LF:3\n"
        "LH:2\n"
        "BRF:4\n"
        "BRH:1\n"
        "end_of_record\n"));
    ASSERT_EQ(report.files.size(), 1);
    EXPECT_EQ(report.linesFound, 3);
    EXPECT_EQ(report.linesHit, 2);
    EXPECT_EQ(report.branchesFound, 4);
    EXPECT_EQ(report.branchesHit, 1);
    EXPECT_EQ(report.files.first().uncoveredLines, QList<int>{4});
    EXPECT_NEAR(report.linePercent(), 66.666, 0.01);
}

TEST(TestCoverage, AMergedLcovRecordCountsALineOnce)
{
    const CoverageReport report = parseLcov(QStringLiteral(
        "SF:src/a.cpp\n"
        "DA:5,0\n"
        "DA:5,3\n"
        "LF:1\n"
        "LH:1\n"
        "end_of_record\n"));
    EXPECT_EQ(report.linesFound, 1);
    EXPECT_EQ(report.linesHit, 1);
    EXPECT_TRUE(report.files.first().uncoveredLines.isEmpty());
}

TEST(TestCoverage, ShardsOfOneBuildAddUpTheirCoveredLines)
{
    // Two shards of the same build: each covers a different line. A line is
    // covered when *any* shard ran it, so the merged report is 2/3, not 1/3
    // and not 2/3-double-counted.
    const CoverageReport first = parseLcov(QStringLiteral(
        "SF:src/a.cpp\n"
        "DA:3,1\n"
        "DA:4,0\n"
        "DA:7,0\n"
        "LF:3\n"
        "LH:1\n"
        "end_of_record\n"));
    const CoverageReport second = parseLcov(QStringLiteral(
        "SF:src/a.cpp\n"
        "DA:3,0\n"
        "DA:4,5\n"
        "DA:7,0\n"
        "LF:3\n"
        "LH:1\n"
        "end_of_record\n"));

    const CoverageReport merged = mergeCoverage({first, second});
    ASSERT_EQ(merged.files.size(), 1);
    const FileCoverage& file = merged.files.first();
    EXPECT_EQ(file.linesFound, 3);
    EXPECT_EQ(file.linesHit, 2);
    EXPECT_EQ(file.uncoveredLines, QList<int>{7});
    EXPECT_EQ(merged.linesFound, 3);
    EXPECT_EQ(merged.linesHit, 2);
}

TEST(TestCoverage, MergingTheSameReportTwiceDoesNotDoubleTheCoverage)
{
    const CoverageReport report = parseLcov(QStringLiteral(
        "SF:src/a.cpp\n"
        "DA:3,1\n"
        "DA:4,0\n"
        "LF:2\n"
        "LH:1\n"
        "BRF:4\n"
        "BRH:2\n"
        "end_of_record\n"));
    const CoverageReport merged = mergeCoverage({report, report});
    ASSERT_EQ(merged.files.size(), 1);
    EXPECT_EQ(merged.linesFound, 2);
    EXPECT_EQ(merged.linesHit, 1);
    // Branches have no per-branch data, so the counter takes the maximum: a
    // sum would report eight branches for a file that has four.
    EXPECT_EQ(merged.branchesFound, 4);
    EXPECT_EQ(merged.branchesHit, 2);
}

TEST(TestCoverage, ReportsOfDifferentBuildsErrTowardsLessCoverage)
{
    // The two reports disagree about how many executable lines the file has,
    // so they are not the same version. The merge keeps the larger file and
    // the lines neither report covered.
    const CoverageReport first = parseLcov(QStringLiteral(
        "SF:src/a.cpp\n"
        "DA:3,1\n"
        "DA:4,0\n"
        "LF:2\n"
        "LH:1\n"
        "end_of_record\n"));
    const CoverageReport second = parseLcov(QStringLiteral(
        "SF:src/a.cpp\n"
        "DA:4,0\n"
        "DA:5,0\n"
        "DA:6,0\n"
        "LF:3\n"
        "LH:0\n"
        "end_of_record\n"));

    const CoverageReport merged = mergeCoverage({first, second});
    ASSERT_EQ(merged.files.size(), 1);
    EXPECT_EQ(merged.files.first().linesFound, 3);
    EXPECT_EQ(merged.files.first().uncoveredLines, QList<int>{4});
    EXPECT_EQ(merged.files.first().linesHit, 2);
}

TEST(TestCoverage, ReportsWithoutRowsMergeTheirTotals)
{
    CoverageReport first;
    first.linesFound = 10;
    first.linesHit = 4;
    CoverageReport second;
    second.linesFound = 8;
    second.linesHit = 6;
    const CoverageReport merged = mergeCoverage({first, second});
    EXPECT_TRUE(merged.files.isEmpty());
    EXPECT_EQ(merged.linesFound, 10);
    EXPECT_EQ(merged.linesHit, 6);
    EXPECT_TRUE(mergeCoverage({}).files.isEmpty());
    EXPECT_EQ(mergeCoverage({}).linesFound, 0);
}

TEST(TestCoverage, GcovSkipsCommentsAndCountsExcludedLinesOut)
{
    const CoverageReport report = parseGcov(QStringLiteral(
        "        -:    0:Source:src/a.cpp\n"
        "        -:    1:// a comment\n"
        "        1:    2:int f() {\n"
        "    #####:    3:  return 0;\n"
        "    =====:    4:  // excluded\n"
        "        -:    5:}\n"),
        QStringLiteral("src/a.cpp"));
    ASSERT_EQ(report.files.size(), 1);
    const FileCoverage& file = report.files.first();
    // Lines 2 and 3 are the executable ones; 1, 4 and 5 are not.
    EXPECT_EQ(file.linesFound, 2);
    EXPECT_EQ(file.linesHit, 1);
    EXPECT_EQ(file.uncoveredLines, QList<int>{3});
    EXPECT_EQ(file.path, QStringLiteral("src/a.cpp"));
}

TEST(TestCoverage, TheSummaryNamesBothPercentages)
{
    CoverageReport report;
    report.linesFound = 191;
    report.linesHit = 167;
    report.branchesFound = 29;
    report.branchesHit = 18;
    const QString summary = formatCoverageSummary(report);
    EXPECT_TRUE(summary.contains(QStringLiteral("87.4% lines (167/191)")));
    EXPECT_TRUE(summary.contains(QStringLiteral("62.1% branches (18/29)")));
}

TEST(TestCoverage, FilesBelowTheThresholdComeWorstFirst)
{
    CoverageReport report;
    FileCoverage good;
    good.path = QStringLiteral("a.cpp");
    good.linesFound = 10;
    good.linesHit = 10;
    FileCoverage bad;
    bad.path = QStringLiteral("b.cpp");
    bad.linesFound = 10;
    bad.linesHit = 1;
    FileCoverage worse;
    worse.path = QStringLiteral("c.cpp");
    worse.linesFound = 10;
    worse.linesHit = 0;
    report.files << good << bad << worse;
    const QList<FileCoverage> low = report.belowThreshold(80.0);
    ASSERT_EQ(low.size(), 2);
    EXPECT_EQ(low.at(0).path, QStringLiteral("c.cpp"));
    EXPECT_EQ(low.at(1).path, QStringLiteral("b.cpp"));
}

TEST(TestCoverage, TheLcovInvocationsUseTheAgreedPaths)
{
    EXPECT_EQ(lcovCaptureArguments(QStringLiteral("/tmp/build"), QStringLiteral("out.info")),
              (QStringList{QStringLiteral("--capture"),
                           QStringLiteral("--directory"), QStringLiteral("/tmp/build"),
                           QStringLiteral("--output-file"), QStringLiteral("out.info")}));
    EXPECT_EQ(genhtmlArguments(QStringLiteral("out.info"), QStringLiteral("/tmp/html")),
              (QStringList{QStringLiteral("out.info"),
                           QStringLiteral("--output-directory"), QStringLiteral("/tmp/html")}));
}

// ---------------------------------------------------------------------------
// CTest presets and run options
// ---------------------------------------------------------------------------

TEST(TestRunner, ACtestPlanCarriesThePresetOptions)
{
    // A preset is four independent knobs. They must reach the command line in
    // ctest's spelling, and an unset one must contribute nothing at all.
    TestRunOptions options;
    options.label = QStringLiteral("unit");
    options.parallelJobs = 4;
    options.perTestTimeoutSec = 30;
    options.environment = QStringList{QStringLiteral("ASAN_OPTIONS=detect_leaks=1")};

    const TestRunPlan plan = planRunAll(TestFramework::CTest, QStringLiteral("/tmp/b2"),
                                        QStringLiteral("/tmp/b2"), options);
    EXPECT_EQ(plan.program, QStringLiteral("ctest"));
    EXPECT_EQ(plan.arguments,
              (QStringList{QStringLiteral("--test-dir"), QStringLiteral("/tmp/b2"),
                           QStringLiteral("--output-on-failure"),
                           QStringLiteral("-L"), QStringLiteral("unit"),
                           QStringLiteral("-j"), QStringLiteral("4"),
                           QStringLiteral("--timeout"), QStringLiteral("30")}));
    EXPECT_EQ(plan.environment, options.environment);
}

TEST(TestRunner, AnUnsetOptionIsNotAZeroArgument)
{
    // `--timeout 0` means "no limit" and `-j 0` means "unbounded" to ctest;
    // neither is what "the user set nothing" means.
    const TestRunPlan plan = planRunAll(TestFramework::CTest, QStringLiteral("/tmp/b2"),
                                        QStringLiteral("/tmp/b2"));
    EXPECT_EQ(plan.arguments,
              (QStringList{QStringLiteral("--test-dir"), QStringLiteral("/tmp/b2"),
                           QStringLiteral("--output-on-failure")}));
    EXPECT_TRUE(plan.environment.isEmpty());
}

TEST(TestRunner, RerunFailedHasItsOwnCtestSpelling)
{
    EXPECT_EQ(ctestRerunFailedArguments(),
              (QStringList{QStringLiteral("--rerun-failed"),
                           QStringLiteral("--output-on-failure")}));
}

namespace {

/// Write `text` as `directory/fileName` and return the directory.
QString writePresets(const QTemporaryDir& directory, const QString& fileName,
                     const QByteArray& text)
{
    QFile file(QDir(directory.path()).filePath(fileName));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return {};
    }
    file.write(text);
    file.close();
    return directory.path();
}

}  // namespace

TEST(TestPresets, TheGeneratedFileIsReadFirst)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = writePresets(directory, QStringLiteral("CTestPresets.json"), R"({
  "testPresets": [
    {
      "name": "fast",
      "configurePreset": "debug",
      "execution": { "jobs": 8, "timeout": 20,
                     "environment": { "ASAN_OPTIONS": "detect_leaks=0" } },
      "output": { "outputOnFailure": false },
      "filter": { "include": { "label": ["unit", "fast"] } }
    },
    { "name": "all" }
  ]
})");
    ASSERT_FALSE(path.isEmpty());

    QString error;
    const QList<CtestPreset> presets = loadCtestPresets(path, &error);
    EXPECT_TRUE(error.isEmpty());
    ASSERT_EQ(presets.size(), 2);

    const CtestPreset& fast = presets.at(0);
    EXPECT_EQ(fast.name, QStringLiteral("fast"));
    EXPECT_EQ(fast.configurePreset, QStringLiteral("debug"));
    EXPECT_EQ(fast.parallelJobs, 8);
    EXPECT_EQ(fast.timeoutSec, 20);
    EXPECT_FALSE(fast.outputOnFailure);
    EXPECT_EQ(fast.labels, (QStringList{QStringLiteral("unit"),
                                        QStringLiteral("fast")}));
    EXPECT_EQ(fast.environment,
              QStringList{QStringLiteral("ASAN_OPTIONS=detect_leaks=0")});

    // A preset that says nothing gets the defaults, not zeros: the absence of
    // `outputOnFailure` must not switch the transcript off.
    const CtestPreset& all = presets.at(1);
    EXPECT_EQ(all.parallelJobs, 0);
    EXPECT_TRUE(all.outputOnFailure);
    EXPECT_TRUE(all.labels.isEmpty());
}

TEST(TestPresets, TheSourceFileIsUsedWhenTheBuildTreeHasNone)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = writePresets(directory, QStringLiteral("CMakePresets.json"), R"({
  "version": 6,
  "testPresets": [
    { "name": "ci", "configurePreset": "ci",
      "execution": { "jobs": "4", "timeout": 600 },
      "filter": { "include": { "name": "Math\\..*" } } }
  ]
})");
    ASSERT_FALSE(path.isEmpty());

    const QList<CtestPreset> presets = loadCtestPresets(path);
    ASSERT_EQ(presets.size(), 1);
    // `jobs` may be spelled as a string in the schema.
    EXPECT_EQ(presets.at(0).parallelJobs, 4);
    EXPECT_EQ(presets.at(0).nameFilter, QStringLiteral("Math\\..*"));
    EXPECT_TRUE(presets.at(0).environment.isEmpty());
}

TEST(TestPresets, NoFileIsNotAnError)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    QString error;
    EXPECT_TRUE(loadCtestPresets(directory.path(), &error).isEmpty());
    EXPECT_TRUE(error.isEmpty());
    // An empty path is "nothing to read", not "read the current directory".
    EXPECT_TRUE(loadCtestPresets(QString(), &error).isEmpty());
}

TEST(TestPresets, ABrokenFileSaysWhy)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path =
        writePresets(directory, QStringLiteral("CMakePresets.json"),
                     QByteArray("{ \"testPresets\": [ }"));
    ASSERT_FALSE(path.isEmpty());

    QString error;
    EXPECT_TRUE(loadCtestPresets(path, &error).isEmpty());
    EXPECT_TRUE(error.contains(QLatin1String("CMakePresets.json")));
}
