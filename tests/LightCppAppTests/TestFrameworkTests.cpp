// TestFrameworkTests — the four adapters' parsers, no binaries involved.
//
// Every fixture below is a verbatim slice of what the tool prints: the
// "[ RUN ]" block gtest writes, CTest's "N/M Test #K:" lines with their
// padding dots, Boost's indented --list_content tree, Catch2's rule-framed
// blocks, and the two coverage formats. A parser tested against a paraphrase
// of the output instead of the output is a parser that fails on the day a
// user points it at the real thing.
//
// The gtest and ctest cases are also checked against the live tools by
// TestControllerTests; the other two frameworks are not installed here, so
// these strings are the contract.

#include "LightCpp/Plugin/TestFramework.hpp"

#include "BoostTestProvider.hpp"
#include "Catch2Provider.hpp"
#include "CtestProvider.hpp"
#include "GcovLcovProvider.hpp"
#include "GtestProvider.hpp"

#include <gtest/gtest.h>

#include <QString>

using namespace LightCpp::Plugin;

namespace {

TestRunOutput output(QString text, int exitCode = 0)
{
    TestRunOutput result;
    result.text = std::move(text);
    result.exitCode = exitCode;
    return result;
}

}  // namespace

// ---------------------------------------------------------------------------
// GoogleTest
// ---------------------------------------------------------------------------

TEST(GtestProviderTest, DiscoveryGroupsCasesUnderTheirSuite)
{
    LightCpp::Plugin::Gtest::GtestProvider provider;
    const TestRunOutput listed = output(QStringLiteral(
        "Running main() from /build/_deps/gtest_main.cc\n"
        "MathTest.\n"
        "  Adds\n"
        "  Subtracts\n"
        "  Divides\n"
        "Strings.\n"
        "  Trims\n"
        "Typed/0.\n"
        "  Works/0\n"
        "ParameterizedTest/0.\n"
        "  Behaves/0  # GetParam() = 4\n"));

    const QList<TestCase> cases = provider.parseDiscovery(listed);
    ASSERT_EQ(cases.size(), 6);
    EXPECT_EQ(cases.at(0).name, QStringLiteral("MathTest.Adds"));
    EXPECT_EQ(cases.at(0).suite, QStringLiteral("MathTest"));
    // Typed and value-parameterized suites keep their index in the name:
    // that suffix is what --gtest_filter has to be given.
    EXPECT_EQ(cases.at(4).name, QStringLiteral("Typed/0.Works/0"));
    EXPECT_EQ(cases.at(5).name, QStringLiteral("ParameterizedTest/0.Behaves/0"));
    // The parameter comment is not part of the case name.
    EXPECT_FALSE(cases.at(5).name.contains(QLatin1Char('#')));
}

TEST(GtestProviderTest, RunReportsEveryVerdictAndSkipsTheSummary)
{
    LightCpp::Plugin::Gtest::GtestProvider provider;
    const TestRunOutput run = output(QStringLiteral(
        "[==========] Running 3 tests from 2 test suites.\n"
        "[----------] 2 tests from MathTest\n"
        "[ RUN      ] MathTest.Adds\n"
        "[       OK ] MathTest.Adds (0 ms)\n"
        "[ RUN      ] MathTest.Subtracts\n"
        "/build/tests/math_test.cpp:14: Failure\n"
        "Expected equality of these values:\n"
        "  4 - 2\n"
        "    Which is: 2\n"
        "  5\n"
        "[  FAILED  ] MathTest.Subtracts (1 ms)\n"
        "[----------] 1 test from Strings\n"
        "[ RUN      ] Strings.Trims\n"
        "[  SKIPPED ] Strings.Trims (0 ms)\n"
        "[==========] 3 tests from 2 test suites ran. (2 ms total)\n"
        "[  PASSED  ] 1 test.\n"
        "[  FAILED  ] 1 test, listed below:\n"
        "[  FAILED  ] MathTest.Subtracts\n"
        "\n"
        " 1 FAILED TEST\n"));

    const QList<TestOutcome> outcomes = provider.parseRun(run);
    // Three cases, not four: the "[  FAILED  ] MathTest.Subtracts" recap at
    // the end carries no "(N ms)" and must not become a second failure.
    ASSERT_EQ(outcomes.size(), 3);
    EXPECT_EQ(outcomes.at(0).name, QStringLiteral("MathTest.Adds"));
    EXPECT_EQ(outcomes.at(0).status, TestStatus::Passed);
    EXPECT_EQ(outcomes.at(1).status, TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("/build/tests/math_test.cpp"));
    EXPECT_EQ(outcomes.at(1).line, 14);
    EXPECT_EQ(outcomes.at(1).message,
              QStringLiteral("Expected equality of these values:"));
    EXPECT_EQ(outcomes.at(1).durationMs, 1);
    EXPECT_EQ(outcomes.at(2).status, TestStatus::Skipped);
}

