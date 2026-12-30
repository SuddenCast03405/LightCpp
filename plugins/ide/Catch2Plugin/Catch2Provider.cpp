#include "Catch2Provider.hpp"

#include "TestOutputSupport.hpp"

#include <QRegularExpression>

#include <optional>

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

/// One `[tag]` occurrence; Catch2 never nests brackets.
const QRegularExpression& tagPattern()
{
    static const QRegularExpression re(QStringLiteral("\\[([^\\[\\]]*)\\]"));
    return re;
}

/// Nanoseconds in one of Catch2's duration spellings. The table is printed in
/// whatever unit keeps the numbers readable, so "2.5 us" and "1.2 ms" both
/// have to become nanoseconds before they can be compared.
double durationToNanoseconds(double value, const QString& unit)
{
    if (unit == QLatin1String("us")) {
        return value * 1000.0;
    }
    if (unit == QLatin1String("ms")) {
        return value * 1000.0 * 1000.0;
    }
    if (unit == QLatin1String("s")) {
        return value * 1000.0 * 1000.0 * 1000.0;
    }
    return value;  // "ns"
}

/// The first `<number> <unit>` duration on `line`, in nanoseconds. A line
/// without a unit is not a measurement and yields nothing.
std::optional<double> firstDuration(const QString& line)
{
    static const QRegularExpression re(
        QStringLiteral("([0-9]+(?:\\.[0-9]+)?)\\s*(ns|us|ms|s)\\b"));
    const auto match = re.match(line);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    return durationToNanoseconds(match.captured(1).toDouble(),
                                 match.captured(2));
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
        testCase.name = splitTags(line, &testCase.tags);
        // The first tag doubles as the suite heading, so `[integration]`
        // tests are one collapsible group instead of a flat list. A case with
        // no tags stays at the top level.
        if (!testCase.tags.isEmpty()) {
            testCase.suite = testCase.tags.first();
        }
        if (!testCase.name.isEmpty()) {
            cases.append(testCase);
        }
    }
    return cases;
}

QString Catch2Provider::splitTags(const QString& line, QStringList* tags)
{
    if (tags != nullptr) {
        tags->clear();
        auto it = tagPattern().globalMatch(line);
        while (it.hasNext()) {
            const QString tag = it.next().captured(1).trimmed();
            if (!tag.isEmpty()) {
                tags->append(tag);
            }
        }
    }
    return withoutTags(line);
}

QString Catch2Provider::tagFilter(const QString& tag)
{
    QString name = tag.trimmed();
    if (name.startsWith(QLatin1Char('[')) && name.endsWith(QLatin1Char(']'))) {
        return name;
    }
    return QLatin1Char('[') + name + QLatin1Char(']');
}

TestCommand Catch2Provider::runCommand(const TestRequest& request) const
{
    // Colour is left to Catch2's own detection (it disables it when stdout is
    // not a terminal) and stripped anyway: passing a flag that a given Catch2
    // version does not know would turn the run into a usage error.
    QStringList arguments;
    if (!request.filter.isEmpty()) {
        arguments << request.filter;
    }
    if (request.randomSeed > 0) {
        // A pinned seed is what makes a random-order or random-data failure
        // reproducible, so it is passed on every run rather than only when
        // the user asked for shuffling.
        arguments << QStringLiteral("--rng-seed")
                  << QString::number(request.randomSeed);
    }
    return {request.executable, arguments};
}

QList<BenchmarkResult> Catch2Provider::parseBenchmarks(
    const TestRunOutput& output) const
{
    // Catch2 3.x prints one table for the whole run:
    //
    //   benchmark name        samples    iterations          estimated
    //                  mean          low mean      high mean
    //                std dev       low std dev    high std dev
    //   ---------------------------------------------------------------
    //   push_back                 100             5     1.234 ms
    //                        2.468 us      2.400 us      2.560 us
    //                        0.400 us      0.300 us      0.550 us
    //
    // The header is what anchors the parse: without "samples" on a line the
    // numbers below it are assertion text, not measurements.
    QList<BenchmarkResult> results;
    const QStringList lines = Support::lines(output.text);
    int i = 0;
    for (; i < lines.size(); ++i) {
        const QString header = lines.at(i);
        if (header.contains(QLatin1String("samples"))
            && header.contains(QLatin1String("iterations"))) {
            ++i;
            break;
        }
    }
    if (i >= lines.size()) {
        return results;
    }

    // Skip the two unit captions and the rule between them and the data.
    while (i < lines.size()
           && (lines.at(i).contains(QLatin1String("std dev"))
               || lines.at(i).contains(QLatin1String("mean"))
               || isRule(lines.at(i)))) {
        ++i;
    }

    // Each benchmark is three lines: name + counts + estimate, then mean/low/
    // high, then the standard deviations. A blank line ends the table.
    while (i + 2 < lines.size()) {
        const QString nameLine = lines.at(i);
        if (nameLine.trimmed().isEmpty() || isRule(nameLine)) {
            break;
        }
        BenchmarkResult result;
        // The name is everything before the first run of spaces followed by a
        // digit: benchmark names contain single spaces, the columns do not.
        const int gap = nameLine.indexOf(
            QRegularExpression(QStringLiteral("\\s{2,}(?=[0-9])")));
        result.name = (gap > 0 ? nameLine.left(gap) : nameLine).trimmed();
        if (const auto mean = firstDuration(lines.at(i + 1))) {
            result.meanNs = static_cast<qint64>(*mean);
        }
        if (const auto dev = firstDuration(lines.at(i + 2))) {
            result.stdDevNs = static_cast<qint64>(*dev);
        }
        if (result.isValid()) {
            results.append(result);
        }
        i += 3;
    }
    return results;
}

TestCommand Catch2Provider::rerunFailedCommand(const TestRequest& request,
                                              const QStringList& failed) const
{
    if (failed.isEmpty()) {
        return {};
    }
    // A comma is Catch2's "or" inside one test spec, so one invocation can
    // re-run exactly the failed cases.
    TestRequest filtered = request;
    filtered.filter = failed.join(QLatin1Char(','));
    return runCommand(filtered);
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
