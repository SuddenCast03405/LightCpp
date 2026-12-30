// CTest's dialect: `ctest -N` to list, `ctest -R` to run.
//
// CTest is not a test framework in a binary — it is a driver over a build
// tree. That changes two things and nothing else: the "executable" is the
// build directory the host runs ctest in, and the filter is a regular
// expression rather than a name, so it has to be escaped here instead of
// being passed through.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::Ctest {

class CtestProvider final : public TestFrameworkProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString label() const override;

    [[nodiscard]] TestCommand
    discoverCommand(const TestRequest& request) const override;
    [[nodiscard]] QList<TestCase>
    parseDiscovery(const TestRunOutput& output) const override;

    [[nodiscard]] TestCommand runCommand(const TestRequest& request) const override;
    /// CTest selects several cases with one `-R` regex alternation.
    [[nodiscard]] TestCommand
    rerunFailedCommand(const TestRequest& request,
                       const QStringList& failed) const override;
    [[nodiscard]] QList<TestOutcome>
    parseRun(const TestRunOutput& output) const override;

    /// The `-R` argument for one case name: anchored, with every regex
    /// metacharacter escaped. `MathTest.Adds` must not match `MathTestXAdds`,
    /// and `[tag]` in a name must not become a character class.
    [[nodiscard]] static QString filterFor(const QString& name);
};

}  // namespace LightCpp::Plugin::Ctest