TEST(GtestProviderTest, RunFilterUsesTheFilterFlag)
{
    LightCpp::Plugin::Gtest::GtestProvider provider;
    TestRequest request;
    request.executable = QStringLiteral("/build/math_tests");
    request.filter = QStringLiteral("MathTest.Adds");

    const TestCommand command = provider.runCommand(request);
    EXPECT_EQ(command.program, QStringLiteral("/build/math_tests"));
    EXPECT_TRUE(command.arguments.contains(
        QStringLiteral("--gtest_filter=MathTest.Adds")));
    // Colour would wrap the prefixes the parser looks for.
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("--gtest_color=no")));
}

TEST(GtestProviderTest, TheXmlReportFillsInDurationsAndLocations)
{
    // The text log says "FAILED" and one line of detail; the report says how
    // long the case took, which file it is declared in, and the full
    // assertion. Both are true, and the report is the one that can be sorted
    // and jumped from.
    LightCpp::Plugin::Gtest::GtestProvider provider;
    const QList<TestOutcome> outcomes = provider.parseStructuredOutput(QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<testsuites tests=\"3\" failures=\"1\" name=\"AllTests\">\n"
        "  <testsuite name=\"MathTest\" tests=\"3\" failures=\"1\">\n"
        "    <testcase name=\"Adds\" file=\"/src/math_test.cpp\" line=\"10\" "
        "status=\"run\" result=\"completed\" time=\"0.25\" "
        "classname=\"MathTest\" />\n"
        "    <testcase name=\"Divides\" file=\"/src/math_test.cpp\" line=\"20\" "
        "status=\"run\" result=\"completed\" time=\"0.002\" "
        "classname=\"MathTest\">\n"
        "      <failure message=\"/src/math_test.cpp:20&#x0A;Expected equality of "
        "these values:&#x0A;  1 + 1&#x0A;    Which is: 2&#x0A;  3\" type=\"\">"
        "&lt;![CDATA[/src/math_test.cpp:20\nFailure\nExpected equality of these "
        "values:\n  1 + 1\n    Which is: 2\n  3\n]]&gt;</failure>\n"
        "    </testcase>\n"
        "    <testcase name=\"Skips\" status=\"run\" result=\"suppressed\" "
        "time=\"0.\" classname=\"MathTest\">\n"
        "      <skipped message=\"not on this platform\" />\n"
        "    </testcase>\n"
        "  </testsuite>\n"
        "</testsuites>\n"));

    ASSERT_EQ(outcomes.size(), 3);

    // The name is suite.case, the same key the discovery and the filter use.
    EXPECT_EQ(outcomes.at(0).name, QStringLiteral("MathTest.Adds"));
    EXPECT_EQ(outcomes.at(0).suite, QStringLiteral("MathTest"));
    EXPECT_EQ(outcomes.at(0).status, TestStatus::Passed);
    EXPECT_EQ(outcomes.at(0).durationMs, 250);
    EXPECT_EQ(outcomes.at(0).file, QStringLiteral("/src/math_test.cpp"));
    EXPECT_EQ(outcomes.at(0).line, 10);

    EXPECT_EQ(outcomes.at(1).status, TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).durationMs, 2);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("/src/math_test.cpp"));
    EXPECT_EQ(outcomes.at(1).line, 20);
    // The location line is not the message: the assertion is.
    EXPECT_EQ(outcomes.at(1).message,
              QStringLiteral("Expected equality of these values:"));

    EXPECT_EQ(outcomes.at(2).status, TestStatus::Skipped);
}

