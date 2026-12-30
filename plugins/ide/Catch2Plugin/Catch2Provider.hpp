// Catch2's dialect: `--list-tests` and the console reporter's separator
// blocks.
//
// Catch2 has no dotted names and no filter flag: a test is selected by
// passing its name (or a tag expression) as a positional argument, which is
// why runCommand puts the filter in the argument list rather than after an
// "=".

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::Catch2 {

class Catch2Provider final : public TestFrameworkProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString label() const override;

    [[nodiscard]] TestCommand
    discoverCommand(const TestRequest& request) const override;
    [[nodiscard]] QList<TestCase>
    parseDiscovery(const TestRunOutput& output) const override;

    [[nodiscard]] TestCommand runCommand(const TestRequest& request) const override;
    [[nodiscard]] QList<TestOutcome>
    parseRun(const TestRunOutput& output) const override;

    /// Benchmark rows from a `--benchmark-samples` run, as test outcomes.
    /// Public so the host (and the tests) can show them separately from
    /// assertions.
    [[nodiscard]] static QList<TestOutcome>
    parseBenchmarks(const QString& text);
};

}  // namespace LightCpp::Plugin::Catch2
