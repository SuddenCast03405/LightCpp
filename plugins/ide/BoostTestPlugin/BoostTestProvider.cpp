#include "BoostTestProvider.hpp"

#include "TestOutputSupport.hpp"

#include <QMap>
#include <QRegularExpression>

namespace LightCpp::Plugin::BoostTest {

namespace {

/// `file.cpp(12): error: in "Suite/case": check a == b has failed`
/// and the location-less `error: in "Suite/case": ...`
const QRegularExpression& locatedError()
{
    static const QRegularExpression re(QStringLiteral(
        "^(.*?)\\((\\d+)\\):\\s*(?:fatal\\s+)?error:\\s*in\\s*\"([^\"]*)\":\\s*(.*)$"));
    return re;
}

const QRegularExpression& bareError()
{
    static const QRegularExpression re(
        QStringLiteral("^(?:fatal\\s+)?error:\\s*in\\s*\"([^\"]*)\":\\s*(.*)$"));
    return re;
}

const QRegularExpression& enteringCase()
{
    static const QRegularExpression re(
        QStringLiteral("^Entering test case\\s+\"([^\"]*)\""));
    return re;
}

const QRegularExpression& leavingCase()
{
    static const QRegularExpression re(
        QStringLiteral("^Leaving test case\\s+\"([^\"]*)\""));
    return re;
}

const QRegularExpression& enteringSuite()
{
    static const QRegularExpression re(
        QStringLiteral("^Entering test suite\\s+\"([^\"]*)\""));
    return re;
}

const QRegularExpression& leavingSuite()
{
    static const QRegularExpression re(
        QStringLiteral("^Leaving test suite\\s+\"([^\"]*)\""));
    return re;
}

QString joinPath(const QStringList& suites, const QString& name)
{
    if (suites.isEmpty()) {
        return name;
    }
    return suites.join(QLatin1Char('/')) + QLatin1Char('/') + name;
}

}  // namespace

QString BoostTestProvider::id() const
{
    return QStringLiteral("boost-test");
}

QString BoostTestProvider::label() const
{
    return QStringLiteral("Boost.Test");
}

TestCommand BoostTestProvider::discoverCommand(const TestRequest& request) const
{
    return {request.executable, {QStringLiteral("--list_content")}};
}

QList<TestCase> BoostTestProvider::parseDiscovery(const TestRunOutput& output) const
{
    // --list_content is a tree: indentation is the only structure it carries,
    // and a "*" suffix marks an enabled case. Two passes, because whether an
    // entry is a suite or a case is decided by the line *after* it.
    struct Entry {
        int level = 0;
        QString name;
    };
    QList<Entry> entries;
    for (const QString& raw : Support::lines(output.text)) {
        QString text = raw.trimmed();
        if (text.isEmpty()) {
            continue;
        }
        if (text.endsWith(QLatin1Char('*'))) {
            text.chop(1);
            text = text.trimmed();
        }
        Entry entry;
        entry.level = Support::indentWidth(raw) / 4;
        entry.name = text;
        entries.append(entry);
    }

    QList<TestCase> cases;
    QMap<int, QString> suites;  // level -> suite name, for the current branch
    for (int i = 0; i < entries.size(); ++i) {
        const Entry& entry = entries.at(i);
        const bool isSuite =
            i + 1 < entries.size() && entries.at(i + 1).level > entry.level;
        if (entry.level == 0) {
            // The master test suite: a root, not a name any case contains.
            suites.clear();
            continue;
        }
        if (isSuite) {
            // Opening a branch discards every suite recorded deeper than it.
            for (auto it = suites.upperBound(entry.level); it != suites.end();) {
                it = suites.erase(it);
            }
            suites.insert(entry.level, entry.name);
            continue;
        }
        QStringList path;
        for (int level = 1; level < entry.level; ++level) {
            if (suites.contains(level)) {
                path.append(suites.value(level));
            }
        }
        TestCase testCase;
        testCase.suite = path.join(QLatin1Char('/'));
        testCase.name = joinPath(path, entry.name);
        cases.append(testCase);
    }
    return cases;
}

TestCommand BoostTestProvider::runCommand(const TestRequest& request) const
{
    // test_suite log level is what prints the Entering/Leaving pair the
    // parser keys on; the default ("error") prints only failures, which would
    // leave every passing case invisible.
    QStringList arguments{QStringLiteral("--log_level=test_suite"),
                          QStringLiteral("--report_level=detailed")};
    if (!request.filter.isEmpty()) {
        arguments << QStringLiteral("--run_test=%1").arg(request.filter);
    }
    return {request.executable, arguments};
}

TestCommand BoostTestProvider::rerunFailedCommand(const TestRequest& request,
                                                 const QStringList& failed) const
{
    if (failed.isEmpty()) {
        return {};
    }
    // `--run_test=a,b` is Boost.Test's union of paths; a path is the case's
    // full "suite/case" name, which is what the discovery prints.
    TestRequest filtered = request;
    filtered.filter = failed.join(QLatin1Char(','));
    return runCommand(filtered);
}

QString BoostTestProvider::structuredOutputFormat() const
{
    return QStringLiteral("junit");
}

QList<TestOutcome> BoostTestProvider::parseStructuredOutput(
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
                           : event.suite + QLatin1Char('/') + event.name;
        outcome.status = event.status;
        outcome.durationMs = event.durationMs;
        outcome.file = event.file;
        outcome.line = event.line;
        outcome.message = event.message;
        outcomes.append(outcome);
    }
    return outcomes;
}

