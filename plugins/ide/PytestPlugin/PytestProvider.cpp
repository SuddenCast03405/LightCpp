#include "PytestProvider.hpp"

#include <QRegularExpression>
#include <QStringList>

namespace LightCpp::Plugins::Pytest {

using LightCpp::Plugin::TestCase;
using LightCpp::Plugin::TestCommand;
using LightCpp::Plugin::TestOutcome;
using LightCpp::Plugin::TestRequest;
using LightCpp::Plugin::TestRunOutput;
using LightCpp::Plugin::TestStatus;

namespace {

QString python(const TestRequest& request)
{
    return request.executable.trimmed().isEmpty() ? QStringLiteral("python3")
                                                  : request.executable;
}

/// `tests/test_math.py::test_add PASSED [ 50%]`
const QRegularExpression& verdictLine()
{
    static const QRegularExpression re(QStringLiteral(
        "^(\\S+::\\S+)\\s+(PASSED|FAILED|ERROR|SKIPPED|XFAIL|XPASS)\\b"));
    return re;
}

/// `tests/test_math.py:12: AssertionError`
const QRegularExpression& failureLocation()
{
    static const QRegularExpression re(
        QStringLiteral("^(\\S+\\.py):(\\d+):\\s*(.*)$"));
    return re;
}

QString suiteOf(const QString& id)
{
    return id.section(QStringLiteral("::"), 0, 0);
}

}  // namespace

QString PytestProvider::id() const
{
    return QStringLiteral("pytest");
}

QString PytestProvider::label() const
{
    return QStringLiteral("pytest");
}

TestCommand PytestProvider::discoverCommand(const TestRequest& request) const
{
    return {python(request),
            {QStringLiteral("-m"), QStringLiteral("pytest"),
             QStringLiteral("--collect-only"), QStringLiteral("-q")}};
}

QList<TestCase> PytestProvider::parseDiscovery(const TestRunOutput& output) const
{
    QList<TestCase> cases;
    for (const QString& raw : output.text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('='))
            || line.contains(QLatin1String(" test collected"))
            || line.contains(QLatin1String(" tests collected"))
            || line.startsWith(QLatin1String("no tests ran"))) {
            continue;
        }
        const int separator = line.indexOf(QStringLiteral("::"));
        if (separator <= 0) {
            continue;
        }
        TestCase testCase;
        testCase.suite = line.left(separator);
        testCase.name = line;
        cases.append(testCase);
    }
    return cases;
}

TestCommand PytestProvider::runCommand(const TestRequest& request) const
{
    QStringList arguments{QStringLiteral("-m"), QStringLiteral("pytest"),
                          QStringLiteral("-v")};
    if (!request.filter.isEmpty()) {
        arguments << request.filter;
    }
    if (!request.labels.isEmpty()) {
        arguments << QStringLiteral("-m")
                  << request.labels.join(QStringLiteral(" and "));
    }
    if (request.timeoutSeconds > 0) {
        // pytest-timeout is common but optional; passing it only when the
        // user configured a timeout keeps the default run working without it.
        arguments << QStringLiteral("--timeout")
                  << QString::number(request.timeoutSeconds);
    }
    return {python(request), arguments};
}

QList<TestOutcome> PytestProvider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    int current = -1;

    for (const QString& raw : output.text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (const auto verdict = verdictLine().match(line); verdict.hasMatch()) {
            TestOutcome outcome;
            outcome.name = verdict.captured(1);
            outcome.suite = suiteOf(outcome.name);
            const QString status = verdict.captured(2);
            if (status == QLatin1String("PASSED") || status == QLatin1String("XFAIL")) {
                outcome.status = TestStatus::Passed;
            } else if (status == QLatin1String("SKIPPED")) {
                outcome.status = TestStatus::Skipped;
            } else {
                outcome.status = TestStatus::Failed;
            }
            outcomes.append(outcome);
            current = outcomes.size() - 1;
            continue;
        }
        if (current < 0 || outcomes.at(current).status != TestStatus::Failed) {
            continue;
        }
        if (line.startsWith(QLatin1String("E   "))) {
            outcomes[current].message = line.mid(4).trimmed();
            continue;
        }
        if (const auto location = failureLocation().match(line); location.hasMatch()) {
            outcomes[current].file = location.captured(1);
            outcomes[current].line = location.captured(2).toInt();
            if (outcomes[current].message.isEmpty()) {
                outcomes[current].message = location.captured(3).trimmed();
            }
        }
    }

    if (outcomes.isEmpty() && (!output.text.isEmpty() || output.exitCode != 0)) {
        TestOutcome outcome;
        outcome.name = QStringLiteral("(whole run)");
        outcome.status = (output.exitCode == 0 && !output.crashed && !output.timedOut)
                             ? TestStatus::Passed
                             : TestStatus::Failed;
        if (output.timedOut) {
            outcome.message = QStringLiteral("timed out");
        } else if (output.crashed) {
            outcome.message = QStringLiteral("the test process crashed");
        }
        outcomes.append(outcome);
    }
    return outcomes;
}

QString PytestProvider::structuredOutputFormat() const
{
    return QStringLiteral("junit");
}

}  // namespace LightCpp::Plugins::Pytest
