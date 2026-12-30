#include "GoTestProvider.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugins::GoTest {

using LightCpp::Plugin::TestCase;
using LightCpp::Plugin::TestCommand;
using LightCpp::Plugin::TestOutcome;
using LightCpp::Plugin::TestRequest;
using LightCpp::Plugin::TestRunOutput;
using LightCpp::Plugin::TestStatus;

namespace {

QStringList lines(const QString& text)
{
    return text.split(QLatin1Char('\n'));
}

/// `--- PASS: TestAdds (0.00s)` / `--- FAIL: TestAdds/sub (0.00s)`
const QRegularExpression& verdictLine()
{
    static const QRegularExpression re(
        QStringLiteral("^---\\s+(PASS|FAIL|SKIP):\\s+(\\S+)\\s+\\(([0-9.]+)s\\)"));
    return re;
}

/// `    math_test.go:12: expected 3, got 4`
const QRegularExpression& detailLine()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s+([^\\s:][^:]*\\.go):(\\d+):\\s*(.*)$"));
    return re;
}

}  // namespace

QString GoTestProvider::id() const
{
    return QStringLiteral("go-test");
}

QString GoTestProvider::label() const
{
    return QStringLiteral("go test");
}

TestCommand GoTestProvider::discoverCommand(const TestRequest& request) const
{
    Q_UNUSED(request);
    return {QStringLiteral("go"),
            {QStringLiteral("test"), QStringLiteral("-list"),
             QStringLiteral(".*"), QStringLiteral("./...")}};
}

QList<TestCase> GoTestProvider::parseDiscovery(const TestRunOutput& output) const
{
    QList<TestCase> cases;
    static const QRegularExpression caseRe(
        QStringLiteral("^(Test|Benchmark|Example)[A-Za-z0-9_/]*$"));
    for (const QString& raw : lines(output.text)) {
        const QString line = raw.trimmed();
        if (!caseRe.match(line).hasMatch()) {
            continue;
        }
        TestCase testCase;
        testCase.name = line;
        cases.append(testCase);
    }
    return cases;
}

TestCommand GoTestProvider::runCommand(const TestRequest& request) const
{
    QStringList arguments{QStringLiteral("test"), QStringLiteral("-v")};
    if (!request.filter.isEmpty()) {
        arguments << QStringLiteral("-run")
                  << QStringLiteral("^%1$").arg(QRegularExpression::escape(
                         request.filter));
    } else {
        arguments << QStringLiteral("./...");
    }
    if (request.perTestTimeoutSec > 0) {
        arguments << QStringLiteral("-timeout")
                  << QStringLiteral("%1s").arg(request.perTestTimeoutSec);
    }
    return {QStringLiteral("go"), arguments};
}

QList<TestOutcome> GoTestProvider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    QString current;
    // Go prints the failure detail *before* the "--- FAIL" line, so it is
    // held until the verdict arrives rather than read after it.
    QString pendingFile;
    int pendingLine = 0;
    QString pendingMessage;
    for (const QString& raw : lines(output.text)) {
        const QString line = raw.trimmed();
        const auto verdict = verdictLine().match(line);
        if (verdict.hasMatch()) {
            TestOutcome outcome;
            outcome.name = verdict.captured(2);
            const QString status = verdict.captured(1);
            outcome.status = status == QLatin1String("PASS")
                                 ? TestStatus::Passed
                                 : status == QLatin1String("SKIP")
                                       ? TestStatus::Skipped
                                       : TestStatus::Failed;
            outcome.durationMs =
                qRound(verdict.captured(3).toDouble() * 1000.0);
            if (outcome.status == TestStatus::Failed) {
                outcome.file = pendingFile;
                outcome.line = pendingLine;
                outcome.message = pendingMessage;
            }
            outcomes.append(outcome);
            current = outcome.name;
            pendingFile.clear();
            pendingLine = 0;
            pendingMessage.clear();
            continue;
        }
        if (line.startsWith(QLatin1String("=== RUN"))) {
            current = line.mid(7).trimmed();
            pendingFile.clear();
            pendingLine = 0;
            pendingMessage.clear();
            continue;
        }
        const auto detail = detailLine().match(raw);
        if (detail.hasMatch() && pendingMessage.isEmpty()) {
            pendingFile = detail.captured(1);
            pendingLine = detail.captured(2).toInt();
            pendingMessage = detail.captured(3).trimmed();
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
            outcome.message = QStringLiteral("go test crashed");
        }
        outcomes.append(outcome);
    }
    return outcomes;
}

double GoTestProvider::coveragePercent(const QString& text)
{
    static const QRegularExpression re(
        QStringLiteral("coverage:\\s+([0-9.]+)%\\s+of\\s+statements"));
    const auto match = re.match(text);
    return match.hasMatch() ? match.captured(1).toDouble() : -1.0;
}

}  // namespace LightCpp::Plugins::GoTest
