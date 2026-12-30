// pytest discovery and verbose output parsing.

#include <gtest/gtest.h>

#include "PytestProvider.hpp"

namespace PyTest = LightCpp::Plugins::Pytest;

TEST(PytestProvider, CollectsPathQualifiedIds)
{
    LightCpp::Plugin::TestRunOutput output;
    output.text =
        "tests/test_math.py::test_add\n"
        "tests/test_math.py::test_add[1-2]\n"
        "tests/test_strings.py::test_split\n"
        "\n"
        "3 tests collected in 0.01s\n";
    const auto cases = PyTest::PytestProvider().parseDiscovery(output);
    ASSERT_EQ(cases.size(), 3);
    EXPECT_EQ(cases.first().suite, QStringLiteral("tests/test_math.py"));
    EXPECT_EQ(cases.at(1).name, QStringLiteral("tests/test_math.py::test_add[1-2]"));
}

TEST(PytestProvider, ParsesVerdictsAndFailureLocation)
{
    LightCpp::Plugin::TestRunOutput output;
    output.text =
        "tests/test_math.py::test_add PASSED [ 50%]\n"
        "tests/test_math.py::test_sub FAILED [100%]\n"
        "tests/test_math.py:12: AssertionError\n"
        "E   assert 1 == 2\n";
    const auto outcomes = PyTest::PytestProvider().parseRun(output);
    ASSERT_EQ(outcomes.size(), 2);
    EXPECT_EQ(outcomes.first().status, LightCpp::Plugin::TestStatus::Passed);
    EXPECT_EQ(outcomes.at(1).status, LightCpp::Plugin::TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("tests/test_math.py"));
    EXPECT_EQ(outcomes.at(1).line, 12);
    EXPECT_EQ(outcomes.at(1).message, QStringLiteral("assert 1 == 2"));
}

TEST(PytestProvider, RunCommandUsesFilterAndLabels)
{
    LightCpp::Plugin::TestRequest request;
    request.executable = QStringLiteral("/venv/bin/python");
    request.filter = QStringLiteral("tests/test_math.py::test_add");
    request.labels = {QStringLiteral("slow")};
    const auto command = PyTest::PytestProvider().runCommand(request);
    EXPECT_EQ(command.program, QStringLiteral("/venv/bin/python"));
    EXPECT_TRUE(command.arguments.contains(
        QStringLiteral("tests/test_math.py::test_add")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-m")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("slow")));
}