TEST(GtestProviderTest, AHalfWrittenReportIsRefused)
{
    // A run killed mid-write leaves a truncated file. Reading the cases it
    // does contain would report a short green run, so the parser says "no
    // report" and the caller keeps the text parse.
    LightCpp::Plugin::Gtest::GtestProvider provider;
    EXPECT_TRUE(provider
                    .parseStructuredOutput(QStringLiteral(
                        "<testsuites><testsuite name=\"MathTest\">"
                        "<testcase name=\"Adds\" time=\"0.1\" classname=\"MathTest\"/>"))
                    .isEmpty());
    EXPECT_TRUE(provider.parseStructuredOutput(QString()).isEmpty());
}

TEST(GtestProviderTest, TheReportFlagNeedsAPath)
{
    // The host owns the file. Without a path there is nothing to write to, and
    // `--gtest_output=xml:` would make gtest create a file called "xml:" in
    // the working directory.
    LightCpp::Plugin::Gtest::GtestProvider provider;
    TestRequest request;
    request.executable = QStringLiteral("/tmp/tests");
    EXPECT_EQ(provider.structuredOutputFormat(), QStringLiteral("gtest-xml"));
    EXPECT_EQ(provider.runCommand(request).arguments,
              QStringList{QStringLiteral("--gtest_color=no")});

    request.structuredOutputPath = QStringLiteral("/tmp/r/report.xml");
    EXPECT_EQ(provider.runCommand(request).arguments,
              (QStringList{QStringLiteral("--gtest_color=no"),
                           QStringLiteral("--gtest_output=xml:/tmp/r/report.xml")}));
}

TEST(GtestProviderTest, ACrashBeforeAnyVerdictIsStillARow)
{
    LightCpp::Plugin::Gtest::GtestProvider provider;
    TestRunOutput run = output(QStringLiteral("[==========] Running 1 test\n"));
    run.crashed = true;
    run.exitCode = 139;

    const QList<TestOutcome> outcomes = provider.parseRun(run);
    ASSERT_EQ(outcomes.size(), 1);
    EXPECT_EQ(outcomes.first().status, TestStatus::Failed);
    EXPECT_EQ(outcomes.first().message, QStringLiteral("the test binary crashed"));
}

// ---------------------------------------------------------------------------
// CTest
// ---------------------------------------------------------------------------

TEST(CtestProviderTest, DiscoveryReadsTheNumberedList)
{
    LightCpp::Plugin::Ctest::CtestProvider provider;
    const TestRunOutput listed = output(QStringLiteral(
        "Test project /tmp/b2\n"
        "  Test  #1: LightCppCoreTests.Encodes\n"
        "  Test  #2: LightCppCoreTests.Decodes\n"
        "  Test #10: MathTest.Adds\n"
        "\n"
        "Total Tests: 3\n"));

    const QList<TestCase> cases = provider.parseDiscovery(listed);
    ASSERT_EQ(cases.size(), 3);
    EXPECT_EQ(cases.at(1).name, QStringLiteral("LightCppCoreTests.Decodes"));
    // Numbering is not part of the name, and it is right-aligned once the
    // count passes nine.
    EXPECT_EQ(cases.at(2).name, QStringLiteral("MathTest.Adds"));
    EXPECT_TRUE(cases.at(2).suite.isEmpty());
}

