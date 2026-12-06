// TestModel — the vocabulary of the test domain, and the two text readers
// that fill it in.
//
// lightcpp.1.md §十 asks for a test explorer: work out which framework a
// project uses, list its cases, run one / all / the failures, read the
// transcript, read a coverage report. This header is the data all of that
// shares, plus the parsing — deliberately nothing else.
//
// Why the parsing is in a QtCore-only library and the process is not: a
// QProcess needs an event loop and a real binary for every case, while the
// parsers are the part a test explorer actually gets wrong. A skipped case
// counted as a pass, a disabled case counted as a failure, a suite that
// produced no summary read as success — each of those is a parser bug, and
// each can be pinned with a string literal. `TestExplorerPanel` owns the
// QProcess, the buttons and the tree; it hands text in and gets data back.
//
// Two rules the model encodes because both are easy to get wrong:
//
//   1. An outcome is never inferred from the exit code alone. gtest, Catch2,
//      Boost.Test and CTest all exit 0 in situations that are not "everything
//      passed" — a filter that matched nothing, a run killed before its
//      summary, a suite whose cases are all disabled. So `finished` is a
//      separate fact from the counters, and `allPassed()` refuses to answer
//      for a run that never reached its end-of-run marker.
//   2. Counters and rows are both kept, and neither is derived from the
//      other. A framework that only prints a summary (Catch2's default
//      reporter, `ctest`'s "N% tests passed" line) has numbers and no rows;
//      a framework that prints rows may still disagree with its own summary.
//      `total()` reads the counters because that is what the panel shows,
//      and the tree reads `cases` because that is what it can paint.
//
// Everything here is a pure function of text: no process, no display, no
// filesystem beyond reading the one CMakeLists.txt `detectFramework()` is
// pointed at.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Testing {

// ---------------------------------------------------------------------------
// Frameworks and outcomes
// ---------------------------------------------------------------------------

/// The four runners the IDE drives, plus the honest "could not tell".
///
/// The order is not a preference order: detection counts evidence and lets
/// CTest win (see `detectFrameworkFromText`), so the numeric values are only
/// ever used as combo-box data, never persisted.
enum class TestFramework {
    Unknown = 0,
    GoogleTest,
    Catch2,
    BoostTest,
    CTest,
};

/// What happened to one case.
///
/// `NotRun` is the default on purpose. A row the parser could not attribute
/// is "we do not know", and the panel turns it into a timeout rather than
/// letting an unparsed row read as a pass. `Disabled` exists because gtest
/// lists `DISABLED_` cases and Boost prints them as enabled-but-filtered:
/// both are visible to the user and neither is a failure.
enum class TestOutcome {
    NotRun = 0,
    Passed,
    Failed,
    Skipped,
    Disabled,
    TimedOut,
};

/// "GoogleTest" / "Catch2" / "Boost.Test" / "CTest" / "Unknown" — what the
/// panel's combo box shows. Spelled for a human, so Boost.Test keeps its dot.
[[nodiscard]] QString frameworkName(TestFramework framework);

/// The stable id for settings and for remembering a project's framework:
/// "gtest" / "catch2" / "boost-test" / "ctest" / "unknown". Not the display
/// name: a settings file that stored "Boost.Test" would break the moment the
/// label was reworded.
[[nodiscard]] QString frameworkId(TestFramework framework);

/// The inverse of `frameworkId()`. An id that is not recognised is Unknown
/// rather than an error — a settings file written by a newer build must not
/// stop the panel from opening. "boost" is accepted as an alias.
[[nodiscard]] TestFramework frameworkFromId(const QString& id);

/// "passed" / "failed" / "skipped" / "disabled" / "timed out" / "not run" —
/// the word the result tree puts in its Outcome column.
[[nodiscard]] QString outcomeName(TestOutcome outcome);

// ---------------------------------------------------------------------------
// The model
// ---------------------------------------------------------------------------

/// One test, as discovery found it.
///
/// `suite` is empty for frameworks that have no suites (Catch2) and for a
/// ctest name that carries no "binary." prefix. The two names are kept apart
/// rather than stored pre-joined because each runner joins them differently
/// (`Suite.Case` for gtest, `Suite/Case` for Boost.Test) and because the
/// result tree groups on the suite.
struct TestCase {
    QString suite;
    QString name;
    /// Catch2 tags in the order they were printed, brackets included
    /// ("[fast]", "[.slow]"). Empty for every other framework; shown as a
    /// tooltip rather than a column, since only one framework has them.
    QStringList tags;

    /// The name this framework's filter takes: `Suite.Case` for gtest,
    /// `Suite/Case` for Catch2 and Boost.Test, `Suite.Case` for ctest (which
    /// `ctestNamePattern()` then anchors and escapes). A suite-less case is
    /// its own name — the runner spells the wildcard itself.
    [[nodiscard]] QString qualifiedName(TestFramework framework) const;

