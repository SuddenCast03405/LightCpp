// Boost.Test's dialect: `--list_content` and the HRF log lines.
//
// Boost.Test has the deepest naming model of the four: suites nest arbitrarily
// and a case is addressed by its whole path ("Outer/Inner/case"), joined with
// '/'. The provider keeps that path as the case name, because that is exactly
// what --run_test takes.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::BoostTest {

class BoostTestProvider final : public TestFrameworkProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString label() const override;

    [[nodiscard]] TestCommand
    discoverCommand(const TestRequest& request) const override;
    [[nodiscard]] QList<TestCase>
    parseDiscovery(const TestRunOutput& output) const override;

    [[nodiscard]] TestCommand runCommand(const TestRequest& request) const override;
    /// Boost.Test takes a comma-separated `--run_test` list.
    [[nodiscard]] TestCommand
    rerunFailedCommand(const TestRequest& request,
                       const QStringList& failed) const override;
    [[nodiscard]] QList<TestOutcome>
    parseRun(const TestRunOutput& output) const override;
    [[nodiscard]] QString structuredOutputFormat() const override;
    [[nodiscard]] QList<TestOutcome>
    parseStructuredOutput(const QString& text) const override;
};

}  // namespace LightCpp::Plugin::BoostTest
