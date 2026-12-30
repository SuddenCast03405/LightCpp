#include "CtestProvider.hpp"

#include "TestOutputSupport.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

/// The LABELS property of one `--show-only=json-v1` entry, in ctest's order.
QStringList labelsOf(const QJsonObject& test)
{
    const QJsonArray properties =
        test.value(QStringLiteral("properties")).toArray();
    for (const auto& property : properties) {
        const QJsonObject entry = property.toObject();
        if (entry.value(QStringLiteral("name")).toString()
            != QLatin1String("LABELS")) {
            continue;
        }
        QStringList labels;
        for (const auto& value : entry.value(QStringLiteral("value")).toArray()) {
            const QString label = value.toString().trimmed();
            if (!label.isEmpty()) {
                labels.append(label);
            }
        }
        return labels;
    }
    return {};
}

/// `--show-only=json-v1` output, or an empty list when `text` is not that.
///
/// Only the fields the tree needs are read: the name (the filter key) and the
/// labels. The command line, fixtures and the rest are ignored on purpose —
/// a parser that modelled all of ctest's schema would break on the next CMake
/// release for no user-visible gain.
QList<TestCase> parseJsonDiscovery(const QString& text)
{
    QList<TestCase> cases;
    QJsonParseError error{};
    const QJsonDocument document =
        QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return cases;
    }
    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("kind")).toString()
        != QLatin1String("ctestInfo")) {
        return cases;
    }
    for (const auto& value : root.value(QStringLiteral("tests")).toArray()) {
        const QJsonObject test = value.toObject();
        TestCase testCase;
        testCase.name = test.value(QStringLiteral("name")).toString().trimmed();
        if (testCase.name.isEmpty()) {
            continue;
        }
        testCase.tags = labelsOf(test);
        // The first label doubles as the suite heading: a project that labels
        // its tests ("unit" / "integration") gets a two-level tree for free,
        // and an unlabelled one stays flat, which is what it is.
        if (!testCase.tags.isEmpty()) {
            testCase.suite = testCase.tags.first();
        }
        cases.append(testCase);
    }
    return cases;
}

/// The plain-text list printed by `ctest -N`, kept as a fallback for a build
/// tree whose ctest predates `--show-only=json-v1`.
QList<TestCase> parseTextDiscovery(const QString& text)
{
    QList<TestCase> cases;
    for (const QString& line : Support::lines(text)) {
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
        testCase.name = match.captured(2);
        cases.append(testCase);
    }
    return cases;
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
    //
    // json-v1 rather than the numbered text list: it is the only listing that
    // carries each test's LABELS, which are what the tree groups by and what a
    // label run selects. parseDiscovery() still reads the text form, so a
    // build tree configured by an older ctest keeps working.
    Q_UNUSED(request);
    return {QStringLiteral("ctest"), {QStringLiteral("--show-only=json-v1")}};
}

QList<TestCase> CtestProvider::parseDiscovery(const TestRunOutput& output) const
{
    if (output.text.trimmed().startsWith(QLatin1Char('{'))) {
        const QList<TestCase> cases = parseJsonDiscovery(output.text);
        if (!cases.isEmpty()) {
            return cases;
        }
    }
    return parseTextDiscovery(output.text);
}

TestCommand CtestProvider::runCommand(const TestRequest& request) const
{
    QStringList arguments{QStringLiteral("--output-on-failure")};
    if (!request.filter.isEmpty()) {
        arguments << QStringLiteral("-R") << filterFor(request.filter);
    }
    if (!request.label.isEmpty()) {
        arguments << QStringLiteral("-L") << request.label;
    }
    if (request.parallelJobs > 0) {
        arguments << QStringLiteral("-j")
                  << QString::number(request.parallelJobs);
    }
    if (request.perTestTimeoutSec > 0) {
        arguments << QStringLiteral("--timeout")
                  << QString::number(request.perTestTimeoutSec);
    }
    return {QStringLiteral("ctest"), arguments};
}

TestCommand CtestProvider::rerunFailedCommand(const TestRequest& request,
                                              const QStringList& failed) const
{
    if (failed.isEmpty()) {
        return {};
    }
    // One anchored alternative per case, each escaped on its own: building the
    // pattern from the joined names and escaping afterwards would escape the
    // `|` separators too and match nothing.
    QStringList alternatives;
    alternatives.reserve(failed.size());
    for (const QString& name : failed) {
        alternatives << QStringLiteral("^%1$").arg(QRegularExpression::escape(name));
    }
    TestRequest filtered = request;
    filtered.filter.clear();
    TestCommand command = runCommand(filtered);
    command.arguments << QStringLiteral("-R")
                      << alternatives.join(QLatin1Char('|'));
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