    /// What the tree shows: always `Suite.Case`, whatever the framework's own
    /// spelling is, so switching framework does not reshuffle every label.
    [[nodiscard]] QString displayName() const;
};

/// One case's result, as far as the transcript says.
///
/// Every field is optional in practice. Catch2's default reporter prints
/// counts and a failure position but no per-case rows, so the parser
/// synthesises rows that carry no name and the first failure's position;
/// Boost.Test reports success silently, so a green run has one row called
/// "(all cases)" rather than a row per case it cannot name.
struct TestCaseResult {
    QString suite;
    QString name;
    /// NotRun until a parser says otherwise — see `TestOutcome`.
    TestOutcome outcome = TestOutcome::NotRun;
    /// As printed by the framework; 0 when it did not say. ctest's "0.02 sec"
    /// is converted, so a duration is always milliseconds here.
    int durationMs = 0;
    /// Where it failed, for "jump to failure". Empty / 0 when the transcript
    /// gave no position, which is the normal case for a passing row.
    QString file;
    /// 1-based, exactly as the tool printed it; the editor subtracts one.
    int line = 0;
    /// The failure text with its lines joined. The tree shows the first line
    /// and keeps the rest as a tooltip, so the detail is not lost to a
    /// fixed-height row.
    QString message;
};

/// One run's answer: the counters a summary states, the rows a reporter
/// printed, and whether the run actually finished.
struct TestRun {
    /// The dialect the transcript is in — which parser produced this, and what
    /// `rerunFailedArguments()` will spell its filter in.
    TestFramework framework = TestFramework::Unknown;
    /// The process's exit code, kept even though nothing is inferred from it:
    /// "exit 0 with no summary" is the shape of a filter that matched
    /// nothing, and the log needs to show it.
    int exitCode = 0;
    /// The whole transcript, kept verbatim. The log panel shows it, and a
    /// parser bug is diagnosable from it without re-running the suite.
    QString rawOutput;
    /// The transcript shows the run began. A run that never started has no
    /// counters worth reading.
    bool started = false;
    /// The transcript carries the framework's own end-of-run marker. A killed
    /// process, a truncated log and a filter that matched nothing all leave
    /// this false even when the exit code is 0.
    bool finished = false;
    QList<TestCaseResult> cases;
    int passed = 0;
    int failed = 0;
    /// Counted separately from `failed` on purpose: a skip is not a failure,
    /// and folding it into either neighbour is how a red run reads green.
    int skipped = 0;
    /// Wall clock for the whole process, filled in by the caller that
    /// measured it; the parsers only see text and cannot know.
    int durationMs = 0;

    /// The first failed or timed-out row, or nullptr when there is none.
    /// "Jump to failure" wants one position, and the first failure is the one
    /// the user is already looking at; a timeout counts as a failure because
    /// the user asked a question and the answer was "it did not finish".
    [[nodiscard]] const TestCaseResult* firstFailure() const;

    /// passed + failed + skipped — the counters, not `cases.size()`.
    ///
    /// A summary-only transcript has numbers and no rows, so asking the rows
    /// would answer 0 for a run whose own last line says "3 tests, 1 failed".
    [[nodiscard]] int total() const { return passed + failed + skipped; }

    /// Green means the run finished, nothing failed, nothing was skipped and
    /// something passed. Each clause is one way a transcript lies otherwise:
    /// a truncated run has no summary, a filter that matched nothing exits 0,
    /// and a suite of skipped cases is not a pass.
    [[nodiscard]] bool allPassed() const
    {
        return finished && failed == 0 && skipped == 0 && passed > 0;
    }
};

/// What reading a CMakeLists.txt could tell about a project's tests.
///
/// Detection is evidence counting, not first match: a project can link gtest
/// and also register ctest tests, and CTest wins because it is the thing that
/// can enumerate them without a built binary.
struct TestProject {
    TestFramework framework = TestFramework::Unknown;
    /// `add_test()` was used, whatever else was linked. Kept next to
    /// `framework` because it is the reason the framework is CTest, and the
    /// panel explains itself with it.
    bool usesCtest = false;
    /// Test executables named by `add_test(NAME … COMMAND <target>)`, in the
    /// order they appear and without duplicates. Generator expressions and
    /// `${variables}` are left out: they cannot be resolved by reading text,
    /// and guessing would point the runner at a path that does not exist.
    QStringList executables;
    /// Where the build tree is. Reading CMakeLists.txt cannot know this, so
    /// the caller fills it in — it is the one field the parser never sets.
    QString buildDirectory;
};

// ---------------------------------------------------------------------------
// Detection
// ---------------------------------------------------------------------------

/// Read `cmakeListsPath` and decide which framework it uses.
///
/// An unreadable or missing file is not an error: the result is a project
/// whose framework is Unknown, so the panel can say "no test framework
/// recognised in this project" instead of failing to open.
[[nodiscard]] TestProject detectFramework(const QString& cmakeListsPath);

