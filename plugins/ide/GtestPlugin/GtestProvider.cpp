#include "GtestProvider.hpp"

#include "TestOutputSupport.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::Gtest {

namespace {

/// `[       OK ] Suite.Case (0 ms)` and its FAILED / SKIPPED siblings.
///
/// The summary at the end of a run repeats `[  FAILED  ] Suite.Case` **without**
/// the duration, which is what keeps these two lists apart: only a line that
/// carries "(N ms)" is a per-case verdict, the bare ones are a recap. Matching
/// on the bracket alone would double-count every failure.
const QRegularExpression& resultLine()
{
    static const QRegularExpression re(
        QStringLiteral("^\\[\\s+(OK|FAILED|SKIPPED)\\s+\\]\\s+(.+?)\\s+\\((\\d+)"
                       "\\s*ms\\)\\s*$"));
    return re;
}

/// `[ RUN      ] Suite.Case`
const QRegularExpression& runLine()
{
    static const QRegularExpression re(
        QStringLiteral("^\\[\\s+RUN\\s+\\]\\s+(.+?)\\s*$"));
    return re;
}

/// `/src/math_test.cpp:14: Failure`
///
/// Deliberately greedy on the path: a Windows location is
/// `C:\src\math_test.cpp:14: Failure` and a non-greedy path group would stop
/// at the drive colon, reporting file "C" and line 0.
const QRegularExpression& failureLocation()
{
    static const QRegularExpression re(
        QStringLiteral("^(.*):(\\d+):\\s*Failure\\s*$"));
    return re;
}

/// `Suite.Case` -> `Suite`; empty when the name carries no dot.
QString suiteOf(const QString& name)
{
    const int dot = name.indexOf(QLatin1Char('.'));
    return dot <= 0 ? QString() : name.left(dot);
}

qint64 durationOf(const QString& ms)
{
    bool ok = false;
    const qint64 value = ms.toLongLong(&ok);
    return ok ? value : -1;
}

}  // namespace

QString GtestProvider::id() const
{
    return QStringLiteral("gtest");
}

QString GtestProvider::label() const
{
    return QStringLiteral("GoogleTest");
}

QString GtestProvider::filterFor(const QString& name)
{
    return name;
}

TestCommand GtestProvider::discoverCommand(const TestRequest& request) const
{
    // Colour is disabled in both commands: the parser reads fixed prefixes,
    // and a terminal-coloured run wraps "[ RUN ]" in escape codes.
    return {request.executable,
            {QStringLiteral("--gtest_list_tests"),
             QStringLiteral("--gtest_color=no")}};
}

QList<TestCase> GtestProvider::parseDiscovery(const TestRunOutput& output) const
{
    QList<TestCase> cases;
    QString suite;
    for (const QString& raw : Support::lines(output.text)) {
        if (raw.trimmed().isEmpty()) {
            continue;
        }
        // A suite header starts in column 0 and ends with '.', e.g.
        // "MathTest." or "Typed/0." — everything else at column 0 is the
        // "Running main() from ..." banner.
        if (!raw.startsWith(QLatin1Char(' ')) && !raw.startsWith(QLatin1Char('\t'))) {
            const QString text = raw.trimmed();
            if (text.endsWith(QLatin1Char('.'))) {
                suite = text.left(text.size() - 1);
            }
            continue;
        }
        QString name = raw.trimmed();
        // Value-parameterized suites annotate the case: "Case/0  # GetParam() = 4".
        const int comment = name.indexOf(QStringLiteral("  # "));
        if (comment > 0) {
            name = name.left(comment).trimmed();
        }
        // A comment line on its own ("# GetParam() = 4") is not a case.
        if (name.isEmpty() || name.startsWith(QLatin1Char('#'))) {
            continue;
        }
        TestCase testCase;
        testCase.suite = suite;
        testCase.name = suite.isEmpty() ? name : suite + QLatin1Char('.') + name;
        // gtest never prints a source location in --gtest_list_tests output;
        // inventing one would make the failure jump land on line 0.
        cases.append(testCase);
    }
    return cases;
}

