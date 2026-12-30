// GoogleTest's dialect: --gtest_list_tests, --gtest_filter and the "[ RUN ]"
// progress lines.
//
// gtest is the one framework of the four that can be tested here without
// installing anything: the IDE's own test binaries are gtest suites.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::Gtest {

class GtestProvider final : public TestFrameworkProvider {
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
    [[nodiscard]] QString structuredOutputFormat() const override;
    [[nodiscard]] QList<TestOutcome>
    parseStructuredOutput(const QString& text) const override;

    /// gtest selects several cases by colon-joining their filters.
    [[nodiscard]] TestCommand
    rerunFailedCommand(const TestRequest& request,
                       const QStringList& failed) const override;

    /// gtest can write a JUnit-style XML report, which is the only place the
    /// per-case duration, the declared file/line and the full assertion text
    /// all appear together. The text log stays the primary view (it streams
    /// live); the report is what corrects it after the fact.
    [[nodiscard]] QString structuredOutputFormat() const override;
    [[nodiscard]] QList<TestOutcome>
    parseStructuredOutput(const QString& text) const override;

    /// The full gtest filter for one of `parseDiscovery`'s cases: the case
    /// name verbatim. Public because the host's "run the selected row" path
    /// and the tests both need the same spelling.
    [[nodiscard]] static QString filterFor(const QString& name);
};

}  // namespace LightCpp::Plugin::Gtest