TEST(CtestProviderTest, RunReadsPassedFailedAndTimeout)
{
    LightCpp::Plugin::Ctest::CtestProvider provider;
    const TestRunOutput run = output(QStringLiteral(
        "Test project /tmp/b2\n"
        "    Start 1: LightCppCoreTests.Encodes\n"
        "1/3 Test #1: LightCppCoreTests.Encodes ........   Passed    0.02 sec\n"
        "    Start 2: LightCppCoreTests.Decodes\n"
        "2/3 Test #2: LightCppCoreTests.Decodes ........***Failed    0.01 sec\n"
        "    Start 10: MathTest.Adds\n"
        "3/3 Test #10: MathTest.Adds ...................***Timeout  10.00 sec\n"
        "\n"
        "The following tests FAILED:\n"
        "\t  2 - LightCppCoreTests.Decodes (Failed)\n"
        "\t 10 - MathTest.Adds (Timeout)\n"));

    const QList<TestOutcome> outcomes = provider.parseRun(run);
    ASSERT_EQ(outcomes.size(), 3);
    EXPECT_EQ(outcomes.at(0).status, TestStatus::Passed);
    EXPECT_EQ(outcomes.at(0).durationMs, 20);
    // The padding dots are not part of the name.
    EXPECT_EQ(outcomes.at(1).name, QStringLiteral("LightCppCoreTests.Decodes"));
    EXPECT_EQ(outcomes.at(1).status, TestStatus::Failed);
    EXPECT_EQ(outcomes.at(2).status, TestStatus::Failed);
    EXPECT_EQ(outcomes.at(2).message, QStringLiteral("Timeout"));
    EXPECT_EQ(outcomes.at(2).durationMs, 10000);
}

TEST(CtestProviderTest, TheFilterIsAnAnchoredEscapedRegex)
{
    // ctest -R is a regular expression, so a name with metacharacters has to
    // be escaped and anchored: "Math[a]" must not select "Matha".
    const QString filter =
        LightCpp::Plugin::Ctest::CtestProvider::filterFor(QStringLiteral("Math[a].Adds"));
    EXPECT_EQ(filter, QStringLiteral("^Math\\[a\\]\\.Adds$"));

    TestRequest request;
    request.executable = QStringLiteral("/tmp/b2");
    request.filter = QStringLiteral("Math[a].Adds");
    const TestCommand command =
        LightCpp::Plugin::Ctest::CtestProvider{}.runCommand(request);
    EXPECT_EQ(command.program, QStringLiteral("ctest"));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-R")));
    EXPECT_TRUE(command.arguments.contains(filter));
}

TEST(CtestProviderTest, DiscoveryReadsLabelsFromTheJsonListing)
{
    // `ctest --show-only=json-v1` is what discovery asks for: it is the only
    // listing that carries each test's LABELS, and the labels are what the
    // tree groups by and what a label run selects.
    LightCpp::Plugin::Ctest::CtestProvider provider;
    const TestRunOutput listed = output(QStringLiteral(
        "{\n"
        "  \"backtrace\": 0,\n"
        "  \"kind\": \"ctestInfo\",\n"
        "  \"tests\": [\n"
        "    {\n"
        "      \"command\": [\"/tmp/b2/MathTest\", \"--gtest_filter=Math.Adds\"],\n"
        "      \"name\": \"Math.Adds\",\n"
        "      \"properties\": [\n"
        "        {\"name\": \"LABELS\", \"value\": [\"unit\"]},\n"
        "        {\"name\": \"WORKING_DIRECTORY\", \"value\": \"/tmp/b2\"}\n"
        "      ]\n"
        "    },\n"
        "    {\n"
        "      \"name\": \"Math.Slow\",\n"
        "      \"properties\": [\n"
        "        {\"name\": \"LABELS\", \"value\": [\"slow\", \"nightly\"]}\n"
        "      ]\n"
        "    },\n"
        "    { \"name\": \"Unlabelled\" }\n"
        "  ],\n"
        "  \"version\": {\"major\": 1, \"minor\": 0}\n"
        "}\n"));

    const QList<TestCase> cases = provider.parseDiscovery(listed);
    ASSERT_EQ(cases.size(), 3);
    // The name is the filter key and stays exactly as ctest printed it.
    EXPECT_EQ(cases.at(0).name, QStringLiteral("Math.Adds"));
    EXPECT_EQ(cases.at(0).tags, QStringList{QStringLiteral("unit")});
    EXPECT_EQ(cases.at(0).suite, QStringLiteral("unit"));
    EXPECT_EQ(cases.at(1).tags,
              (QStringList{QStringLiteral("slow"), QStringLiteral("nightly")}));
    // An unlabelled test has no heading to belong to: flat, as before.
    EXPECT_TRUE(cases.at(2).suite.isEmpty());
    EXPECT_TRUE(cases.at(2).tags.isEmpty());
}

