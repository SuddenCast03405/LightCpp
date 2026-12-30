#include "BoostSupport.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::BoostTest {

QList<DataTestCase> dataTestCases(const QString& sourceText)
{
    QList<DataTestCase> cases;
    static const QRegularExpression declarationRe(QStringLiteral(
        "BOOST_DATA_TEST_CASE(?:_WITH_DATASET)?\\s*\\(\\s*([A-Za-z_][A-Za-z0-9_]*)"
        "\\s*,\\s*((?:[^,{}()]|\\([^()]*\\)|\\{[^{}]*\\})+?)\\s*,\\s*([^)]*)\\)"));
    static const QRegularExpression xrangeRe(
        QStringLiteral("xrange\\s*\\(\\s*(\\d+)"));
    static const QRegularExpression braceRe(
        QStringLiteral("\\{([^{}]*)\\}"));

    auto it = declarationRe.globalMatch(sourceText);
    while (it.hasNext()) {
        const auto match = it.next();
        DataTestCase testCase;
        testCase.name = match.captured(1);
        testCase.dataset = match.captured(2).trimmed();
        for (const QString& parameter :
             match.captured(3).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            testCase.params.append(parameter.trimmed());
        }
        if (const auto range = xrangeRe.match(testCase.dataset);
            range.hasMatch()) {
            testCase.count = range.captured(1).toInt();
        } else if (const auto braces = braceRe.match(testCase.dataset);
                   braces.hasMatch()) {
            const QStringList values =
                braces.captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts);
            testCase.count = values.size();
        }
        cases.append(testCase);
    }
    return cases;
}

QStringList dataCaseFilters(const DataTestCase& testCase)
{
    QStringList filters;
    if (testCase.count <= 0) {
        return filters;
    }
    for (int index = 0; index < testCase.count; ++index) {
        filters.append(QStringLiteral("--run_test=%1/%2")
                           .arg(testCase.name)
                           .arg(index));
    }
    return filters;
}

QStringList splitArguments(const QString& text)
{
    QStringList arguments;
    QString current;
    bool quoted = false;
    bool escaped = false;
    for (const QChar character : text) {
        if (escaped) {
            current.append(character);
            escaped = false;
        } else if (character == QLatin1Char('\\')) {
            escaped = true;
        } else if (character == QLatin1Char('"')) {
            quoted = !quoted;
        } else if (character.isSpace() && !quoted) {
            if (!current.isEmpty()) {
                arguments.append(current);
                current.clear();
            }
        } else {
            current.append(character);
        }
    }
    if (!current.isEmpty()) {
        arguments.append(current);
    }
    return arguments;
}

}  // namespace LightCpp::Plugin::BoostTest
