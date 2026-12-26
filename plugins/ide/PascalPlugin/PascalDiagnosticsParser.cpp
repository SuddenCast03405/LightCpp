#include "PascalDiagnosticsParser.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::Pascal {
namespace {

int severityOf(const QString& kind)
{
    if (kind.compare(QLatin1String("warning"), Qt::CaseInsensitive) == 0) {
        return 2;
    }
    if (kind.compare(QLatin1String("note"), Qt::CaseInsensitive) == 0
        || kind.compare(QLatin1String("hint"), Qt::CaseInsensitive) == 0) {
        return 3;
    }
    return 1;  // Error / Fatal
}

}  // namespace

QString PascalDiagnosticsParser::languageId() const
{
    return QStringLiteral("pascal");
}

bool PascalDiagnosticsParser::parseLine(const QString& line,
                                        PluginDiagnostic* out) const
{
    if (out == nullptr || line.isEmpty()) {
        return false;
    }

    // <file>(<line>[,<column>]) <Kind>: <message>
    static const QRegularExpression located(
        QStringLiteral(
            R"(^\s*(.*)\((\d+)(?:,(\d+))?\)\s*:?\s*(Fatal|Error|Warning|Note|Hint)\s*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch locatedMatch = located.match(line);
    if (locatedMatch.hasMatch()) {
        out->file = locatedMatch.captured(1).trimmed();
        const int number = locatedMatch.captured(2).toInt();
        const int column = locatedMatch.captured(3).toInt();
        out->line = number > 0 ? number - 1 : 0;
        out->column = column > 0 ? column - 1 : 0;
        out->severity = severityOf(locatedMatch.captured(4));
        out->message = locatedMatch.captured(5).trimmed();
        return true;
    }

    // <Kind>: <message> without a location.
    static const QRegularExpression driver(
        QStringLiteral(
            R"(^\s*(Fatal|Error|Warning|Note|Hint)\s*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch driverMatch = driver.match(line);
    if (driverMatch.hasMatch()) {
        out->file.clear();
        out->line = 0;
        out->column = 0;
        out->severity = severityOf(driverMatch.captured(1));
        out->message = driverMatch.captured(2).trimmed();
        return true;
    }

    return false;
}

}  // namespace LightCpp::Plugin::Pascal
