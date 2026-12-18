#include "Catch2Provider.hpp"

#include "TestOutputSupport.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::Catch2 {

namespace {

/// `  1 test case` / `12 test cases` — the footer of --list-tests.
const QRegularExpression& caseCountLine()
{
    static const QRegularExpression re(QStringLiteral("^\\d+\\s+test\\s+cases?\\b"));
    return re;
}

/// A "----…" rule. Catch2 draws one above and one below every test's name.
bool isRule(const QString& line)
{
    const QString text = line.trimmed();
    if (text.size() < 10) {
        return false;
    }
    for (const QChar ch : text) {
        if (ch != QLatin1Char('-')) {
            return false;
        }
    }
    return true;
}

/// `math_test.cpp:12: FAILED:` and the older `math_test.cpp(12): FAILED:`
const QRegularExpression& failureLine()
{
    static const QRegularExpression re(
        QStringLiteral("^(.*?)(?::|\\(|\\s\\()(\\d+)(?::|\\)):?\\s*FAILED:?\\s*$"));
    return re;
}

/// `[tag]` groups at the end of a name, as --list-tests prints them.
QString withoutTags(const QString& name)
{
    static const QRegularExpression re(QStringLiteral("(?:\\s*\\[[^\\]]*\\])+\\s*$"));
    QString text = name;
    text.remove(re);
    return text.trimmed();
}

}  // namespace

QString Catch2Provider::id() const
{
    return QStringLiteral("catch2");
}

QString Catch2Provider::label() const
{
    return QStringLiteral("Catch2");
}

TestCommand Catch2Provider::discoverCommand(const TestRequest& request) const
{
    return {request.executable, {QStringLiteral("--list-tests")}};
}

QList<TestCase> Catch2Provider::parseDiscovery(const TestRunOutput& output) const
{
    QList<TestCase> cases;
    for (const QString& raw : Support::lines(output.text)) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || caseCountLine().match(line).hasMatch()) {
            continue;
        }
        // The header of the list, and the "Matching test cases:" variant
        // printed when --list-tests is given a spec.
        if (line.startsWith(QLatin1String("All available test cases")) ||
            line.startsWith(QLatin1String("Matching test cases")) ||
            line.startsWith(QLatin1String("No test cases matched"))) {
            continue;
        }
        TestCase testCase;
        testCase.name = withoutTags(line);
        if (!testCase.name.isEmpty()) {
            cases.append(testCase);
        }
    }
    return cases;
}

TestCommand Catch2Provider::runCommand(const TestRequest& request) const
{
    // Colour is left to Catch2's own detection (it disables it when stdout is
    // not a terminal) and stripped anyway: passing a flag that a given Catch2
    // version does not know would turn the run into a usage error.
    if (request.filter.isEmpty()) {
        return {request.executable, {}};
    }
    return {request.executable, {request.filter}};
}

QList<TestOutcome> Catch2Provider::parseRun(const TestRunOutput& output) const
{
    QList<TestOutcome> outcomes;
    QString current;  // the test whose block we are inside
    bool expectMessage = false;

    auto findOrAdd = [&outcomes](const QString& name) -> TestOutcome& {
        for (TestOutcome& outcome : outcomes) {
            if (outcome.name == name) {
                return outcome;
            }
        }
        TestOutcome outcome;
        outcome.name = name;
        outcome.status = TestStatus::Passed;  // until a failure says otherwise
        outcomes.append(outcome);
        return outcomes.last();
    };

    const QStringList lines = Support::lines(output.text);
    for (int i = 0; i < lines.size(); ++i) {
        const QString& line = lines.at(i);
        // A test's name is the line *sandwiched between two rules*. Reading
        // "the line after a rule" instead would eat the first line of the
        // block — which is the assertion failure for a failing test.
        if (isRule(line) && i + 2 < lines.size() && isRule(lines.at(i + 2)) &&
            !lines.at(i + 1).trimmed().isEmpty()) {
            current = lines.at(i + 1).trimmed();
            findOrAdd(current);
            expectMessage = false;
            i += 2;
            continue;
        }
        const QString text = line.trimmed();
        if (text.isEmpty() || isRule(line)) {
            continue;
        }
        const auto failure = failureLine().match(line);
        if (failure.hasMatch() && !current.isEmpty()) {
            TestOutcome& outcome = findOrAdd(current);
            outcome.status = TestStatus::Failed;
            outcome.file = failure.captured(1).trimmed();
            outcome.line = failure.captured(2).toInt();
            expectMessage = true;
            continue;
        }
        if (expectMessage) {
            TestOutcome& outcome = findOrAdd(current);
            if (outcome.message.isEmpty()) {
                outcome.message = Support::oneLine(text);
            }
            expectMessage = false;
            continue;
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

}  // namespace LightCpp::Plugin::Catch2
