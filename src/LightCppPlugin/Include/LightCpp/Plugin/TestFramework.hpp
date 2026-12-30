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

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QMetaType>  // Q_DECLARE_INTERFACE / qRegisterMetaType
#include <QObject>    // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>
#include <QXmlStreamReader>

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
    /// Grouping labels the framework attaches to the case: CTest's LABELS
    /// property, Catch2's `[tags]`. Empty when the framework is flat. They are
    /// what the tree groups by and what a label run selects.
    QStringList tags;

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
    /// A label selection (CTest `-L`), empty = every label. Kept apart from
    /// `filter` because the two are different axes: a run can ask for the
    /// "unit" label *and* a name pattern, and folding them into one string
    /// would force the host to guess which the user meant.
    QString label;
    /// How many cases the runner may execute at once (`ctest -j N`).
    /// 0 = the tool's own default (serial for ctest), not "unlimited".
    int parallelJobs = 0;
    /// Per-case time limit in seconds (`ctest --timeout S`). Distinct from the
    /// host's whole-process timeout: this one lets the runner mark one slow
    /// case as failed and carry on with the rest.
    int perTestTimeoutSec = 0;
    /// Extra environment for the child process, as KEY=VALUE entries. A test
    /// that needs ASAN_OPTIONS or a data directory should not have to wrap
    /// itself in a script.
    QStringList environment;
    /// Seed for a framework that randomises execution order or data
    /// (Catch2 `--rng-seed`, gtest `--gtest_shuffle_seed`). 0 = leave it to
    /// the framework. Repeating a failure needs the seed that produced it,
    /// which is why this is a value the user can pin rather than a random
    /// number chosen per run.
    int randomSeed = 0;
    /// Where the framework should write its machine-readable report, when the
    /// host asked for one (see `structuredOutputFormat()`). Empty = plain
    /// output only. The host owns the file: it creates the directory, reads
    /// the report after the run and deletes it. The adapter only spells the
    /// flag, because the flag is the dialect and the file lifetime is not.
    QString structuredOutputPath;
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

/// One benchmark row a run printed (Catch2's BENCHMARK table).
///
/// Kept out of TestOutcome on purpose: a benchmark has no pass/fail verdict,
/// and folding it into the tree as a "passed test" would inflate the counts
/// and hide that the run measured nothing.
struct BenchmarkResult {
    QString name;
    /// Mean and standard deviation of one iteration, in nanoseconds. -1 when
    /// the framework printed something this parser could not convert.
    qint64 meanNs = -1;
    qint64 stdDevNs = -1;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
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

    /// The command that re-runs only `failed`, when the framework can select
    /// several cases in one invocation. The default is "cannot": the host then
    /// re-runs a single failed case through runCommand(), which is always
    /// correct and merely slower. Each adapter spells its own separator —
    /// gtest joins with ':', Catch2 and Boost.Test with ',', CTest with a
    /// regex alternation — which is exactly why this belongs here and not in
    /// the host.
    [[nodiscard]] virtual TestCommand
    rerunFailedCommand(const TestRequest& request,
                       const QStringList& failed) const
    {
        (void)request;
        (void)failed;
        return {};
    }

    /// Optional structured output format emitted when requested by the host.
    [[nodiscard]] virtual QString structuredOutputFormat() const { return {}; }
    /// Optional parser for structured output (JUnit XML / GTest JSON).
    [[nodiscard]] virtual QList<TestOutcome>
    parseStructuredOutput(const QString& text) const
    {
        (void)text;
        return {};
    }

    /// Optional: the benchmark rows a run printed. Frameworks without
    /// benchmarks (and the default) return nothing, which is why the host
    /// shows no benchmark section for them.
    [[nodiscard]] virtual QList<BenchmarkResult>
    parseBenchmarks(const TestRunOutput& output) const
    {
        (void)output;
        return {};
    }
};

/// Structured failure diff attached to an assertion failure (API-08).
struct TestFailureDiff {
    QString expected;
    QString actual;
    QString rawMessage;

    [[nodiscard]] bool hasDiff() const
    {
        return !expected.isEmpty() || !actual.isEmpty();
    }
};

/// Preferred structured output encoding for test runs (API-08).
enum class StructuredTestOutputFormat {
    PlainText,
    JUnitXml,
    GTestJson,
};

