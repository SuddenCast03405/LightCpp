// cargo test discovery, rerun command and panic location.

#include <gtest/gtest.h>

#include "CargoTestProvider.hpp"

namespace Rust = LightCpp::Plugins::RustTest;
using LightCpp::Plugin::TestRequest;
using LightCpp::Plugin::TestRunOutput;

TEST(CargoTestProvider, ListsLibtestCases)
{
    Rust::CargoTestProvider provider;
    TestRunOutput output;
    output.text = "adds: test\nsubs: test\nignored_case: test\n\n4 tests, 0 benchmarks\n";
    const auto cases = provider.parseDiscovery(output);
    ASSERT_EQ(cases.size(), 3);
    EXPECT_EQ(cases.first().name, QStringLiteral("adds"));
}

TEST(CargoTestProvider, RerunsOneCaseWithExact)
{
    Rust::CargoTestProvider provider;
    TestRequest request;
    request.filter = QStringLiteral("adds");
    request.parallelJobs = 2;
    const auto command = provider.runCommand(request);
    EXPECT_EQ(command.program, QStringLiteral("cargo"));
    EXPECT_EQ(command.arguments,
              (QStringList{QStringLiteral("test"), QStringLiteral("adds"),
                           QStringLiteral("--"), QStringLiteral("--exact"),
                           QStringLiteral("--test-threads"), QStringLiteral("2")}));
}

TEST(CargoTestProvider, ParsesVerdictsAndPanicLocation)
{
    Rust::CargoTestProvider provider;
    TestRunOutput output;
    output.text =
        "running 2 tests\n"
        "test adds ... ok\n"
        "thread 'subs' panicked at src/lib.rs:12:5:\n"
        "assertion failed\n"
        "test subs ... FAILED\n";
    const auto outcomes = provider.parseRun(output);
    ASSERT_EQ(outcomes.size(), 2);
    EXPECT_EQ(outcomes.at(0).status, LightCpp::Plugin::TestStatus::Passed);
    EXPECT_EQ(outcomes.at(1).status, LightCpp::Plugin::TestStatus::Failed);
    EXPECT_EQ(outcomes.at(1).file, QStringLiteral("src/lib.rs"));
    EXPECT_EQ(outcomes.at(1).line, 12);
}
