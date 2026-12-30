#include "CargoTestProvider.hpp"

#include <QHash>
#include <QRegularExpression>

namespace LightCpp::Plugins::RustTest {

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

/// `test adds ... ok` / `test subs ... FAILED` / `... ignored`
const QRegularExpression& verdictLine()
{
    static const QRegularExpression re(
        QStringLiteral("^test\\s+(\\S+)\\s+\\.\\.\\.\\s+(ok|FAILED|ignored)"));
    return re;
}

/// `thread 'subs' panicked at src/lib.rs:12:5:`
const QRegularExpression& panicLine()
{
    static const QRegularExpression re(
        QStringLiteral("^thread '([^']+)' panicked at (.*?):(\\d+):(\\d+):?$"));
    return re;
}

}  // namespace

QString CargoTestProvider::id() const
{
    return QStringLiteral("cargo-test");
}

QString CargoTestProvider::label() const
{
    return QStringLiteral("cargo test");
}

TestCommand CargoTestProvider::discoverCommand(const TestRequest& request) const
{
    Q_UNUSED(request);
    return {QStringLiteral("cargo"),
            {QStringLiteral("test"), QStringLiteral("--"),
             QStringLiteral("--list")}};
}

QList<TestCase> CargoTestProvider::parseDiscovery(const TestRunOutput& output) const
{
    QList<TestCase> cases;
    static const QRegularExpression caseRe(
        QStringLiteral("^(\\S+):\\s+test$"));
    for (const QString& raw : lines(output.text)) {
        const QString line = raw.trimmed();
        const auto match = caseRe.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        TestCase testCase;
        testCase.name = match.captured(1);
        cases.append(testCase);
    }
    return cases;
}

TestCommand CargoTestProvider::runCommand(const TestRequest& request) const
{
    QStringList arguments{QStringLiteral("test")};
    QStringList libtest;
    if (!request.filter.isEmpty()) {
        arguments << request.filter;
        libtest << QStringLiteral("--exact");
    }
    if (request.parallelJobs > 0) {
        libtest << QStringLiteral("--test-threads")
                << QString::number(request.parallelJobs);
    }
    if (!libtest.isEmpty()) {
        arguments << QStringLiteral("--") << libtest;
    }
    return {QStringLiteral("cargo"), arguments};
}

QList<TestOutcome> CargoTestProvider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    QHash<QString, QPair<QString, int>> panics;
    for (const QString& raw : lines(output.text)) {
        const QString line = raw.trimmed();
        const auto verdict = verdictLine().match(line);
        if (verdict.hasMatch()) {
            TestOutcome outcome;
            outcome.name = verdict.captured(1);
            const QString status = verdict.captured(2);
            outcome.status = status == QLatin1String("ok")
                                 ? TestStatus::Passed
                                 : status == QLatin1String("ignored")
                                       ? TestStatus::Skipped
                                       : TestStatus::Failed;
            const auto panic = panics.constFind(outcome.name);
            if (outcome.status == TestStatus::Failed
                && panic != panics.constEnd()) {
                outcome.file = panic->first;
                outcome.line = panic->second;
                outcome.message = QStringLiteral("panicked at %1:%2")
                                      .arg(outcome.file)
                                      .arg(outcome.line);
            }
            outcomes.append(outcome);
            continue;
        }
        const auto panic = panicLine().match(line);
        if (panic.hasMatch()) {
            panics.insert(panic.captured(1),
                          {panic.captured(2), panic.captured(3).toInt()});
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
            outcome.message = QStringLiteral("cargo test crashed");
        }
        outcomes.append(outcome);
    }
    return outcomes;
}

}  // namespace LightCpp::Plugins::RustTest