/// Structured event parsed from JUnit XML or GoogleTest JSON (API-08).
struct StructuredTestEvent {
    QString suite;
    QString name;
    TestStatus status = TestStatus::Passed;
    qint64 durationMs = -1;
    QString message;
    QString file;
    int line = 0;
    TestFailureDiff diff;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
};

/// Parse JUnit XML test report into structured events (API-08).
[[nodiscard]] inline QList<StructuredTestEvent>
parseJUnitXmlTestEvents(const QString& xmlText)
{
    QList<StructuredTestEvent> events;
    QXmlStreamReader reader(xmlText);
    QString currentSuite;
    StructuredTestEvent current;
    bool inTestCase = false;

    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const auto tag = reader.name();
            const auto attrs = reader.attributes();
            if (tag == QLatin1String("testsuite")) {
                currentSuite = attrs.value(QLatin1String("name")).toString();
            } else if (tag == QLatin1String("testcase")) {
                inTestCase = true;
                current = StructuredTestEvent{};
                current.suite = attrs.hasAttribute(QLatin1String("classname"))
                                    ? attrs.value(QLatin1String("classname")).toString()
                                    : currentSuite;
                current.name = attrs.value(QLatin1String("name")).toString();
                if (attrs.hasAttribute(QLatin1String("time"))) {
                    bool ok = false;
                    const double secs =
                        attrs.value(QLatin1String("time")).toDouble(&ok);
                    if (ok) {
                        current.durationMs = static_cast<qint64>(secs * 1000.0);
                    }
                }
                current.file = attrs.value(QLatin1String("file")).toString();
                if (attrs.hasAttribute(QLatin1String("line"))) {
                    current.line = attrs.value(QLatin1String("line")).toInt();
                }
                current.status = TestStatus::Passed;
            } else if (inTestCase
                       && (tag == QLatin1String("failure")
                           || tag == QLatin1String("error"))) {
                current.status = (tag == QLatin1String("failure"))
                                     ? TestStatus::Failed
                                     : TestStatus::Error;
                const QString msg =
                    attrs.value(QLatin1String("message")).toString();
                const QString body =
                    reader.readElementText(QXmlStreamReader::IncludeChildElements);
                current.message = msg.isEmpty() ? body.trimmed() : msg;
                current.diff.rawMessage = body.trimmed();
            } else if (inTestCase && tag == QLatin1String("skipped")) {
                current.status = TestStatus::Skipped;
                current.message =
                    attrs.value(QLatin1String("message")).toString();
            }
        } else if (token == QXmlStreamReader::EndElement
                   && reader.name() == QLatin1String("testcase")
                   && inTestCase) {
            if (current.isValid()) {
                events.append(current);
            }
            inTestCase = false;
        }
    }
    return events;
}

/// Parse GoogleTest JSON report into structured events (API-08).
[[nodiscard]] inline QList<StructuredTestEvent>
parseGTestJsonTestEvents(const QString& jsonText)
{
    QList<StructuredTestEvent> events;
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return events;
    }
    const QJsonArray suites =
        doc.object().value(QStringLiteral("testsuites")).toArray();
    for (const auto& suiteVal : suites) {
        const QJsonObject suiteObj = suiteVal.toObject();
        const QString suiteName =
            suiteObj.value(QStringLiteral("name")).toString();
        const QJsonArray cases =
            suiteObj.value(QStringLiteral("testsuite")).toArray();
        for (const auto& caseVal : cases) {
            const QJsonObject caseObj = caseVal.toObject();
            StructuredTestEvent ev;
            ev.suite = suiteName;
            ev.name = caseObj.value(QStringLiteral("name")).toString();
            const QString timeStr =
                caseObj.value(QStringLiteral("time")).toString();
            if (timeStr.endsWith(QLatin1Char('s'))) {
                bool ok = false;
                const double secs =
                    timeStr.left(timeStr.size() - 1).toDouble(&ok);
                if (ok) {
                    ev.durationMs = static_cast<qint64>(secs * 1000.0);
                }
            }
            ev.file = caseObj.value(QStringLiteral("file")).toString();
            ev.line = caseObj.value(QStringLiteral("line")).toInt();
            const QString statusStr =
                caseObj.value(QStringLiteral("status")).toString().toUpper();
            const QJsonArray failures =
                caseObj.value(QStringLiteral("failures")).toArray();
            if (statusStr == QLatin1String("NOTRUN")
                || statusStr == QLatin1String("SKIPPED")) {
                ev.status = TestStatus::Skipped;
            } else if (!failures.isEmpty()) {
                ev.status = TestStatus::Failed;
                const QString failMsg =
                    failures.first().toObject().value(QStringLiteral("failure")).toString();
                ev.message = failMsg.section(QLatin1Char('\n'), 0, 0).trimmed();
                ev.diff.rawMessage = failMsg.trimmed();
            } else {
                ev.status = TestStatus::Passed;
            }
            if (ev.isValid()) {
                events.append(ev);
            }
        }
    }
    return events;
}

