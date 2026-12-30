// TestRunner — the exact command line each framework needs, and nothing else.
//
// The runner tests are about argument *spelling*, because a filter that
// matches nothing exits 0 and looks like success: the IDE would report "all
// passed" for a run that never ran a single case. So this module's job is to
// produce a command line that selects exactly what was asked for, in the
// dialect the tool actually understands.
//
// The per-framework forms, which is the whole reason this file exists:
//
//   GoogleTest   `--gtest_filter=Suite.Case`
//                `*` and `?` are wildcards in gtest's filter, so a literal
//                one in a test name is escaped — `Math.A*B` must not select
//                `Math.AxxB` as well.
//                A suite-less case becomes `*.Case`: gtest has no way to say
//                "this case, in whatever suite", and a bare `Case` would be
//                read as a suite name.
//   Catch2       a positional argument, `Suite/Case`, kept as ONE argument
//                even when the name contains spaces — "Adds two numbers" is
//                a single test, not three.
//   Boost.Test   `--run_test=Suite/Case`
//   CTest        `-R '^Suite\.Case$' --output-on-failure`
//                `-R` takes a *regex*, so the name is anchored (a bare
//                substring would also select `Math.AddsTwoNumbers` when the
//                user asked for `Math.Adds`) and every metacharacter in it is
//                escaped — a case called `f(int)` is a legal ctest name.
//
// A CTest project is not run through its test binary at all: `ctest` is the
// program, the build directory is the working directory, and `--test-dir`
// names it again because ctest resolves `CTestTestfile.cmake` relative to its
// own cwd. `runsThroughCtest()` is the single place that decides this, so the
// panel and the planners cannot disagree.
//
// No process is started here. A QProcess needs an event loop and a real
// executable for every case, while the argument spelling is exactly the part
// that can be pinned without either — `TestExplorerPanel` owns the process,
// the timeout and the buttons.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Testing/TestModel.hpp"

namespace LightCpp::Testing {

/// A command to run, and where to run it — but not a running command.
///
/// The panel turns this into a QProcess and the log line into text; nothing
/// here touches a process, which is what makes the plans testable.
struct TestRunPlan {
    /// The executable: the test binary, or `ctest` for a CTest project.
    QString program;
    /// Passed to the process as a list, never as a joined string: an argument
    /// containing a space is one argument, and a shell would split it.
    QStringList arguments;
    /// Where the process must start. A test binary gets its own directory,
    /// because that is where the fixtures it opens by relative path are; a
    /// CTest run gets the build directory.
    QString workingDirectory;
    /// How long the whole process may take. 0 means the caller has not
    /// decided — `planRun()` / `planRunAll()` always fill it in from
    /// `defaultTimeoutMs()`, and a hand-built plan must set it itself.
    int timeoutMs = 0;
    /// Extra environment for the child, as KEY=VALUE entries. Empty means
    /// "inherit the IDE's", which is what a plan built by hand gets.
    QStringList environment;

    /// The plan as one line of text, for the log and for the user to copy.
    ///
    /// Only the arguments that need quoting get it (spaces, tabs, an embedded
    /// quote), so a filter reads as `--gtest_filter=Math.Adds` and not as a
    /// wall of quotes; an empty argument becomes `""` rather than vanishing,
    /// because an empty positional argument is meaningful to Catch2.
    [[nodiscard]] QString commandLine() const;
};

/// The knobs a runner exposes beyond "which case": how many cases at once,
/// how long one case may take, which label to select, and what environment the
/// child needs. Kept as one struct so a preset can be applied to a plan in one
/// call instead of four positional arguments that are easy to transpose.
struct TestRunOptions {
    /// `ctest -j N`; 0 leaves the runner's default (serial for ctest).
    int parallelJobs = 0;
    /// `ctest --timeout S`, per case; 0 leaves it to the runner.
    int perTestTimeoutSec = 0;
    /// `ctest -L <label>`; empty selects every label.
    QString label;
    /// KEY=VALUE entries added to the child's environment.
    QStringList environment;
};

/// The arguments that select exactly `test` under `framework`, or nothing when
/// the case has no name at all (an unnamed selection must not become a filter
/// that runs everything).
[[nodiscard]] QStringList filterArguments(TestFramework framework, const TestCase& test);

/// The arguments that re-run only what failed (or timed out) in `run`.
///
/// One argument list, not one process per failure: gtest takes a
/// colon-separated filter, Boost a comma-separated `--run_test`, ctest an
/// alternation of anchored patterns. An empty list means there is nothing to
/// re-run, and the panel says so instead of launching a run that would select
/// nothing and exit 0.
[[nodiscard]] QStringList rerunFailedArguments(TestFramework framework, const TestRun& run);

/// `ctest --rerun-failed` — the build tree's own record of the last failed
/// run, which also covers cases the IDE never saw (a run started from a
/// terminal). Preferred over replaying `rerunFailedArguments` when the last
/// run in this build directory is known to be the one being repeated.
[[nodiscard]] QStringList ctestRerunFailedArguments();

/// The plan that runs `test` alone. `executable` is ignored for a CTest
/// project (ctest is the program); `buildDirectory` is ignored for the other
/// three, which run in the executable's own directory.
[[nodiscard]] TestRunPlan planRun(TestFramework framework, const QString& executable,
                                  const QString& buildDirectory, const TestCase& test,
                                  const TestRunOptions& options = {});

/// The plan that runs every test in the project. A test binary needs no
/// arguments at all — its default is "all of them".
[[nodiscard]] TestRunPlan planRunAll(TestFramework framework, const QString& executable,
                                     const QString& buildDirectory,
                                     const TestRunOptions& options = {});

/// How long a run of `framework` may take before it is killed: five minutes
/// for a test binary, twenty for ctest.
///
/// ctest gets the longer budget because it is not one test — it is every test
/// the build tree registered, each of which may start a process of its own.
/// An Unknown framework gets the shorter budget rather than none: an
/// unrecognised project should still be bounded.
[[nodiscard]] int defaultTimeoutMs(TestFramework framework);

/// `--output-on-failure` — the argument that makes ctest print the transcript
/// of a failing test instead of a single `***Failed` line. Without it a
/// CTest failure has no message and "jump to failure" has nowhere to go.
[[nodiscard]] QStringList ctestReportArguments();

/// True when `framework` is driven through `ctest` rather than through a test
/// binary. The one place this is decided, so the panel's hand-built plans and
/// the planners here cannot disagree about which program to start.
[[nodiscard]] bool runsThroughCtest(TestFramework framework);

/// The `-R` pattern that matches exactly `test` in ctest: the full
/// `Suite.Case` name, anchored at both ends, with every regex metacharacter
/// escaped. Without the anchors `Math.Adds` would also select
/// `Math.AddsTwoNumbers`; without the escaping a case named `f(int)` would
/// not compile as a pattern at all.
[[nodiscard]] QString ctestNamePattern(const TestCase& test);

/// `plan` as text — `TestRunPlan::commandLine()`, named for the call site
/// that logs it.
[[nodiscard]] QString formatCommand(const TestRunPlan& plan);

}  // namespace LightCpp::Testing
