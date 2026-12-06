// TestOutputSupport — the two text chores every test adapter repeats.
//
// A test runner's output arrives with ANSI colour codes when it thinks it is
// talking to a terminal, and every parser here works line by line. Both are
// three lines of code, and duplicating them in four plugins would mean four
// places to fix when a framework starts emitting a new escape sequence.
//
// Header-only for the same reason as DebuggerProfileSupport: these plugins
// otherwise need nothing but Qt Core, and a shared library would add a
// deployment dependency to each of them.

#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::Support {

/// `text` with ANSI escape sequences removed.
///
/// Only the CSI form (ESC [ ... letter) and the OSC form (ESC ] ... BEL) are
/// stripped, because those are the two that colour and title output. Anything
/// else is left alone: mangling a test *name* that happens to contain a
/// control character is worse than showing its bytes.
inline QString withoutAnsi(const QString& text)
{
    if (!text.contains(QLatin1Char('\x1b'))) {
        return text;
    }
    static const QRegularExpression csi(
        QStringLiteral("\\x1b\\[[0-9;?]*[ -/]*[@-~]"));
    static const QRegularExpression osc(
        QStringLiteral("\\x1b\\][^\x07\x1b]*(?:\x07|\\x1b\\\\)"));
    QString out = text;
    out.remove(csi);
    out.remove(osc);
    return out;
}

/// `text` split into lines, with \r removed and ANSI codes stripped.
///
/// A trailing newline produces no final empty element: a run that ends with
/// "\n" has N lines, not N+1, and every parser here counts lines.
inline QStringList lines(const QString& text)
{
    QString normalized = withoutAnsi(text);
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    QStringList out = normalized.split(QLatin1Char('\n'));
    if (!out.isEmpty() && out.last().isEmpty()) {
        out.removeLast();
    }
    return out;
}

/// The leading indentation width of `line`, counting a tab as four columns.
inline int indentWidth(const QString& line)
{
    int width = 0;
    for (const QChar ch : line) {
        if (ch == QLatin1Char(' ')) {
            ++width;
        } else if (ch == QLatin1Char('\t')) {
            width += 4;
        } else {
            break;
        }
    }
    return width;
}

/// `text` shortened to at most `limit` characters, single line, no trailing
/// whitespace. Used for the one-line message a failure row shows.
inline QString oneLine(const QString& text, int limit = 160)
{
    QString flat = text.simplified();
    if (flat.size() > limit) {
        flat = flat.left(limit - 1) + QChar(0x2026);
    }
    return flat;
}

}  // namespace LightCpp::Plugin::Support