TEST(CtestProviderTest, RunCarriesJobsTimeoutAndLabel)
{
    // The three options a preset contributes. Each is spelled the way ctest
    // documents it, and an unset option contributes no argument at all:
    // "--timeout 0" would mean "no limit", which is not what unset means.
    LightCpp::Plugin::Ctest::CtestProvider provider;
    TestRequest request;
    request.executable = QStringLiteral("/tmp/b2");
    request.label = QStringLiteral("unit");
    request.parallelJobs = 4;
    request.perTestTimeoutSec = 30;

    const TestCommand command = provider.runCommand(request);
    EXPECT_EQ(command.arguments,
              (QStringList{QStringLiteral("--output-on-failure"),
                           QStringLiteral("-L"), QStringLiteral("unit"),
                           QStringLiteral("-j"), QStringLiteral("4"),
                           QStringLiteral("--timeout"), QStringLiteral("30")}));

    TestRequest bare;
    bare.executable = QStringLiteral("/tmp/b2");
    EXPECT_EQ(provider.runCommand(bare).arguments,
              QStringList{QStringLiteral("--output-on-failure")});
}

// ---------------------------------------------------------------------------
// Catch2
// ---------------------------------------------------------------------------

TEST(Catch2ProviderTest, DiscoveryStripsTheTagSuffixes)
{
    LightCpp::Plugin::Catch2::Catch2Provider provider;
    const TestRunOutput listed = output(QStringLiteral(
        "All available test cases:\n"
        "  adds two numbers\n"
        "  divides by zero\n"
        "  throws on empty  [.][slow]\n"
        "\n"
        "3 test cases\n"));

    const QList<TestCase> cases = provider.parseDiscovery(listed);
    ASSERT_EQ(cases.size(), 3);
    EXPECT_EQ(cases.at(0).name, QStringLiteral("adds two numbers"));
    EXPECT_EQ(cases.at(2).name, QStringLiteral("throws on empty"));
}

TEST(Catch2ProviderTest, RunReadsTheRuleFramedBlocks)
{
    LightCpp::Plugin::Catch2::Catch2Provider provider;
    const TestRunOutput run = output(QStringLiteral(
        "Randomness seeded to: 1234567890\n"
        "-------------------------------------------------------------------------------\n"
        "adds two numbers\n"
        "-------------------------------------------------------------------------------\n"
        "-------------------------------------------------------------------------------\n"
        "divides by zero\n"
        "-------------------------------------------------------------------------------\n"
        "math.cpp:14: FAILED:\n"
        "  REQUIRE( 4 / 0 == 0 )\n"
        "with expansion:\n"
        "  0 == 0\n"
        "\n"
        "===============================================================================\n"
        "test cases: 2 | 1 passed | 1 failed\n"
        "assertions: 2 | 1 passed | 1 failed\n"));

    const QList<TestOutcome> outcomes = provider.parseRun(run);
    ASSERT_EQ(outcomes.size(), 2);
    EXPECT_EQ(outcomes.at(0).name, QStringLiteral("adds two numbers"));
    EXPECT_EQ(outcomes.at(0).status, TestStatus::Passed);
    EXPECT_EQ(outcomes.at(1).name, QStringLiteral("divides by zero"));
    EXPECT_EQ(outcomes.at(1).status, TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("math.cpp"));
    EXPECT_EQ(outcomes.at(1).line, 14);
    // The failing assertion, not the "with expansion:" echo.
    EXPECT_EQ(outcomes.at(1).message, QStringLiteral("REQUIRE( 4 / 0 == 0 )"));
}

TEST(Catch2ProviderTest, DiscoveryKeepsTheTagsAsTags)
{
    LightCpp::Plugin::Catch2::Catch2Provider provider;
    const TestRunOutput listed = output(QStringLiteral(
        "All available test cases:\n"
        "  adds two numbers\n"
        "  throws on empty  [.][slow]\n"
        "  parses config [integration]\n"
        "\n"
        "3 test cases\n"));

    const QList<TestCase> cases = provider.parseDiscovery(listed);
    ASSERT_EQ(cases.size(), 3);
    EXPECT_TRUE(cases.at(0).tags.isEmpty());
    EXPECT_EQ(cases.at(1).tags, (QStringList{QStringLiteral("."),
                                             QStringLiteral("slow")}));
    // The first tag is the heading the tree groups by, so `[integration]`
    // cases collapse into one row instead of sitting flat among the rest.
    EXPECT_EQ(cases.at(2).suite, QStringLiteral("integration"));
    EXPECT_EQ(cases.at(2).name, QStringLiteral("parses config"));
}