QList<TestOutcome> BoostTestProvider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    QStringList suites;
    QString current;
    QMap<QString, int> indexByName;

    for (const QString& line : Support::lines(output.text)) {
        const QString text = line.trimmed();
        if (text.isEmpty()) {
            continue;
        }

        if (const auto match = enteringSuite().match(text); match.hasMatch()) {
            suites.append(match.captured(1));
            continue;
        }
        if (const auto match = leavingSuite().match(text); match.hasMatch()) {
            if (!suites.isEmpty()) {
                suites.removeLast();
            }
            continue;
        }
        if (const auto match = enteringCase().match(text); match.hasMatch()) {
            current = joinPath(suites, match.captured(1));
            if (!indexByName.contains(current)) {
                TestOutcome outcome;
                outcome.name = current;
                outcome.suite = suites.join(QLatin1Char('/'));
                outcome.status = TestStatus::Passed;
                outcomes.append(outcome);
                indexByName.insert(current, outcomes.size() - 1);
            }
            continue;
        }
        if (const auto match = leavingCase().match(text); match.hasMatch()) {
            current.clear();
            continue;
        }
        if (const auto match = locatedError().match(text); match.hasMatch()) {
            const QString path = match.captured(3);
            if (!indexByName.contains(path)) {
                TestOutcome outcome;
                outcome.name = path;
                outcome.suite = suites.join(QLatin1Char('/'));
                outcomes.append(outcome);
                indexByName.insert(path, outcomes.size() - 1);
            }
            TestOutcome& outcome = outcomes[indexByName.value(path)];
            outcome.status = TestStatus::Failed;
            outcome.file = match.captured(1).trimmed();
            outcome.line = match.captured(2).toInt();
            if (outcome.message.isEmpty()) {
                outcome.message = Support::oneLine(match.captured(4));
            }
            continue;
        }
        if (const auto match = bareError().match(text); match.hasMatch()) {
            const QString path = match.captured(1);
            if (!indexByName.contains(path)) {
                TestOutcome outcome;
                outcome.name = path;
                outcome.suite = suites.join(QLatin1Char('/'));
                outcomes.append(outcome);
                indexByName.insert(path, outcomes.size() - 1);
            }
            TestOutcome& outcome = outcomes[indexByName.value(path)];
            outcome.status = TestStatus::Failed;
            if (outcome.message.isEmpty()) {
                outcome.message = Support::oneLine(match.captured(2));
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
            outcome.message = QStringLiteral("the test binary crashed");
        }
        outcomes.append(outcome);
    }
    return outcomes;
}

}  // namespace LightCpp::Plugin::BoostTest
