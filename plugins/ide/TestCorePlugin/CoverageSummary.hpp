// CoverageSummary — merging several runs and comparing two reports.
//
// One test binary covers part of the tree, another covers the rest; the
// useful number is the union, not whichever report was loaded last. A
// CoverageReport carries per-file counts and the lines that were *not*
// executed, which is enough to merge honestly:
//
//   found     = the larger of the two (a line cannot stop being code)
//   hit       = the larger of the two (covered by either run)
//   uncovered = lines uncovered in both (a line either run covered is covered)
//
// Function and branch deltas stay zero: the plugin-facing coverage report
// carries line data, and the richer branch-aware report lives in
// LightCppTesting.

#pragma once

#include <QList>
#include <QString>

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::TestCore {

/// Union of several reports. Empty input returns an empty report.
[[nodiscard]] LightCpp::Plugin::CoverageReport
mergeCoverageReports(const QList<LightCpp::Plugin::CoverageReport>& reports);

struct CoverageDelta {
    int linesDelta = 0;
    int functionsDelta = 0;
    int branchesDelta = 0;
    double linesPercentBefore = 0.0;
    double linesPercentAfter = 0.0;

    [[nodiscard]] bool improved() const { return linesDelta > 0; }
};

/// `after` minus `before`, for the "what did this change do to coverage"
/// view. Counts are hit counts, so a positive delta means more code covered.
[[nodiscard]] CoverageDelta compareCoverage(
    const LightCpp::Plugin::CoverageReport& before,
    const LightCpp::Plugin::CoverageReport& after);

/// "lines 82.5% (33/40)".
[[nodiscard]] QString coverageSummaryText(
    const LightCpp::Plugin::CoverageReport& report);

}  // namespace LightCpp::Plugin::TestCore