TEST(Catch2ProviderTest, ASeedIsPassedOnEveryRun)
{
    // A failure that only happens under one seed cannot be reproduced without
    // asking for that seed again, so the pin travels with the run.
    LightCpp::Plugin::Catch2::Catch2Provider provider;
    TestRequest request;
    request.executable = QStringLiteral("/tmp/tests");
    request.filter = QStringLiteral("[slow]");
    request.randomSeed = 1234567890;

    const TestCommand command = provider.runCommand(request);
    EXPECT_EQ(command.arguments,
              (QStringList{QStringLiteral("[slow]"), QStringLiteral("--rng-seed"),
                           QStringLiteral("1234567890")}));

    request.randomSeed = 0;
    EXPECT_EQ(provider.runCommand(request).arguments,
              QStringList{QStringLiteral("[slow]")});
}

TEST(Catch2ProviderTest, BenchmarkTableIsRead)
{
    LightCpp::Plugin::Catch2::Catch2Provider provider;
    const TestRunOutput run = output(QStringLiteral(
        "-------------------------------------------------------------------------------\n"
        "benchmarks\n"
        "-------------------------------------------------------------------------------\n"
        "-------------------------------------------------------------------------------\n"
        "benchmark name                            samples    iterations          estimated\n"
        "                                     mean          low mean      high mean\n"
        "                                   std dev       low std dev    high std dev\n"
        "-------------------------------------------------------------------------------\n"
        "vector push_back                             100             5     1.234 ms\n"
        "                                        2.468 us      2.400 us      2.560 us\n"
        "                                        0.400 us      0.300 us      0.550 us\n"
        "-------------------------------------------------------------------------------\n"));

    const QList<BenchmarkResult> benchmarks = provider.parseBenchmarks(run);
    ASSERT_EQ(benchmarks.size(), 1);
    EXPECT_EQ(benchmarks.at(0).name, QStringLiteral("vector push_back"));
    // 2.468 us is 2468 ns; the table picks its own unit per column, so the
    // parser has to convert rather than read the digits.
    EXPECT_EQ(benchmarks.at(0).meanNs, 2468);
    EXPECT_EQ(benchmarks.at(0).stdDevNs, 400);
}

// ---------------------------------------------------------------------------
// Boost.Test
// ---------------------------------------------------------------------------

TEST(BoostTestProviderTest, DiscoveryWalksTheIndentedTree)
{
    LightCpp::Plugin::BoostTest::BoostTestProvider provider;
    const TestRunOutput listed = output(QStringLiteral(
        "Master Test Suite\n"
        "    Math*\n"
        "        adds*\n"
        "        divides\n"
        "    Strings*\n"
        "        trims*\n"));

    const QList<TestCase> cases = provider.parseDiscovery(listed);
    ASSERT_EQ(cases.size(), 3);
    // The path, not the leaf: that is what --run_test takes.
    EXPECT_EQ(cases.at(0).name, QStringLiteral("Math/adds"));
    EXPECT_EQ(cases.at(0).suite, QStringLiteral("Math"));
    EXPECT_EQ(cases.at(1).name, QStringLiteral("Math/divides"));
    EXPECT_EQ(cases.at(2).name, QStringLiteral("Strings/trims"));
}