TestCommand GtestProvider::runCommand(const TestRequest& request) const
{
    QStringList arguments{QStringLiteral("--gtest_color=no")};
    if (!request.filter.isEmpty()) {
        arguments << QStringLiteral("--gtest_filter=%1").arg(filterFor(request.filter));
    }
    return {request.executable, arguments};
}

QString GtestProvider::structuredOutputFormat() const
{
    // gtest writes JUnit XML (--gtest_output=xml:...). The host may capture
    // it from stdout when the binary is built to do so.
    return QStringLiteral("junit");
}

QList<TestOutcome> GtestProvider::parseStructuredOutput(
    const QString& text) const
{
    QList<TestOutcome> outcomes;
    for (const StructuredTestEvent& event : parseJUnitXmlTestEvents(text)) {
        if (!event.isValid()) {
            continue;
        }
        TestOutcome outcome;
        outcome.suite = event.suite;
        outcome.name = event.suite.isEmpty()
                           ? event.name
                           : event.suite + QLatin1Char('.') + event.name;
        outcome.status = event.status;
        outcome.durationMs = event.durationMs;
        outcome.file = event.file;
        outcome.line = event.line;
        outcome.message = event.diff.hasDiff()
                              ? QStringLiteral("expected: %1 | actual: %2")
                                    .arg(event.diff.expected,
                                         event.diff.actual)
                              : event.message;
        outcomes.append(outcome);
    }
    return outcomes;
}

QList<TestOutcome> GtestProvider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    // The assertion detail: gtest prints the location on one line and the
    // explanation on the next. Holding it until the "[  FAILED  ]" line means
    // a failure whose location was never printed (an uncaught exception says
    // "unknown file: Failure") still carries its message.
    QString pendingFile;
    int pendingLine = 0;
    QString pendingMessage;
    bool expectMessage = false;

    for (const QString& line : Support::lines(output.text)) {
        const auto result = resultLine().match(line);
        if (result.hasMatch()) {
            const QString verdict = result.captured(1);
            TestOutcome outcome;
            outcome.name = result.captured(2);
            outcome.suite = suiteOf(outcome.name);
            outcome.durationMs = durationOf(result.captured(3));
            if (verdict == QLatin1String("OK")) {
                outcome.status = TestStatus::Passed;
            } else if (verdict == QLatin1String("SKIPPED")) {
                outcome.status = TestStatus::Skipped;
            } else {
                outcome.status = TestStatus::Failed;
                outcome.file = pendingFile;
                outcome.line = pendingLine;
                outcome.message = pendingMessage;
            }
            outcomes.append(outcome);
            pendingFile.clear();
            pendingLine = 0;
            pendingMessage.clear();
            expectMessage = false;
            continue;
        }

        const auto run = runLine().match(line);
        if (run.hasMatch()) {
            // A new case is starting: whatever the previous one left pending
            // belongs to it, not to this one.
            expectMessage = false;
            continue;
        }

        const auto location = failureLocation().match(line);
        if (location.hasMatch()) {
            pendingFile = location.captured(1).trimmed();
            pendingLine = location.captured(2).toInt();
            expectMessage = true;
            continue;
        }

        if (expectMessage) {
            const QString detail = line.trimmed();
            if (!detail.isEmpty()) {
                pendingMessage = Support::oneLine(detail);
                expectMessage = false;
            }
        }
    }

    // A run that died before printing any verdict still has to show up as a
    // failure: the count of cases that never reported is the signal.
    if (outcomes.isEmpty() && (!output.text.isEmpty() || output.exitCode != 0)) {
        TestOutcome outcome;
        outcome.name = QStringLiteral("(whole run)");
        outcome.status = (output.exitCode == 0 && !output.crashed && !output.timedOut)
                             ? TestStatus::Passed
                             : TestStatus::Failed;
        if (output.timedOut) {
            outcome.message = QStringLiteral("timed out");
        } else if (output.crashed) {
            outcome.message = QStringLiteral("the test binary crashed");
        }
        outcomes.append(outcome);
    }
    return outcomes;
}

}  // namespace LightCpp::Plugin::Gtest
