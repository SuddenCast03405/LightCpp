// go test discovery, run parsing and coverage.

#include <gtest/gtest.h>

#include "GoTestProvider.hpp"

namespace Go = LightCpp::Plugins::GoTest;
using LightCpp::Plugin::TestRequest;
using LightCpp::Plugin::TestRunOutput;

TEST(GoTestProvider, ListsTestBenchmarkAndExampleCases)
{
    Go::GoTestProvider provider;
    TestRunOutput output;
    output.text = "TestAdds\nTestSub/parallel\nBenchmarkParse\nExampleThing\n"
                  "ok  \texample.com/m\t0.003s\n";
    const auto cases = provider.parseDiscovery(output);
    ASSERT_EQ(cases.size(), 4);
    EXPECT_EQ(cases.first().name, QStringLiteral("TestAdds"));
}

TEST(GoTestProvider, ParsesVerdictsAndFailureLocation)
{
    Go::GoTestProvider provider;
    TestRunOutput output;
    output.text =
        "=== RUN   TestAdds\n"
        "--- PASS: TestAdds (0.00s)\n"
        "=== RUN   TestSub\n"
        "    math_test.go:12: expected 3, got 4\n"
        "--- FAIL: TestSub (0.00s)\n"
        "FAIL\texample.com/m\t0.004s\n";
    const auto outcomes = provider.parseRun(output);
    ASSERT_EQ(outcomes.size(), 2);
    EXPECT_EQ(outcomes.at(0).status, LightCpp::Plugin::TestStatus::Passed);
    EXPECT_EQ(outcomes.at(1).status, LightCpp::Plugin::TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("math_test.go"));
    EXPECT_EQ(outcomes.at(1).line, 12);
    EXPECT_NE(outcomes.at(1).message.indexOf(QStringLiteral("expected 3")), -1);
}

TEST(GoTestProvider, SingleCaseRunUsesAnchoredRegex)
{
    Go::GoTestProvider provider;
    TestRequest request;
    request.filter = QStringLiteral("TestAdds");
    const auto command = provider.runCommand(request);
    EXPECT_EQ(command.program, QStringLiteral("go"));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-run")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("^TestAdds$")));
}

TEST(GoTestProvider, ReadsCoveragePercentage)
{
    EXPECT_DOUBLE_EQ(
        Go::GoTestProvider::coveragePercent("coverage: 42.5% of statements"), 42.5);
    EXPECT_DOUBLE_EQ(Go::GoTestProvider::coveragePercent("no coverage here"), -1.0);
}