/// Per-file line coverage, as read from a coverage report.
struct FileCoverage {
    QString path;
    /// Lines that carry code (instrumented), and how many were executed.
    int linesFound = 0;
    int linesHit = 0;
    /// The line numbers that were never executed — the failure jump target
    /// for "show me what the tests missed".
    QList<int> uncoveredLines;
    /// Functions and branches, when the report format carries them. Zero
    /// means the format did not report that dimension, not "none exist".
    int functionsFound = 0;
    int functionsHit = 0;
    int branchesFound = 0;
    int branchesHit = 0;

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
    int totalFunctions = 0;
    int totalFunctionsHit = 0;
    int totalBranches = 0;
    int totalBranchesHit = 0;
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

/// Line hit record for structured coverage overlays (API-08).
struct LineCoveragePoint {
    int line = 0;
    int hitCount = 0;
};

/// Branch hit record for structured coverage overlays (API-08).
struct BranchCoveragePoint {
    int line = 0;
    int block = 0;
    int branch = 0;
    int hitCount = -1;  // -1 indicates not executed / "-" in lcov
};

/// Rich coverage map containing line and branch points (API-08).
struct StructuredCoverageMap {
    QString format;
    QList<FileCoverage> files;
    QMap<QString, QList<LineCoveragePoint>> lineHitsByFile;
    QMap<QString, QList<BranchCoveragePoint>> branchHitsByFile;

    [[nodiscard]] bool isEmpty() const
    {
        return files.isEmpty() && lineHitsByFile.isEmpty()
               && branchHitsByFile.isEmpty();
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

    /// Optional structured line+branch parser; default builds line entries from
    /// parse(text) and extracts lcov BRDA branch hits when format is lcov.
    [[nodiscard]] virtual StructuredCoverageMap
    parseStructured(const QString& text) const
    {
        StructuredCoverageMap out;
        const CoverageReport report = parse(text);
        out.format = report.format;
        out.files = report.files;
        QString currentFile;
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (const QString& raw : lines) {
            const QString line = raw.trimmed();
            if (line.startsWith(QLatin1String("SF:"))) {
                currentFile = line.mid(3).trimmed();
            } else if (line.startsWith(QLatin1String("DA:")) && !currentFile.isEmpty()) {
                const QStringList parts = line.mid(3).split(QLatin1Char(','));
                if (parts.size() >= 2) {
                    out.lineHitsByFile[currentFile].append(
                        LineCoveragePoint{parts[0].toInt(), parts[1].toInt()});
                }
            } else if (line.startsWith(QLatin1String("BRDA:")) && !currentFile.isEmpty()) {
                const QStringList parts = line.mid(5).split(QLatin1Char(','));
                if (parts.size() >= 4) {
                    const int count = (parts[3] == QLatin1String("-"))
                                          ? -1
                                          : parts[3].toInt();
                    out.branchHitsByFile[currentFile].append(
                        BranchCoveragePoint{parts[0].toInt(), parts[1].toInt(),
                                            parts[2].toInt(), count});
                }
            } else if (line == QLatin1String("end_of_record")) {
                currentFile.clear();
            }
        }
        return out;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_METATYPE(LightCpp::Plugin::TestCase)
Q_DECLARE_METATYPE(LightCpp::Plugin::TestOutcome)
Q_DECLARE_METATYPE(LightCpp::Plugin::CoverageReport)

Q_DECLARE_INTERFACE(LightCpp::Plugin::TestFrameworkProvider,
                    "org.lightcpp.TestFrameworkProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::CoverageProvider,
                    "org.lightcpp.CoverageProvider/1.0")