TEST(BoostTestProviderTest, RunReadsEnteringLeavingAndLocatedErrors)
{
    LightCpp::Plugin::BoostTest::BoostTestProvider provider;
    const TestRunOutput run = output(QStringLiteral(
        "Running 2 test cases...\n"
        "Entering test suite \"Math\"\n"
        "Entering test case \"adds\"\n"
        "Leaving test case \"adds\"\n"
        "Leaving test suite \"Math\"\n"
        "Entering test suite \"Math\"\n"
        "Entering test case \"divides\"\n"
        "math_test.cpp(14): error: in \"Math/divides\": check b != 0 has "
        "failed [0 == 0]\n"
        "Leaving test case \"divides\"\n"
        "Leaving test suite \"Math\"\n"
        "*** 1 failure is detected in the test module \"demo\"\n"));

    const QList<TestOutcome> outcomes = provider.parseRun(run);
    ASSERT_EQ(outcomes.size(), 2);
    EXPECT_EQ(outcomes.at(0).name, QStringLiteral("Math/adds"));
    EXPECT_EQ(outcomes.at(0).status, TestStatus::Passed);
    EXPECT_EQ(outcomes.at(1).status, TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("math_test.cpp"));
    EXPECT_EQ(outcomes.at(1).line, 14);
    EXPECT_EQ(outcomes.at(1).message,
              QStringLiteral("check b != 0 has failed [0 == 0]"));
}

TEST(BoostTestProviderTest, RunSelectsOneCaseByItsPath)
{
    TestRequest request;
    request.executable = QStringLiteral("/build/math_tests");
    request.filter = QStringLiteral("Math/divides");
    const TestCommand command =
        LightCpp::Plugin::BoostTest::BoostTestProvider{}.runCommand(request);
    EXPECT_TRUE(command.arguments.contains(
        QStringLiteral("--run_test=Math/divides")));
    // Without this the log prints failures only, and every passing case is
    // invisible to the parser.
    EXPECT_TRUE(
        command.arguments.contains(QStringLiteral("--log_level=test_suite")));
}

// ---------------------------------------------------------------------------
// Coverage: lcov .info and gcov .gcov
// ---------------------------------------------------------------------------

TEST(RerunFailedTest, EachFrameworkSpellsItsOwnMultiCaseFilter)
{
    // "Run the three that failed" is one process in every framework here, but
    // each one joins the names differently. Getting this wrong is silent: the
    // filter matches nothing and the run comes back green.
    TestRequest request;
    request.executable = QStringLiteral("/tmp/tests");
    const QStringList failed{QStringLiteral("Math.Adds"), QStringLiteral("Math.Divides")};

    LightCpp::Plugin::Gtest::GtestProvider gtest;
    EXPECT_EQ(gtest.rerunFailedCommand(request, failed).arguments,
              (QStringList{QStringLiteral("--gtest_color=no"),
                           QStringLiteral("--gtest_filter=Math.Adds:Math.Divides")}));

    LightCpp::Plugin::Catch2::Catch2Provider catch2;
    EXPECT_EQ(catch2.rerunFailedCommand(request, failed).arguments,
              QStringList{QStringLiteral("Math.Adds,Math.Divides")});

    LightCpp::Plugin::BoostTest::BoostTestProvider boost;
    EXPECT_EQ(boost.rerunFailedCommand(request, failed).arguments,
              (QStringList{QStringLiteral("--log_level=test_suite"),
                           QStringLiteral("--report_level=detailed"),
                           QStringLiteral("--run_test=Math.Adds,Math.Divides")}));

    LightCpp::Plugin::Ctest::CtestProvider ctest;
    EXPECT_EQ(ctest.rerunFailedCommand(request, failed).arguments,
              (QStringList{QStringLiteral("--output-on-failure"),
                           QStringLiteral("-R"),
                           QStringLiteral("^Math\\.Adds$|^Math\\.Divides$")}));
}

TEST(RerunFailedTest, AnEmptyFailureListIsNotACommand)
{
    // No failures means nothing to re-run. A command with an empty filter
    // would run everything, which is the opposite of what was asked.
    TestRequest request;
    request.executable = QStringLiteral("/tmp/tests");
    LightCpp::Plugin::Gtest::GtestProvider gtest;
    LightCpp::Plugin::Catch2::Catch2Provider catch2;
    LightCpp::Plugin::BoostTest::BoostTestProvider boost;
    LightCpp::Plugin::Ctest::CtestProvider ctest;
    EXPECT_TRUE(gtest.rerunFailedCommand(request, {}).isEmpty());
    EXPECT_TRUE(catch2.rerunFailedCommand(request, {}).isEmpty());
    EXPECT_TRUE(boost.rerunFailedCommand(request, {}).isEmpty());
    EXPECT_TRUE(ctest.rerunFailedCommand(request, {}).isEmpty());
}

