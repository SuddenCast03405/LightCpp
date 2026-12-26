#include "BasicTokenScan.hpp"

namespace LightCpp::Plugin::Basic::TokenScan {
namespace {

/// Index of the `'` of the `'/` that closes a block comment, or -1.
int closingBlockComment(const QString& text, int from)
{
    const int size = static_cast<int>(text.size());
    for (int i = from; i + 1 < size; ++i) {
        if (text[i] == u'\'' && text[i + 1] == u'/') {
            return i;
        }
    }
    return -1;
}

/// Index of the quote that closes the literal opened before `from`, or -1.
/// FreeBASIC follows the classic BASIC habit of doubling a quote inside a
/// literal (`"say ""hi"""`), so a doubled pair is skipped rather than treated
/// as the end.
int closingQuote(const QString& text, int from)
{
    const int size = static_cast<int>(text.size());
    for (int i = from; i < size; ++i) {
        if (text[i] != u'"') {
            continue;
        }
        if (i + 1 < size && text[i + 1] == u'"') {
            ++i;
            continue;
        }
        return i;
    }
    return -1;
}

bool isRemAt(const QString& text, int index)
{
    if (index + 3 > text.size()) {
        return false;
    }
    if (text.mid(index, 3).compare(QLatin1String("rem"), Qt::CaseInsensitive)
        != 0) {
        return false;
    }
    if (index > 0) {
        const QChar before = text[index - 1];
        if (!before.isSpace() && before != QLatin1Char(':')) {
            return false;
        }
    }
    if (index + 3 < text.size()) {
        const QChar after = text[index + 3];
        if (!after.isSpace() && after != QLatin1Char(':')) {
            return false;
        }
    }
    return true;
}

/// A `#` is a preprocessor directive only when it is the first non-blank
/// character: `x = a # b` is not one.
bool isDirectiveLine(const QString& text, int index)
{
    for (int i = 0; i < index; ++i) {
        if (!text[i].isSpace()) {
            return false;
        }
    }
    return true;
}

}  // namespace

Line scan(const QString& text, bool startsInsideBlockComment)
{
    Line line;
    const int size = static_cast<int>(text.size());
    int i = 0;

    if (startsInsideBlockComment) {
        const int close = closingBlockComment(text, 0);
        if (close < 0) {
            if (size > 0) {
                line.spans.append(Span{0, size, Kind::BlockComment});
            }
            line.endsInsideBlockComment = true;
            return line;
        }
        line.spans.append(Span{0, close + 2, Kind::BlockComment});
        i = close + 2;
    } else {
        int first = 0;
        while (first < size && text[first].isSpace()) {
            ++first;
        }
        if (first < size && text[first] == QLatin1Char('#')
            && isDirectiveLine(text, first)) {
            line.spans.append(Span{first, size - first, Kind::Directive});
            return line;
        }
    }

    while (i < size) {
        const QChar c = text[i];

        if (c == QLatin1Char('/') && i + 1 < size
            && text[i + 1] == QLatin1Char('\'')) {
            const int close = closingBlockComment(text, i + 2);
            if (close < 0) {
                line.spans.append(Span{i, size - i, Kind::BlockComment});
                line.endsInsideBlockComment = true;
                break;
            }
            line.spans.append(Span{i, close + 2 - i, Kind::BlockComment});
            i = close + 2;
            continue;
        }

        if (c == QLatin1Char('\'')) {
            line.spans.append(Span{i, size - i, Kind::LineComment});
            break;
        }

        if (c == QLatin1Char('"')) {
            const int close = closingQuote(text, i + 1);
            if (close < 0) {
                ++i;
                continue;
            }
            line.spans.append(Span{i, close + 1 - i, Kind::Literal});
            i = close + 1;
            continue;
        }

        if ((c == QLatin1Char('r') || c == QLatin1Char('R'))
            && isRemAt(text, i)) {
            line.spans.append(Span{i, size - i, Kind::LineComment});
            break;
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

}  // namespace LightCpp::Plugin::Basic::TokenScan
