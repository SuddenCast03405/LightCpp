#include "CtestProvider.hpp"

#include "CtestPresets.hpp"
#include "TestOutputSupport.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::Ctest {

namespace {

/// `  Test #12: MathTest.Adds`
///
/// Two spaces between "Test" and "#" are what ctest 3.x prints for numbering
/// purposes; older builds print one. Both are accepted.
const QRegularExpression& discoveryLine()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*Test\\s+#(\\d+):\\s+(.+?)\\s*$"));
    return re;
}

/// `2/2 Test #2: MathTest.Adds ............***Failed    0.01 sec`
///
/// The verdict is matched before the trailing time rather than after the
/// name, because the dots ctest pads with are part of no field: a name that
/// ends in a full stop would otherwise lose its last character.
const QRegularExpression& runLine()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*\\d+/\\d+\\s+Test\\s+#\\d+:\\s+(.*?)\\s+"
                       "(?:\\.{2,}\\s*)?\\*{0,3}"
                       "(Passed|Failed|Timeout|Exception|Not Run|Skipped)"
                       "(?::\\s*(\\S+))?\\s+([0-9.]+)\\s+sec\\s*$"));
    return re;
}

bool isFailureTime(const QString& status)
{
    return status == QLatin1String("Failed") || status == QLatin1String("Timeout") ||
           status == QLatin1String("Exception") || status == QLatin1String("Not Run");
}

}  // namespace

QString CtestProvider::id() const
{
    return QStringLiteral("ctest");
}

QString CtestProvider::label() const
{
    return QStringLiteral("CTest");
}

QString CtestProvider::filterFor(const QString& name)
{
    return QStringLiteral("^%1$").arg(QRegularExpression::escape(name));
}

TestCommand CtestProvider::discoverCommand(const TestRequest& request) const
{
    // The build directory is not part of the command: the host runs this with
    // request.workingDirectory as the process' working directory, which is
    // where CTestTestfile.cmake lives.
    QStringList arguments{QStringLiteral("-N")};
    if (!request.labels.isEmpty()) {
        arguments << QStringLiteral("-L")
                  << request.labels.join(QLatin1Char('|'));
    }
    return {QStringLiteral("ctest"), arguments};
}

QList<TestCase> CtestProvider::parseDiscovery(const TestRunOutput& output) const
{
    QList<TestCase> cases;
    for (const QString& line : Support::lines(output.text)) {
        // "Total Tests: 2" ends the list and would otherwise be skipped by the
        // regex anyway; stopping there keeps a name that starts with "Test"
        // from being read out of the footer.
        if (line.trimmed().startsWith(QLatin1String("Total Tests:"))) {
            break;
        }
        const auto match = discoveryLine().match(line);
        if (!match.hasMatch()) {
            continue;
        }
        TestCase testCase;
        // CTest has no suites, but it does have labels; using the label as a
        // suite would need `ctest --show-only=json-v1`, which is a second
        // process for a feature the tree view does not need. Flat it is.
        testCase.name = match.captured(2);
        cases.append(testCase);
    }
    return cases;
}

TestCommand CtestProvider::runCommand(const TestRequest& request) const
{
    const CtestPreset preset =
        findCtestPreset(request.workingDirectory, request.preset);
    QStringList arguments;
    if (preset.outputOnFailure || preset.name.isEmpty()) {
        arguments << QStringLiteral("--output-on-failure");
    }
    if (request.rerunFailed) {
        arguments << QStringLiteral("--rerun-failed");
    }
    if (!request.filter.isEmpty()) {
        arguments << QStringLiteral("-R") << filterFor(request.filter);
    } else if (!preset.includeName.isEmpty()) {
        arguments << QStringLiteral("-R") << preset.includeName;
    }
    if (!request.labels.isEmpty()) {
        arguments << QStringLiteral("-L")
                  << request.labels.join(QLatin1Char('|'));
    } else if (!preset.includeLabels.isEmpty()) {
        arguments << QStringLiteral("-L")
                  << preset.includeLabels.join(QLatin1Char('|'));
    }
    if (!preset.excludeName.isEmpty()) {
        arguments << QStringLiteral("-E") << preset.excludeName;
    }
    if (!preset.excludeLabels.isEmpty()) {
        arguments << QStringLiteral("-LE")
                  << preset.excludeLabels.join(QLatin1Char('|'));
    }
    const int jobs = request.jobs > 0 ? request.jobs : preset.jobs;
    if (jobs > 0) {
        arguments << QStringLiteral("-j") << QString::number(jobs);
    }
    const int timeout =
        request.timeoutSeconds > 0 ? request.timeoutSeconds
                                   : preset.timeoutSeconds;
    if (timeout > 0) {
        arguments << QStringLiteral("--timeout") << QString::number(timeout);
    }
    if (!preset.outputJUnitFile.isEmpty()) {
        arguments << QStringLiteral("--output-junit")
                  << preset.outputJUnitFile;
    }

    TestCommand command{QStringLiteral("ctest"), arguments};
    command.environment = preset.environment;
    for (auto it = request.environment.begin();
         it != request.environment.end(); ++it) {
        command.environment.insert(it.key(), it.value());
    }
    return command;
}

QList<TestOutcome> CtestProvider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    for (const QString& line : Support::lines(output.text)) {
        const auto match = runLine().match(line);
        if (!match.hasMatch()) {
            continue;
        }
        TestOutcome outcome;
        outcome.name = match.captured(1).trimmed();
        const QString status = match.captured(2);
        const QString detail = match.captured(3);
        if (status == QLatin1String("Passed")) {
            outcome.status = TestStatus::Passed;
        } else if (status == QLatin1String("Skipped")) {
            outcome.status = TestStatus::Skipped;
        } else {
            outcome.status = isFailureTime(status) ? TestStatus::Failed
                                                   : TestStatus::Error;
            outcome.message = detail.isEmpty()
                                  ? status
                                  : QStringLiteral("%1: %2").arg(status, detail);
        }
        outcome.durationMs =
            qRound(match.captured(4).toDouble() * 1000.0);
        outcomes.append(outcome);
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
            outcome.message = QStringLiteral("ctest crashed");
        } else if (output.exitCode != 0) {
            outcome.message = QStringLiteral("ctest exited with %1")
                                  .arg(output.exitCode);
        }
        outcomes.append(outcome);
    }
    return outcomes;
}

}  // namespace LightCpp::Plugin::Ctest
