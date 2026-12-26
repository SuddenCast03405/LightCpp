#include "PascalTokenScan.hpp"

namespace LightCpp::Plugin::Pascal::TokenScan {
namespace {

int closingBrace(const QString& text, int from)
{
    return text.indexOf(QLatin1Char('}'), from);
}

int closingParenComment(const QString& text, int from)
{
    const int size = static_cast<int>(text.size());
    for (int i = from; i + 1 < size; ++i) {
        if (text[i] == u'*' && text[i + 1] == u')') {
            return i;
        }
    }
    return -1;
}

/// A doubled apostrophe is an escaped apostrophe, not the end of the string.
int closingQuote(const QString& text, int from)
{
    const int size = static_cast<int>(text.size());
    for (int i = from; i < size; ++i) {
        if (text[i] != QLatin1Char('\'')) {
            continue;
        }
        if (i + 1 < size && text[i + 1] == QLatin1Char('\'')) {
            ++i;
            continue;
        }
        return i;
    }
    return -1;
}

}  // namespace

Line scan(const QString& text, int startState)
{
    Line line;
    const int size = static_cast<int>(text.size());
    int i = 0;

    if (startState == 1) {
        const int close = closingBrace(text, 0);
        if (close < 0) {
            if (size > 0) {
                line.spans.append(Span{0, size, Kind::BlockComment});
            }
            line.endState = 1;
            return line;
        }
        line.spans.append(Span{0, close + 1, Kind::BlockComment});
        i = close + 1;
    } else if (startState == 2) {
        const int close = closingParenComment(text, 0);
        if (close < 0) {
            if (size > 0) {
                line.spans.append(Span{0, size, Kind::BlockComment});
            }
            line.endState = 2;
            return line;
        }
        line.spans.append(Span{0, close + 2, Kind::BlockComment});
        i = close + 2;
    }

    while (i < size) {
        const QChar c = text[i];

        if (c == QLatin1Char('/') && i + 1 < size
            && text[i + 1] == QLatin1Char('/')) {
            line.spans.append(Span{i, size - i, Kind::LineComment});
            break;
        }

        if (c == QLatin1Char('{')) {
            const bool directive = i + 1 < size
                                   && (text[i + 1] == QLatin1Char('$')
                                       || text[i + 1] == QLatin1Char('*'));
            const int close = closingBrace(text, i + 1);
            if (close < 0) {
                line.spans.append(Span{i, size - i,
                                       directive ? Kind::Directive
                                                 : Kind::BlockComment});
                line.endState = 1;
                break;
            }
            line.spans.append(Span{i, close + 1 - i,
                                   directive ? Kind::Directive
                                             : Kind::BlockComment});
            i = close + 1;
            continue;
        }

        if (c == QLatin1Char('(') && i + 1 < size
            && text[i + 1] == QLatin1Char('*')) {
            const bool directive = i + 2 < size
                                   && text[i + 2] == QLatin1Char('$');
            const int close = closingParenComment(text, i + 2);
            if (close < 0) {
                line.spans.append(Span{i, size - i,
                                       directive ? Kind::Directive
                                                 : Kind::BlockComment});
                line.endState = 2;
                break;
            }
            line.spans.append(Span{i, close + 2 - i,
                                   directive ? Kind::Directive
                                             : Kind::BlockComment});
            i = close + 2;
            continue;
        }

        if (c == QLatin1Char('\'')) {
            const int close = closingQuote(text, i + 1);
            if (close < 0) {
                ++i;
                continue;
            }
            line.spans.append(Span{i, close + 1 - i, Kind::Literal});
            i = close + 1;
            continue;
        }

        ++i;
    }

    return line;
}

bool overlapsAny(const QList<Span>& spans, int start, int length)
{
    const int end = start + length;
    for (const Span& span : spans) {
        if (span.start >= end) {
            return false;
        }
        if (span.end() > start) {
            return true;
        }
    }
    return false;
}

}  // namespace LightCpp::Plugin::Pascal::TokenScan
