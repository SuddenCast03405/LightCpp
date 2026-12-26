#include "BasicDiagnosticsParser.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::Basic {

QString BasicDiagnosticsParser::languageId() const
{
    return QStringLiteral("basic");
}

bool BasicDiagnosticsParser::parseLine(const QString& line,
                                       PluginDiagnostic* out) const
{
    if (out == nullptr || line.isEmpty()) {
        return false;
    }

    // fbc: <file>(<line>) error <code>: <message>
    //      <file>(<line>) warning <code>(<level>): <message>
    // The file part is greedy because a path may itself contain parentheses.
    static const QRegularExpression fbc(
        QStringLiteral(
            R"(^(.*)\((\d+)\)\s+(fatal\s+)?(error|warning)\s+(\d+)(?:\(\d+\))?\s*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch fbcMatch = fbc.match(line);
    if (fbcMatch.hasMatch()) {
        out->file = fbcMatch.captured(1).trimmed();
        const int number = fbcMatch.captured(2).toInt();
        out->line = number > 0 ? number - 1 : 0;
        out->column = 0;
        out->severity =
            fbcMatch.captured(4).compare(QLatin1String("warning"),
                                         Qt::CaseInsensitive)
                    == 0
                ? 2
                : 1;
        out->message = fbcMatch.captured(6).trimmed();
        return true;
    }

    // fbc driver: error 23: <message> (no source location).
    static const QRegularExpression driver(
        QStringLiteral(
            R"(^(fatal\s+)?(error|warning)\s+(\d+)(?:\(\d+\))?\s*:\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch driverMatch = driver.match(line);
    if (driverMatch.hasMatch()) {
        out->file.clear();
        out->line = 0;
        out->column = 0;
        out->severity =
            driverMatch.captured(2).compare(QLatin1String("warning"),
                                            Qt::CaseInsensitive)
                    == 0
                ? 2
                : 1;
        out->message = driverMatch.captured(4).trimmed();
        return true;
    }

    // GCC shape forwarded from the assembler / linker:
    // <file>:<line>[:<column>]: error: <message>
    static const QRegularExpression gnu(
        QStringLiteral(
            R"(^(.*?):(\d+):(?:(\d+):)?\s*(fatal\s+error|error|warning):\s*(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch gnuMatch = gnu.match(line);
    if (gnuMatch.hasMatch()) {
        out->file = gnuMatch.captured(1).trimmed();
        const int number = gnuMatch.captured(2).toInt();
        const int column = gnuMatch.captured(3).toInt();
        out->line = number > 0 ? number - 1 : 0;
        out->column = column > 0 ? column - 1 : 0;
        out->severity =
            gnuMatch.captured(4).contains(QLatin1String("warning"),
                                          Qt::CaseInsensitive)
                ? 2
                : 1;
        out->message = gnuMatch.captured(5).trimmed();
        return true;
    }

    return false;
}

}  // namespace LightCpp::Plugin::Basic
