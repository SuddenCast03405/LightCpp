// pytest as a TestFrameworkProvider.
//
// pytest has no long-lived protocol in its plain command line: `--collect-only
// -q` prints `path::case` ids, `-v` prints one `PASSED`/`FAILED`/`SKIPPED`
// line per id, and failures add a `path.py:12: AssertionError` location plus
// `E   ...` detail lines. Parameterized cases are already distinct ids, so
// they appear in the tree without any expansion work.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugins::Pytest {

class PytestProvider final : public LightCpp::Plugin::TestFrameworkProvider {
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

    [[nodiscard]] QString structuredOutputFormat() const override;
};

}  // namespace LightCpp::Plugins::Pytest
