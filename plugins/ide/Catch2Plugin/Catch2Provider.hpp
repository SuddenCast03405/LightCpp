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

    /// The rows of Catch2's BENCHMARK table, in the order printed. A run
    /// without BENCHMARK() calls prints no table and gets an empty list.
    /// Catch2 selects several cases by comma-joining their specs.
    [[nodiscard]] TestCommand
    rerunFailedCommand(const TestRequest& request,
                       const QStringList& failed) const override;

    [[nodiscard]] QList<BenchmarkResult>
    parseBenchmarks(const TestRunOutput& output) const override;

    /// The tag expression that selects exactly `tag`, e.g. "[slow]". Catch2
    /// takes tags as a positional argument, so this is the string the run
    /// command is given — kept here so the UI does not spell brackets itself.
    [[nodiscard]] static QString tagFilter(const QString& tag);

    /// The tags at the end of one `--list-tests` line ("name [a][.b]"), and
    /// the name with them removed. `*tags` is filled in either way.
    [[nodiscard]] static QString splitTags(const QString& line,
                                          QStringList* tags);
};

}  // namespace LightCpp::Plugin::Catch2
