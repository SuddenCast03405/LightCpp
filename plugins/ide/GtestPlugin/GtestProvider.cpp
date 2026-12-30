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

/// `/src/math_test.cpp:14` on its own — the first line of a report's failure
/// message, which does not repeat the word "Failure" the log line carries.
const QRegularExpression& bareLocation()
{
    static const QRegularExpression re(QStringLiteral("^(.*):(\\d+)$"));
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
    if (!request.structuredOutputPath.isEmpty()) {
        // gtest writes the report as it goes, so a run killed by the timeout
        // still leaves the cases it reached. The host treats a truncated
        // report as "no report" rather than as a shorter green run.
        arguments << QStringLiteral("--gtest_output=xml:%1")
                         .arg(request.structuredOutputPath);
    }
    return {request.executable, arguments};
}

TestCommand GtestProvider::rerunFailedCommand(const TestRequest& request,
                                             const QStringList& failed) const
{
    if (failed.isEmpty()) {
        return {};
    }
    // gtest's filter is a colon-separated list of patterns, so one invocation
    // re-runs exactly the cases that failed.
    TestRequest filtered = request;
    filtered.filter = failed.join(QLatin1Char(':'));
    return runCommand(filtered);
}

QString GtestProvider::structuredOutputFormat() const
{
    return QStringLiteral("gtest-xml");
}

QList<TestOutcome> GtestProvider::parseStructuredOutput(const QString& text) const
{
    QList<TestOutcome> outcomes;
    if (text.trimmed().isEmpty()) {
        return outcomes;
    }

    QXmlStreamReader reader(text);
    QString suite;
    QString file;
    int line = 0;
    qint64 durationMs = -1;
    QString name;
    QString failureMessage;
    bool inCase = false;
    bool failed = false;
    bool skipped = false;
    QString detail;

    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.hasError()) {
            // Half a file is worse than none: the cases it does contain would
            // look like the whole run. The caller keeps the text parse.
            return {};
        }
        if (reader.isStartElement()) {
            const auto element = reader.name();
            if (element == QLatin1String("testsuite")) {
                suite = reader.attributes().value(QLatin1String("name")).toString();
            } else if (element == QLatin1String("testcase")) {
                const QXmlStreamAttributes attributes = reader.attributes();
                suite = attributes.value(QLatin1String("classname")).toString();
                const QString caseName =
                    attributes.value(QLatin1String("name")).toString();
                name = suite.isEmpty() ? caseName
                                       : suite + QLatin1Char('.') + caseName;
                file = attributes.value(QLatin1String("file")).toString();
                line = attributes.value(QLatin1String("line")).toInt();
                // gtest writes seconds with sub-millisecond precision, and a
                // fast case is "0." rather than absent: that is a duration of
                // zero, not "the framework did not say".
                bool hasTime = false;
                const double seconds =
                    attributes.value(QLatin1String("time")).toDouble(&hasTime);
                durationMs = hasTime
                                 ? static_cast<qint64>(seconds * 1000.0 + 0.5)
                                 : -1;
                failureMessage.clear();
                failed = false;
                skipped = false;
                detail.clear();
                inCase = true;
            } else if (inCase && element == QLatin1String("failure")) {
                failed = true;
                failureMessage =
                    reader.attributes().value(QLatin1String("message")).toString();
            } else if (inCase && (element == QLatin1String("skipped")
                                  || element == QLatin1String("disabled"))) {
                skipped = true;
            }
        } else if (inCase && reader.isCharacters()) {
            detail += reader.text().toString();
        } else if (reader.isEndElement()) {
            if (reader.name() != QLatin1String("testcase") || !inCase) {
                continue;
            }
            TestOutcome outcome;
            outcome.name = name;
            outcome.suite = suite;
            outcome.durationMs = durationMs;
            outcome.file = file;
            outcome.line = line;
            if (skipped) {
                outcome.status = TestStatus::Skipped;
            } else if (failed) {
                outcome.status = TestStatus::Failed;
                // The attribute carries "file:line" then the assertion text;
                // the CDATA body repeats it with the full multi-line detail.
                // One line is what the tree shows, so the body only fills in
                // when the attribute was empty.
                const QString source =
                    failureMessage.isEmpty() ? detail : failureMessage;
                const QStringList lines = Support::lines(source);
                for (const QString& raw : lines) {
                    const QString candidate = raw.trimmed();
                    if (candidate.isEmpty()
                        || candidate == QLatin1String("Failure")) {
                        continue;
                    }
                    if (const auto location = bareLocation().match(candidate);
                        location.hasMatch()) {
                        if (outcome.file.isEmpty()) {
                            outcome.file = location.captured(1).trimmed();
                            outcome.line = location.captured(2).toInt();
                        }
                        continue;
                    }
                    outcome.message = Support::oneLine(candidate);
                    break;
                }
            } else {
                outcome.status = TestStatus::Passed;
            }
            outcomes.append(outcome);
            inCase = false;
        }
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
