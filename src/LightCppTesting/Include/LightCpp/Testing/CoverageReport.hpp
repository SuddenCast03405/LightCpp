// CoverageReport — what a coverage tool said, turned into numbers the IDE can
// show: lcov's `.info` tracefile and gcov's annotated source.
//
// Two traps this module exists to not fall into, both of which make coverage
// look better than it is:
//
//   1. A merged tracefile repeats a line once per run. `DA:5,0` followed by
//      `DA:5,3` means line 5 was executed; keeping the *last* value would let
//      a later `DA:n,0` un-execute a line that ran, and keeping the first
//      would ignore the run that did execute it. So the hit count is kept per
//      line and the maximum wins.
//
//      The stated totals are trusted over the per-line tally when both are
//      present: `LF:`/`LH:`/`BRF:`/`BRH:` are what lcov itself computed, and a
//      hand-rolled count that disagrees with them is the one that is wrong.
//      Only when a record has no totals at all is the tally used.
//
//   2. "No data" is about counters, not about the file list. A report built
//      from a merged total — or by a caller that only filled the counters —
//      has no per-file rows and still has something to say, so
//      `formatCoverageSummary()` tests the counters and never `isEmpty()`.
//      `isEmpty()` means "no per-file rows", which is the question the panel
//      asks before it walks the rows.
//
// Nothing here runs lcov or gcov: reading the report is the IDE's job, and
// producing it is the build system's. The argument builders below exist so
// that the command the panel *suggests* in its log is spelled the same way
// everywhere.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Testing {

/// One source file's coverage.
struct FileCoverage {
    /// As the tool printed it: lcov's `SF:` value, or gcov's `Source:` line.
    /// Kept verbatim rather than made absolute — the path is shown next to a
    /// percentage, and rewriting it would hide which tree the report came
    /// from.
    QString path;
    /// Executable lines, and how many of them ran at least once.
    int linesFound = 0;
    int linesHit = 0;
    /// Branches, and how many were taken. Both zero when the tool reported no
    /// branch data, which is not the same as "no branches were taken".
    int branchesFound = 0;
    int branchesHit = 0;
    /// The line numbers that never ran, ascending. This is what a "show me
    /// what is untested" action walks; an empty list with `linesFound > 0`
    /// means full line coverage.
    QList<int> uncoveredLines;

    /// Lines hit as a percentage of lines found, 0.0 when nothing was found —
    /// a file with no executable lines is not "0% covered", it is not
    /// measurable, and reporting 0 would put it at the top of the
    /// below-threshold list.
    [[nodiscard]] double linePercent() const;

    /// Branches taken as a percentage of branches found, same convention.
    [[nodiscard]] double branchPercent() const;
};

/// A whole coverage report: the per-file rows plus the totals they add up to.
struct CoverageReport {
    QList<FileCoverage> files;
    /// The totals across every file. Kept separately from `files` because
    /// they are not always the sum of the rows: a merged report can state a
    /// total without any rows, and the summary must still be able to print it.
    int linesFound = 0;
    int linesHit = 0;
    int branchesFound = 0;
    int branchesHit = 0;

    /// The report's line coverage as a percentage, from the totals.
    [[nodiscard]] double linePercent() const;

    /// The report's branch coverage as a percentage, from the totals.
    [[nodiscard]] double branchPercent() const;

    /// The files whose line coverage is below `threshold`, worst first — so
    /// the log reads as a to-do list rather than a directory listing.
    [[nodiscard]] QList<FileCoverage> belowThreshold(double threshold) const;

    /// True when there are no per-file rows.
    ///
    /// Deliberately *not* "there is no data": see trap 2 in the file comment.
    /// A report with counters and no rows is not empty, it is just not
    /// walkable, and the panel uses this to decide whether it can list
    /// anything rather than whether it can summarise.
    [[nodiscard]] bool isEmpty() const { return files.isEmpty(); }
};

/// Parse an lcov tracefile: `SF:` / `DA:` / `LF:` / `LH:` / `BRF:` / `BRH:` /
/// `end_of_record` records.
///
/// Records that state no path are dropped rather than emitted with an empty
/// one, and a record with no totals falls back to counting the `DA:` lines it
/// did see. Hit counts are per line and the maximum wins — see trap 1.
[[nodiscard]] CoverageReport parseLcov(const QString& text);

/// Parse one gcov file's annotated source. `sourcePath` is the fallback path
/// for a file whose zero line carries no `Source:` header.
///
/// The count column decides everything: `-` is a line that is not executable
/// (a comment, a blank line, a brace) and `=====` is a line excluded from
/// coverage — neither counts towards `linesFound`, so a file full of comments
/// does not read as well covered. `#####` is an executable line that never
/// ran, and it goes into `uncoveredLines`.
[[nodiscard]] CoverageReport parseGcov(const QString& text, const QString& sourcePath);

/// Merge several reports into one, per source path, in first-seen order.
///
/// The merge is the "these runs are shards of one build" question, so a line
/// covered by *any* report is covered: the uncovered lists are intersected,
/// not unioned. The hit count is then derived from that intersection, which is
/// why the per-line data is kept at all.
///
/// When the reports disagree about how many executable lines a file has, they
/// are not the same file version: `linesFound` takes the maximum and the
/// intersection is the best available answer, which errs towards *less*
/// coverage rather than more — the only direction this module allows.
///
/// Branch counters have no per-branch data to merge, so each takes the
/// maximum: a sum would count the same branch once per report.
[[nodiscard]] CoverageReport mergeCoverage(const QList<CoverageReport>& reports);

/// `lcov --capture --directory <build> --output-file <out>` — the command
/// that turns a build tree's `.gcda` files into a tracefile.
[[nodiscard]] QStringList lcovCaptureArguments(const QString& buildDirectory,
                                               const QString& outputFile);

/// `lcov --remove <in> /usr/* */third_party/* */_deps/* --output-file <out>`.
///
/// The removed patterns are the ones that make a report unreadable: system
/// headers are not the project's code, and vendored dependencies would
/// otherwise dominate the totals and drag the percentage below any threshold
/// the project sets.
[[nodiscard]] QStringList lcovRemoveArguments(const QString& inputFile,
                                              const QString& outputFile);

/// `genhtml <info> --output-directory <dir>` — tracefile to browsable HTML.
[[nodiscard]] QStringList genhtmlArguments(const QString& infoFile,
                                           const QString& outputDirectory);

/// The one-line summary: "87.4% lines (167/191), 62.1% branches (18/29)".
///
/// The branch half is omitted when the report has no branch data, rather than
/// printed as "0.0% branches (0/0)" — a missing measurement is not a zero.
/// "no coverage data" is returned only when both counters are empty, which is
/// the case `isEmpty()` cannot answer (trap 2).
[[nodiscard]] QString formatCoverageSummary(const CoverageReport& report);

}  // namespace LightCpp::Testing