/// The same decision from text already in hand — the form the tests use, and
/// the reason detection needs no filesystem.
///
/// Comments are stripped before anything is matched, respecting quotes, so a
/// commented-out `add_test()` does not turn a Catch2 project into a CTest
/// one. `add_test()` wins over any link line, because a built binary is not
/// needed to list what ctest registered.
[[nodiscard]] TestProject detectFrameworkFromText(const QString& cmakeText);

/// The arguments that make a runner list its cases without running any:
/// `--gtest_list_tests`, `--list-tests`, `--list_content`, `ctest -N`.
///
/// `-N` is "show what would run", not "dry run": nothing is executed, which
/// is what makes discovery safe to offer before the project is built.
[[nodiscard]] QStringList discoveryArguments(TestFramework framework);

// ---------------------------------------------------------------------------
// Listing
// ---------------------------------------------------------------------------

/// `--gtest_list_tests`: a suite line ends in a dot and its cases are indented
/// under it, so indentation — not a keyword — is the hierarchy. A
/// `  # GetParam() = …` tail names the parameterised instance and is dropped:
/// the runner takes the name before it, and keeping the tail would build a
/// filter that matches nothing.
[[nodiscard]] QList<TestCase> parseGtestList(const QString& text);

/// `--list-tests`: one indented line per case, optionally preceded by tags.
/// The "All available test cases:" header and the "N test cases" footer are
/// not cases; only the indented block is. Catch2 has no suites, and a name
/// containing '/' is a nested section that the runner takes whole.
[[nodiscard]] QList<TestCase> parseCatch2List(const QString& text);

/// `--list_content`: indentation is the hierarchy and a trailing `*` marks an
/// enabled test unit rather than being part of the name.
[[nodiscard]] QList<TestCase> parseBoostList(const QString& text);

/// `ctest -N`: "Test #N: Name" lines. A name of the form `binary.test` is
/// split at the first dot, because that is what ctest generates when
/// `add_test()` was given no NAME — the part before the dot is the binary,
/// not a suite, but it groups the tree usefully.
[[nodiscard]] QList<TestCase> parseCtestList(const QString& text);

/// Dispatch to the parser for `framework`. Unknown yields an empty list
/// rather than guessing a dialect: a wrong parse produces a filter that
/// silently matches nothing, which is the failure mode this module exists to
/// avoid.
[[nodiscard]] QList<TestCase> parseList(TestFramework framework, const QString& text);

// ---------------------------------------------------------------------------
// Run output
// ---------------------------------------------------------------------------

/// `[       OK ] Suite.Case (0 ms)` and `[  FAILED  ] Suite.Case (1 ms)`.
///
/// gtest prints a failure block *before* the FAILED line that names its case,
/// so blocks are buffered and attached to the next FAILED line; a block that
/// arrives with no line to claim it is queued rather than dropped, because
/// the summary re-lists failures at the end. `finished` needs the
/// `[==========] N tests … ran` / `[  PASSED  ]` / `[  FAILED  ] N tests`
/// marker — not the exit code, which is 0 for a filter that matched nothing.
[[nodiscard]] TestRun parseGtestOutput(const QString& text, int exitCode);

/// `test cases: 3 | 1 passed | 1 failed | 1 skipped`.
///
/// The default console reporter prints no per-case rows, so when only the
/// summary is present one row per count is synthesised — a row with no name,
/// but with the first failure's position, so "jump to failure" still has a
/// target. The skipped count is kept out of `passed` on purpose.
[[nodiscard]] TestRun parseCatch2Output(const QString& text, int exitCode);

/// `file.cpp(12): error: in "Suite/Case": …` and `*** No errors detected`.
///
/// Boost.Test's default report is silent on success and names no cases, so a
/// green run gets a single "(all cases)" row: inventing one row per case
/// would be a lie about a count the transcript never stated. A transcript
/// that stops after "Running N test cases…" is *not* a pass — it is a
/// process that was killed.
[[nodiscard]] TestRun parseBoostOutput(const QString& text, int exitCode);

/// `1/3 Test #1: Math.Adds ……   Passed    0.01 sec`.
///
/// ctest reports a timeout as `***Timeout`, which is counted as a failure and
/// not as a skip: the test did not say it was not applicable, it ran out of
/// time. When the per-test lines are missing but the "N% tests passed, M tests
/// failed out of K" summary is present, the summary's counts are trusted.
[[nodiscard]] TestRun parseCtestOutput(const QString& text, int exitCode);

/// Dispatch to the parser for `framework`. Unknown yields an empty run, which
/// is not green: `allPassed()` needs `finished` and a non-zero `passed`.
[[nodiscard]] TestRun parseRunOutput(TestFramework framework, const QString& text,
                                    int exitCode);

}  // namespace LightCpp::Testing
