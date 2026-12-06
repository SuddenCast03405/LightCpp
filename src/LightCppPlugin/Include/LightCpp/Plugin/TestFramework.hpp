// Test frameworks — the part of "running the unit tests" a plugin owns.
//
// lightcpp.1.md puts the test explorer, run/rerun, timeout handling and
// failure navigation in the IDE, and the per-framework knowledge behind them
// in adapters (gtest / catch2 / boost-test / ctest). The boundary is the same
// one drawn for debuggers: the *protocol* is the host's, the *dialect* is the
// plugin's.
//
// What stays in the host: one QProcess per run, the timeout timer, merging
// stdout and stderr in arrival order, the tree view, the status column and
// jumping to a failure's file:line. That code is identical whichever
// framework runs, and a plugin implementing it would need the whole
// controller rather than an interface.
//
// What moves here: how to ask a binary for its test list, how to run one case
// or all of them, and how to read the results back. With no adapter loaded
// the IDE can still run an executable, but it cannot name a single case —
// which is the honest meaning of "the framework adapters are pluggable".

#pragma once

#include <QList>
#include <QMetaType>  // Q_DECLARE_INTERFACE / qRegisterMetaType
#include <QObject>    // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// One test case as the framework names it, before it runs.
struct TestCase {
    /// Suite / fixture / CTest group. Empty when the framework is flat
    /// (CTest) or when the provider could not tell.
    QString suite;
    /// The name the framework accepts on its own command line, e.g.
    /// "MathTest.Adds" for gtest or "vector can be resized" for Catch2.
    /// This is the key a run is filtered by, so it must be exact.
    QString name;
    /// Source file the case is declared in, when the discovery output says.
    QString file;
    /// 1-based line, 0 when unknown. Never invented: a wrong line is worse
    /// than none, because the failure jump would land in the wrong place.
    int line = 0;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
};

/// How a case ended.
enum class TestStatus { Passed, Failed, Skipped, Error };

/// One case's result after a run.
struct TestOutcome {
    QString suite;
    QString name;
    TestStatus status = TestStatus::Error;
    /// Wall-clock duration reported by the framework; -1 when it does not say.
    qint64 durationMs = -1;
    /// The first failing assertion, trimmed to one line. Empty for a pass.
    QString message;
    /// Where the failure happened — the host jumps here on double-click.
    QString file;
    int line = 0;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
};

/// One process invocation the host runs verbatim.
struct TestCommand {
    /// Program to start. Empty means "this framework cannot do that" — the
    /// host then reports it instead of running a guess.
    QString program;
    QStringList arguments;

    [[nodiscard]] bool isEmpty() const { return program.isEmpty(); }
};

/// What the host is asked to do. The host fills this in; the provider only
/// reads it, so a new field here never breaks an existing adapter.
struct TestRequest {
    /// The test binary, or the build directory for a runner like ctest.
    QString executable;
    QString workingDirectory;
    /// Empty = every case. Otherwise the framework's own spelling of "just
    /// this one", passed through untouched.
    QString filter;
};

/// Everything one process produced.
///
/// stdout and stderr are merged in arrival order on purpose: gtest prints its
/// failure detail on stdout but a crashed child writes its dying words on
/// stderr, and a parser that saw only one of them would report a green run
/// for a binary that never started.
struct TestRunOutput {
    QString text;
    int exitCode = 0;
    bool timedOut = false;
    /// The process died from a signal / crashed rather than exiting.
    bool crashed = false;
};

/// Framework-specific knowledge: which command lists the cases, which one
/// runs them, and how to read the output back.
///
/// Providers are stateless with respect to a run: the host may call parse()
/// for a log it re-reads from disk months later.
class TestFrameworkProvider {
public:
    virtual ~TestFrameworkProvider() = default;

    /// Stable id matching the manifest's contributes.testFramework.id, e.g.
    /// "gtest". The host keys its framework choice on this string.
    [[nodiscard]] virtual QString id() const = 0;
    /// Human-readable name for the framework combo: "GoogleTest".
    [[nodiscard]] virtual QString label() const = 0;

    /// The command that lists cases. An empty command means the framework
    /// cannot enumerate itself (a plain executable, an old Catch2 build);
    /// the host then shows one runnable row instead of failing.
    [[nodiscard]] virtual TestCommand
    discoverCommand(const TestRequest& request) const = 0;

    /// Read `discoverCommand`'s output. Returning an empty list for a
    /// non-empty output is a parse failure the host reports; returning an
    /// empty list for empty output is a binary with no tests.
    [[nodiscard]] virtual QList<TestCase>
    parseDiscovery(const TestRunOutput& output) const = 0;

    /// The command that runs `request.filter` (or everything when empty).
    [[nodiscard]] virtual TestCommand
    runCommand(const TestRequest& request) const = 0;

    /// Read a run's output. A provider that cannot name cases may return an
    /// empty list and leave the verdict to the exit code; the host then
    /// synthesises one row so the run is still visible.
    [[nodiscard]] virtual QList<TestOutcome>
    parseRun(const TestRunOutput& output) const = 0;
};

/// Per-file line coverage, as read from a coverage report.
struct FileCoverage {
    QString path;
    /// Lines that carry code (instrumented), and how many were executed.
    int linesFound = 0;
    int linesHit = 0;
    /// The line numbers that were never executed — the failure jump target
    /// for "show me what the tests missed".
    QList<int> uncoveredLines;

    [[nodiscard]] double percent() const
    {
        return linesFound == 0 ? 0.0
                               : 100.0 * static_cast<double>(linesHit) /
                                     static_cast<double>(linesFound);
    }
};

/// A whole coverage report.
struct CoverageReport {
    QList<FileCoverage> files;
    int totalLines = 0;
    int totalHit = 0;
    /// The format that was recognised, e.g. "lcov" / "gcov". Empty = nothing
    /// parsed, which is how the host tells "no coverage data" from "0%".
    QString format;

    [[nodiscard]] bool isEmpty() const { return files.isEmpty(); }
    [[nodiscard]] double percent() const
    {
        return totalLines == 0 ? 0.0
                               : 100.0 * static_cast<double>(totalHit) /
                                     static_cast<double>(totalLines);
    }
};

/// Reads coverage reports. `test-core` ships the one that matters for a
/// gcc/clang build (lcov's .info and gcov's .gcov text); a plugin may add
/// another format without the host learning it.
class CoverageProvider {
public:
    virtual ~CoverageProvider() = default;

    [[nodiscard]] virtual QString id() const = 0;
    /// Format names this provider accepts: {"lcov", "gcov"}.
    [[nodiscard]] virtual QStringList formats() const = 0;
    /// Cheap sniff so the host can hand one file to several providers.
    [[nodiscard]] virtual bool canParse(const QString& text) const = 0;
    [[nodiscard]] virtual CoverageReport parse(const QString& text) const = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_METATYPE(LightCpp::Plugin::TestCase)
Q_DECLARE_METATYPE(LightCpp::Plugin::TestOutcome)
Q_DECLARE_METATYPE(LightCpp::Plugin::CoverageReport)

Q_DECLARE_INTERFACE(LightCpp::Plugin::TestFrameworkProvider,
                    "org.lightcpp.TestFrameworkProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::CoverageProvider,
                    "org.lightcpp.CoverageProvider/1.0")