TEST(RerunFailedTest, TheCtestPatternKeepsItsSeparatorsUnescaped)
{
    // The alternation is built from per-name escaped patterns. Escaping the
    // joined string instead would escape the '|' and match a single test whose
    // name contains a pipe.
    TestRequest request;
    LightCpp::Plugin::Ctest::CtestProvider ctest;
    const TestCommand command =
        ctest.rerunFailedCommand(request, {QStringLiteral("a(b)"), QStringLiteral("c|d")});
    const int index = command.arguments.indexOf(QStringLiteral("-R"));
    ASSERT_GE(index, 0);
    ASSERT_LT(index + 1, command.arguments.size());
    const QString pattern = command.arguments.at(index + 1);
    EXPECT_EQ(pattern, QStringLiteral("^a\\(b\\)$|^c\\|d$"));
}

TEST(CoverageProviderTest, LcovRecordsBecomePerFileLineCoverage)
{
    LightCpp::Plugin::TestCore::GcovLcovProvider provider;
    const QString text = QStringLiteral(
        "TN:\n"
        "SF:/src/math.cpp\n"
        "DA:10,1\n"
        "DA:11,1\n"
        "DA:12,0\n"
        "DA:0,0\n"
        "LF:3\n"
        "LH:2\n"
        "end_of_record\n"
        "SF:/src/util.cpp\n"
        "DA:5,2\n"
        "DA:6,0\n"
        "end_of_record\n");

    ASSERT_TRUE(provider.canParse(text));
    const CoverageReport report = provider.parse(text);
    EXPECT_EQ(report.format, QStringLiteral("lcov"));
    ASSERT_EQ(report.files.size(), 2);
    EXPECT_EQ(report.totalLines, 5);
    EXPECT_EQ(report.totalHit, 3);
    EXPECT_DOUBLE_EQ(report.percent(), 60.0);

    // Sorted by path, so the panel does not reshuffle between runs.
    const FileCoverage& math = report.files.at(0);
    EXPECT_EQ(math.path, QStringLiteral("/src/math.cpp"));
    EXPECT_EQ(math.linesFound, 3);
    EXPECT_EQ(math.linesHit, 2);
    // DA:0,0 is a marker, not line 0 of the file.
    ASSERT_EQ(math.uncoveredLines.size(), 1);
    EXPECT_EQ(math.uncoveredLines.first(), 12);
}

TEST(CoverageProviderTest, GcovTextCountsExecutableLinesOnly)
{
    LightCpp::Plugin::TestCore::GcovLcovProvider provider;
    const QString text = QStringLiteral(
        "        -:    0:Source:../src/math.cpp\n"
        "        -:    0:Graph:math.gcno\n"
        "        1:    1:#include <cassert>\n"
        "        -:    2:\n"
        "    #####:    3:int unused() { return 1; }\n"
        "        2:    4:int add(int a, int b) {\n"
        "        2:    5:  return a + b;\n"
        "        -:    6:}\n");

    ASSERT_TRUE(provider.canParse(text));
    const CoverageReport report = provider.parse(text);
    EXPECT_EQ(report.format, QStringLiteral("gcov"));
    ASSERT_EQ(report.files.size(), 1);
    const FileCoverage& file = report.files.first();
    EXPECT_EQ(file.path, QStringLiteral("../src/math.cpp"));
    // Lines 1, 3, 4, 5 carry code; the "-" lines are braces and blanks.
    EXPECT_EQ(file.linesFound, 4);
    EXPECT_EQ(file.linesHit, 3);
    ASSERT_EQ(file.uncoveredLines.size(), 1);
    EXPECT_EQ(file.uncoveredLines.first(), 3);
}

TEST(CoverageProviderTest, UnrelatedTextIsRefusedRatherThanParsed)
{
    LightCpp::Plugin::TestCore::GcovLcovProvider provider;
    EXPECT_FALSE(provider.canParse(QString()));
    EXPECT_FALSE(provider.canParse(QStringLiteral("all tests passed\n")));
    // A colon-heavy log is not a coverage file just because it has colons.
    EXPECT_FALSE(provider.canParse(
        QStringLiteral("[ RUN      ] MathTest.Adds\n[       OK ] MathTest.Adds\n")));
}
