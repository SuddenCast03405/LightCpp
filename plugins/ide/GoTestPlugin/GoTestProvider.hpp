// `go test` as a TestFrameworkProvider.
//
// Go has no test runner protocol beyond its own command line: `-list` prints
// case names, `-run` selects one, and the verbose stream prints `=== RUN` /
// `--- PASS` / `--- FAIL` with `file_test.go:12:` detail lines. That is
// exactly the shape TestFrameworkProvider expects, so Go gets the same
// explorer, rerun and jump-to-failure behaviour as gtest without any host
// knowledge of Go.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugins::GoTest {

class GoTestProvider final : public LightCpp::Plugin::TestFrameworkProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString label() const override;

    [[nodiscard]] LightCpp::Plugin::TestCommand
    discoverCommand(const LightCpp::Plugin::TestRequest& request) const override;
    [[nodiscard]] QList<LightCpp::Plugin::TestCase>
    parseDiscovery(const LightCpp::Plugin::TestRunOutput& output) const override;

    [[nodiscard]] LightCpp::Plugin::TestCommand
    runCommand(const LightCpp::Plugin::TestRequest& request) const override;
    [[nodiscard]] QList<LightCpp::Plugin::TestOutcome>
    parseRun(const LightCpp::Plugin::TestRunOutput& output) const override;

    /// `coverage: 42.5% of statements`, or -1 when the run did not ask for
    /// coverage.
    [[nodiscard]] static double coveragePercent(const QString& text);
};

}  // namespace LightCpp::Plugins::GoTest
