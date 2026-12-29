// MarkdownCore — implementation.

#include "MarkdownCore.hpp"

#include <QChar>
#include <QFileInfo>
#include <QPair>
#include <QRegularExpression>

namespace LightCpp::Plugin::Markdown {

namespace {

[[nodiscard]] int toInt(qsizetype value) noexcept
{
    return static_cast<int>(value);
}

[[nodiscard]] QString escapeHtml(const QString& text)
{
    QString out;
    out.reserve(text.size() + 16);
    for (const QChar ch : text) {
        switch (ch.unicode()) {
        case '&':
            out.append(QLatin1String("&amp;"));
            break;
        case '<':
            out.append(QLatin1String("&lt;"));
            break;
        case '>':
            out.append(QLatin1String("&gt;"));
            break;
        case '"':
            out.append(QLatin1String("&quot;"));
            break;
        default:
            out.append(ch);
            break;
        }
    }
    return out;
}

[[nodiscard]] bool isSafeUrl(const QString& rawUrl)
{
    const QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    if (trimmed.startsWith(QLatin1Char('#'))
        || trimmed.startsWith(QLatin1Char('/'))
        || trimmed.startsWith(QLatin1String("./"))
        || trimmed.startsWith(QLatin1String("../"))) {
        return true;
    }
    const QString lower = trimmed.toLower();
    if (lower.startsWith(QLatin1String("http://"))
        || lower.startsWith(QLatin1String("https://"))
        || lower.startsWith(QLatin1String("mailto:"))) {
        return true;
    }
    // Reject any other explicit scheme (e.g. javascript:, data:).
    const qsizetype colon = trimmed.indexOf(QLatin1Char(':'));
    if (colon < 0) {
        return true;  // Plain relative path.
    }
    const qsizetype slash = trimmed.indexOf(QLatin1Char('/'));
    return slash >= 0 && slash < colon;
}

[[nodiscard]] bool isFenceMarker(const QString& trimmed, QChar* markerChar,
                                 int* count)
{
    if (trimmed.size() < 3) {
        return false;
    }
    const QChar first = trimmed.at(0);
    if (first != QLatin1Char('`') && first != QLatin1Char('~')) {
        return false;
    }
    int n = 0;
    while (n < toInt(trimmed.size()) && trimmed.at(n) == first) {
        ++n;
    }
    if (n < 3) {
        return false;
    }
    if (markerChar != nullptr) {
        *markerChar = first;
    }
    if (count != nullptr) {
        *count = n;
    }
    return true;
}

[[nodiscard]] bool isHorizontalRule(const QString& trimmed)
{
    if (trimmed.size() < 3) {
        return false;
    }
    QChar ruleChar;
    int count = 0;
    for (const QChar ch : trimmed) {
        if (ch.isSpace()) {
            continue;
        }
        if (ch != QLatin1Char('-') && ch != QLatin1Char('*')
            && ch != QLatin1Char('_')) {
            return false;
        }
        if (ruleChar.isNull()) {
            ruleChar = ch;
        } else if (ch != ruleChar) {
            return false;
        }
        ++count;
    }
    return count >= 3;
}

[[nodiscard]] bool isTableSeparatorLine(const QString& trimmed)
{
    if (!trimmed.contains(QLatin1Char('|'))
        || !trimmed.contains(QLatin1Char('-'))) {
        return false;
    }
    static const QRegularExpression kSep(
        QStringLiteral("^\\|?\\s*:?-+:?\\s*(\\|\\s*:?-+:?\\s*)+\\|?$"));
    return kSep.match(trimmed).hasMatch();
}

[[nodiscard]] bool isCjkCodePoint(char32_t cp) noexcept
{
    return (cp >= 0x4E00 && cp <= 0x9FFF)
        || (cp >= 0x3400 && cp <= 0x4DBF)
        || (cp >= 0x3040 && cp <= 0x30FF)
        || (cp >= 0xAC00 && cp <= 0xD7AF);
}

void appendSpan(QList<MarkdownSpan>& spans, qsizetype start, qsizetype length,
                MarkdownSpanKind kind, int level = 0)
{
    if (length > 0) {
        spans.append(MarkdownSpan{toInt(start), toInt(length), kind, level});
    }
}

void scanInline(const QString& line, qsizetype offset,
                QList<MarkdownSpan>& spans, int* nextState)
{
    static const QRegularExpression kInlineCode(QStringLiteral("`[^`]+`"));
    static const QRegularExpression kImage(
        QStringLiteral("!\\[[^\\]]*\\]\\([^)]+\\)"));
    static const QRegularExpression kLink(
        QStringLiteral("(?<!!)\\[[^\\]]+\\]\\([^)]+\\)"));
    static const QRegularExpression kAutoLink(
        QStringLiteral("<(https?://[^>\\s]+|mailto:[^>\\s]+)>"));
    static const QRegularExpression kBoldItalic(
        QStringLiteral("\\*\\*\\*(?!\\s)[^*]+?(?<!\\s)\\*\\*\\*"));
    static const QRegularExpression kBold(
        QStringLiteral("(\\*\\*(?!\\s)[^*]+?(?<!\\s)\\*\\*|__(?!\\s)[^_]+?(?<!\\s)__)"));
    static const QRegularExpression kItalic(
        QStringLiteral("(?<!\\*)\\*(?!\\s|\\*)[^*]+?(?<!\\s|\\*)\\*(?!\\*)|(?<![\\w_])_(?!\\s|_)[^_]+?(?<!\\s|_)_(?![\\w_])"));
    static const QRegularExpression kStrike(
        QStringLiteral("~~(?!\\s)[^~]+?(?<!\\s)~~"));
    static const QRegularExpression kHtmlTag(
        QStringLiteral("</?[A-Za-z][A-Za-z0-9-]*(?:\\s[^<>]*)?/?>"));

    const QString slice = line.mid(offset);
    // Track code spans so nested markers inside backticks are ignored.
    QList<QPair<qsizetype, qsizetype>> protectedRanges;

    auto overlaps = [&](qsizetype s, qsizetype len) {
        const qsizetype e = s + len;
        for (const auto& r : protectedRanges) {
            if (s < r.second && e > r.first) {
                return true;
            }
        }
        return false;
    };

    auto matchPass = [&](const QRegularExpression& re, MarkdownSpanKind kind,
                         bool protect) {
        auto it = re.globalMatch(slice);
        while (it.hasNext()) {
            const auto m = it.next();
            const qsizetype s = offset + m.capturedStart();
            const qsizetype len = m.capturedLength();
            if (overlaps(s, len)) {
                continue;
            }
            appendSpan(spans, s, len, kind);
            if (protect) {
                protectedRanges.append({s, s + len});
            }
        }
    };

    // Inline code wins over everything else.
    matchPass(kInlineCode, MarkdownSpanKind::Code, true);

    // Inline HTML comments (including multi-line comment opener).
    qsizetype pos = 0;
    while (pos < slice.size()) {
        const qsizetype open = slice.indexOf(QLatin1String("<!--"), pos);
        if (open < 0) {
            break;
        }
        if (overlaps(offset + open, 4)) {
            pos = open + 4;
            continue;
        }
        const qsizetype close = slice.indexOf(QLatin1String("-->"), open + 4);
        if (close >= 0) {
            const qsizetype len = (close + 3) - open;
            appendSpan(spans, offset + open, len, MarkdownSpanKind::Comment);
            protectedRanges.append({offset + open, offset + open + len});
            pos = close + 3;
        } else {
            const qsizetype len = slice.size() - open;
            appendSpan(spans, offset + open, len, MarkdownSpanKind::Comment);
            protectedRanges.append({offset + open, offset + open + len});
            if (nextState != nullptr) {
                *nextState = BlockHtmlComment;
            }
            break;
        }
    }

    matchPass(kImage, MarkdownSpanKind::Image, true);
    matchPass(kLink, MarkdownSpanKind::Link, true);
    matchPass(kAutoLink, MarkdownSpanKind::Link, true);
    matchPass(kHtmlTag, MarkdownSpanKind::HtmlTag, false);
    matchPass(kBoldItalic, MarkdownSpanKind::BoldItalic, true);
    matchPass(kBold, MarkdownSpanKind::Bold, true);
    matchPass(kStrike, MarkdownSpanKind::Strike, false);
    matchPass(kItalic, MarkdownSpanKind::Italic, false);

    // Highlight GFM table pipe delimiters outside code/links.
    if (slice.contains(QLatin1Char('|'))) {
        for (qsizetype i = 0; i < slice.size(); ++i) {
            if (slice.at(i) == QLatin1Char('|') && !overlaps(offset + i, 1)) {
                appendSpan(spans, offset + i, 1, MarkdownSpanKind::TablePipe);
            }
        }
    }
}

[[nodiscard]] QString renderInlineHtml(const QString& rawLine)
{
    // Split on inline code spans first so text inside code is escaped verbatim.
    QString out;
    out.reserve(rawLine.size() + 32);

    auto formatNonCode = [](const QString& chunk) {
        QString s = escapeHtml(chunk);
        // Images before links so ![alt](url) isn't turned into ![<a>...</a>].
        static const QRegularExpression kImg(
            QStringLiteral("!\\[([^\\]]*)\\]\\(([^)\\s]+)(?:\\s+&quot;[^&]*&quot;)?\\)"));
        QString replaced;
        qsizetype last = 0;
        auto it = kImg.globalMatch(s);
        while (it.hasNext()) {
            const auto m = it.next();
            replaced.append(s.mid(last, m.capturedStart() - last));
            const QString alt = m.captured(1);
            const QString url = m.captured(2);
            if (isSafeUrl(url)) {
                replaced.append(QStringLiteral("<img src=\"%1\" alt=\"%2\">")
                                    .arg(url, alt));
            } else {
                replaced.append(alt);
            }
            last = m.capturedEnd();
        }
        replaced.append(s.mid(last));
        s = replaced;

        static const QRegularExpression kLink(
            QStringLiteral("\\[([^\\]]+)\\]\\(([^)\\s]+)\\)"));
        replaced.clear();
        last = 0;
        it = kLink.globalMatch(s);
        while (it.hasNext()) {
            const auto m = it.next();
            replaced.append(s.mid(last, m.capturedStart() - last));
            const QString label = m.captured(1);
            const QString url = m.captured(2);
            if (isSafeUrl(url)) {
                replaced.append(QStringLiteral("<a href=\"%1\">%2</a>")
                                    .arg(url, label));
            } else {
                replaced.append(label);
            }
            last = m.capturedEnd();
        }
        replaced.append(s.mid(last));
        s = replaced;

        static const QRegularExpression kBoldItalic(
            QStringLiteral("\\*\\*\\*(?!\\s)([^*]+?)(?<!\\s)\\*\\*\\*"));
        s.replace(kBoldItalic, QStringLiteral("<b><i>\\1</i></b>"));
        static const QRegularExpression kBold(
            QStringLiteral("\\*\\*(?!\\s)([^*]+?)(?<!\\s)\\*\\*|__(?!\\s)([^_]+?)(?<!\\s)__"));
        s.replace(kBold, QStringLiteral("<b>\\1\\2</b>"));
        static const QRegularExpression kStrike(
            QStringLiteral("~~(?!\\s)([^~]+?)(?<!\\s)~~"));
        s.replace(kStrike, QStringLiteral("<s>\\1</s>"));
        static const QRegularExpression kItalic(
            QStringLiteral("(?<!\\*)\\*(?!\\s|\\*)([^*]+?)(?<!\\s|\\*)\\*(?!\\*)"));
        s.replace(kItalic, QStringLiteral("<i>\\1</i>"));
        return s;
    };

    qsizetype pos = 0;
    while (pos < rawLine.size()) {
        const qsizetype open = rawLine.indexOf(QLatin1Char('`'), pos);
        if (open < 0) {
            out.append(formatNonCode(rawLine.mid(pos)));
            break;
        }
        const qsizetype close = rawLine.indexOf(QLatin1Char('`'), open + 1);
        if (close < 0) {
            out.append(formatNonCode(rawLine.mid(pos)));
            break;
        }
        out.append(formatNonCode(rawLine.mid(pos, open - pos)));
        out.append(QStringLiteral("<code>%1</code>")
                       .arg(escapeHtml(rawLine.mid(open + 1, close - open - 1))));
        pos = close + 1;
    }
    return out;
}

[[nodiscard]] QStringList splitTableRow(const QString& line)
{
    QString trimmed = line.trimmed();
    if (trimmed.startsWith(QLatin1Char('|'))) {
        trimmed.remove(0, 1);
    }
    if (trimmed.endsWith(QLatin1Char('|'))) {
        trimmed.chop(1);
    }
    const QStringList rawCells = trimmed.split(QLatin1Char('|'));
    QStringList cells;
    cells.reserve(rawCells.size());
    for (const QString& c : rawCells) {
        cells.append(c.trimmed());
    }
    return cells;
}

}  // namespace

bool isMarkdownFile(const QString& path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == QLatin1String("md")
        || ext == QLatin1String("markdown")
        || ext == QLatin1String("mdown")
        || ext == QLatin1String("mkd");
}

QStringList markdownFilePatterns()
{
    return {
        QStringLiteral("*.md"),
        QStringLiteral("*.markdown"),
        QStringLiteral("*.mdown"),
        QStringLiteral("*.mkd"),
    };
}

QList<MarkdownSpan> scanBlock(const QString& line, int previousState,
                              int blockIndex, int* nextState)
{
    QList<MarkdownSpan> spans;
    int state = BlockNormal;
    if (nextState != nullptr) {
        *nextState = BlockNormal;
    }

    const QString trimmed = line.trimmed();

    // 1. Continuation of YAML front-matter.
    if (previousState == BlockFrontMatter) {
        appendSpan(spans, 0, line.size(), MarkdownSpanKind::FrontMatter);
        if (trimmed == QLatin1String("---") || trimmed == QLatin1String("...")) {
            state = BlockNormal;
        } else {
            state = BlockFrontMatter;
        }
        if (nextState != nullptr) {
            *nextState = state;
        }
        return spans;
    }

    // 2. Start of YAML front-matter (only at line 0).
    if (blockIndex == 0 && trimmed == QLatin1String("---")) {
        appendSpan(spans, 0, line.size(), MarkdownSpanKind::FrontMatter);
        if (nextState != nullptr) {
            *nextState = BlockFrontMatter;
        }
        return spans;
    }

    // 3. Continuation of fenced code block.
    if (previousState == BlockFencedBacktick || previousState == BlockFencedTilde) {
        const QChar want = (previousState == BlockFencedBacktick)
                               ? QLatin1Char('`')
                               : QLatin1Char('~');
        QChar found;
        int n = 0;
        if (isFenceMarker(trimmed, &found, &n) && found == want
            && trimmed.mid(n).trimmed().isEmpty()) {
            appendSpan(spans, 0, line.size(), MarkdownSpanKind::Fence);
            state = BlockNormal;
        } else {
            appendSpan(spans, 0, line.size(), MarkdownSpanKind::Code);
            state = previousState;
        }
        if (nextState != nullptr) {
            *nextState = state;
        }
        return spans;
    }

    // 4. Continuation of multi-line HTML comment.
    if (previousState == BlockHtmlComment) {
        const qsizetype close = line.indexOf(QLatin1String("-->"));
        if (close >= 0) {
            appendSpan(spans, 0, close + 3, MarkdownSpanKind::Comment);
            scanInline(line, close + 3, spans, nextState);
        } else {
            appendSpan(spans, 0, line.size(), MarkdownSpanKind::Comment);
            if (nextState != nullptr) {
                *nextState = BlockHtmlComment;
            }
        }
        return spans;
    }

    // 5. Opening of fenced code block.
    QChar fenceChar;
    int fenceLen = 0;
    if (isFenceMarker(trimmed, &fenceChar, &fenceLen)) {
        const qsizetype indent = line.indexOf(fenceChar);
        appendSpan(spans, indent, fenceLen, MarkdownSpanKind::Fence);
        if (indent + fenceLen < line.size()) {
            appendSpan(spans, indent + fenceLen,
                       line.size() - (indent + fenceLen),
                       MarkdownSpanKind::FenceInfo);
        }
        if (nextState != nullptr) {
            *nextState = (fenceChar == QLatin1Char('`')) ? BlockFencedBacktick
                                                         : BlockFencedTilde;
        }
        return spans;
    }

    // 6. ATX heading (# .. ######).
    static const QRegularExpression kAtxHeading(
        QStringLiteral("^\\s{0,3}(#{1,6})(?:\\s|$)"));
    const auto hMatch = kAtxHeading.match(line);
    if (hMatch.hasMatch()) {
        const int level = toInt(hMatch.captured(1).size());
        appendSpan(spans, 0, line.size(), MarkdownSpanKind::Heading, level);
        return spans;
    }

    // 7. Horizontal rule (---, ***, ___).
    if (isHorizontalRule(trimmed)) {
        appendSpan(spans, 0, line.size(), MarkdownSpanKind::Rule);
        return spans;
    }

    // 8. GFM table separator row.
    if (isTableSeparatorLine(trimmed)) {
        appendSpan(spans, 0, line.size(), MarkdownSpanKind::Rule);
        return spans;
    }

    // 9. Blockquote.
    static const QRegularExpression kQuote(QStringLiteral("^\\s{0,3}(>+)\\s?"));
    const auto qMatch = kQuote.match(line);
    if (qMatch.hasMatch()) {
        appendSpan(spans, 0, qMatch.capturedLength(), MarkdownSpanKind::Quote);
        scanInline(line, qMatch.capturedLength(), spans, nextState);
        return spans;
    }

    // 10. Task list item (- [ ] / - [x]).
    static const QRegularExpression kTask(
        QStringLiteral("^(\\s*(?:[-*+]|\\d+[.)])\\s+)(\\[([ xX])\\])"));
    const auto tMatch = kTask.match(line);
    if (tMatch.hasMatch()) {
        appendSpan(spans, tMatch.capturedStart(1), tMatch.capturedLength(1),
                   MarkdownSpanKind::ListMarker);
        const bool checked =
            tMatch.captured(3).compare(QLatin1String("x"),
                                       Qt::CaseInsensitive)
            == 0;
        appendSpan(spans, tMatch.capturedStart(2), tMatch.capturedLength(2),
                   checked ? MarkdownSpanKind::TaskChecked
                           : MarkdownSpanKind::TaskUnchecked);
        scanInline(line, tMatch.capturedEnd(2), spans, nextState);
        return spans;
    }

    // 11. Unordered / ordered list item.
    static const QRegularExpression kList(
        QStringLiteral("^(\\s*(?:[-*+]|\\d+[.)]))\\s+"));
    const auto lMatch = kList.match(line);
    if (lMatch.hasMatch()) {
        appendSpan(spans, 0, lMatch.capturedLength(1),
                   MarkdownSpanKind::ListMarker);
        scanInline(line, lMatch.capturedEnd(), spans, nextState);
        return spans;
    }

    // 12. Plain paragraph / table row inline scan.
    scanInline(line, 0, spans, nextState);
    return spans;
}

QList<MarkdownHeading> parseOutline(const QString& text)
{
    QList<MarkdownHeading> headings;
    const QStringList lines = text.split(QLatin1Char('\n'));
    static const QRegularExpression kAtx(
        QStringLiteral("^\\s{0,3}(#{1,6})\\s+(.+?)\\s*#*\\s*$"));

    int state = BlockNormal;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i);
        const QString trimmed = line.trimmed();
        if (state == BlockFrontMatter) {
            if (trimmed == QLatin1String("---")
                || trimmed == QLatin1String("...")) {
                state = BlockNormal;
            }
            continue;
        }
        if (i == 0 && trimmed == QLatin1String("---")) {
            state = BlockFrontMatter;
            continue;
        }
        if (state == BlockFencedBacktick || state == BlockFencedTilde) {
            const QChar want = (state == BlockFencedBacktick)
                                   ? QLatin1Char('`')
                                   : QLatin1Char('~');
            QChar found;
            int n = 0;
            if (isFenceMarker(trimmed, &found, &n) && found == want
                && trimmed.mid(n).trimmed().isEmpty()) {
                state = BlockNormal;
            }
            continue;
        }
        QChar fenceChar;
        int fenceLen = 0;
        if (isFenceMarker(trimmed, &fenceChar, &fenceLen)) {
            state = (fenceChar == QLatin1Char('`')) ? BlockFencedBacktick
                                                    : BlockFencedTilde;
            continue;
        }
        const auto m = kAtx.match(line);
        if (m.hasMatch()) {
            headings.append(MarkdownHeading{toInt(m.captured(1).size()),
                                            toInt(i),
                                            m.captured(2).trimmed()});
        }
    }
    return headings;
}

MarkdownStats computeStats(const QString& text)
{
    MarkdownStats stats;
    if (text.isEmpty()) {
        return stats;
    }

    const QStringList lines = text.split(QLatin1Char('\n'));
    stats.lines = toInt(lines.size());
    stats.chars = toInt(text.size());

    static const QRegularExpression kImage(
        QStringLiteral("!\\[[^\\]]*\\]\\([^)]+\\)"));
    static const QRegularExpression kLink(
        QStringLiteral("(?<!!)\\[[^\\]]+\\]\\([^)]+\\)"));
    static const QRegularExpression kTask(
        QStringLiteral("^\\s*(?:[-*+]|\\d+[.)])\\s+\\[([ xX])\\]"));

    int state = BlockNormal;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i);
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            ++stats.nonEmptyLines;
        }

        // Track fenced code blocks.
        if (state == BlockFencedBacktick || state == BlockFencedTilde) {
            const QChar want = (state == BlockFencedBacktick)
                                   ? QLatin1Char('`')
                                   : QLatin1Char('~');
            QChar found;
            int n = 0;
            if (isFenceMarker(trimmed, &found, &n) && found == want
                && trimmed.mid(n).trimmed().isEmpty()) {
                state = BlockNormal;
            }
            continue;
        }
        QChar fenceChar;
        int fenceLen = 0;
        if (isFenceMarker(trimmed, &fenceChar, &fenceLen)) {
            ++stats.codeBlocks;
            state = (fenceChar == QLatin1Char('`')) ? BlockFencedBacktick
                                                    : BlockFencedTilde;
            continue;
        }

        const auto tm = kTask.match(line);
        if (tm.hasMatch()) {
            ++stats.tasksTotal;
            if (tm.captured(1).compare(QLatin1String("x"),
                                       Qt::CaseInsensitive)
                == 0) {
                ++stats.tasksDone;
            }
        }

        auto imgIt = kImage.globalMatch(line);
        while (imgIt.hasNext()) {
            imgIt.next();
            ++stats.images;
        }
        auto linkIt = kLink.globalMatch(line);
        while (linkIt.hasNext()) {
            linkIt.next();
            ++stats.links;
        }

        // Count ASCII/Unicode words and CJK ideographs separately.
        bool inWord = false;
        for (const QChar ch : line) {
            if (isCjkCodePoint(ch.unicode())) {
                ++stats.words;
                inWord = false;
            } else if (ch.isLetterOrNumber() || ch == QLatin1Char('_')) {
                if (!inWord) {
                    ++stats.words;
                    inWord = true;
                }
            } else {
                inWord = false;
            }
        }
    }

    stats.headings = toInt(parseOutline(text).size());
    return stats;
}

QString renderMarkdownHtml(const QString& text)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    QString html;
    html.reserve(text.size() * 2 + 64);

    static const QRegularExpression kAtx(
        QStringLiteral("^\\s{0,3}(#{1,6})\\s+(.+?)\\s*#*\\s*$"));
    static const QRegularExpression kTask(
        QStringLiteral("^\\s*(?:[-*+]|\\d+[.)])\\s+\\[([ xX])\\]\\s+(.*)$"));
    static const QRegularExpression kUl(QStringLiteral("^\\s*[-*+]\\s+(.*)$"));
    static const QRegularExpression kOl(QStringLiteral("^\\s*\\d+[.)]\\s+(.*)$"));
    static const QRegularExpression kQuote(QStringLiteral("^\\s{0,3}>\\s?(.*)$"));

    bool inFence = false;
    QChar fenceChar;
    QString fenceLang;
    QStringList fenceLines;

    bool inUl = false;
    bool inOl = false;
    bool inQuote = false;
    bool inTable = false;
    bool tableHeaderDone = false;
    QStringList paragraphLines;

    auto flushParagraph = [&]() {
        if (paragraphLines.isEmpty()) {
            return;
        }
        html.append(QStringLiteral("<p>%1</p>\n")
                        .arg(renderInlineHtml(
                            paragraphLines.join(QLatin1Char(' ')))));
        paragraphLines.clear();
    };
    auto closeLists = [&]() {
        if (inUl) {
            html.append(QLatin1String("</ul>\n"));
            inUl = false;
        }
        if (inOl) {
            html.append(QLatin1String("</ol>\n"));
            inOl = false;
        }
    };
    auto closeQuote = [&]() {
        if (inQuote) {
            html.append(QLatin1String("</blockquote>\n"));
            inQuote = false;
        }
    };
    auto closeTable = [&]() {
        if (inTable) {
            html.append(QLatin1String("</tbody></table>\n"));
            inTable = false;
            tableHeaderDone = false;
        }
    };
    auto closeAll = [&]() {
        flushParagraph();
        closeLists();
        closeQuote();
        closeTable();
    };

    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i);
        const QString trimmed = line.trimmed();

        // Skip YAML front-matter at top of file.
        if (i == 0 && trimmed == QLatin1String("---")) {
            qsizetype end = i + 1;
            while (end < lines.size()) {
                const QString t = lines.at(end).trimmed();
                if (t == QLatin1String("---") || t == QLatin1String("...")) {
                    i = end;
                    break;
                }
                ++end;
            }
            continue;
        }

        if (inFence) {
            QChar found;
            int n = 0;
            if (isFenceMarker(trimmed, &found, &n) && found == fenceChar
                && trimmed.mid(n).trimmed().isEmpty()) {
                const QString codeBody = escapeHtml(
                    fenceLines.join(QLatin1Char('\n')));
                if (fenceLang.isEmpty()) {
                    html.append(QStringLiteral("<pre><code>%1</code></pre>\n")
                                    .arg(codeBody));
                } else {
                    html.append(
                        QStringLiteral(
                            "<pre><code class=\"language-%1\">%2</code></pre>\n")
                            .arg(escapeHtml(fenceLang), codeBody));
                }
                inFence = false;
                fenceLang.clear();
                fenceLines.clear();
            } else {
                fenceLines.append(line);
            }
            continue;
        }

        QChar fc;
        int fn = 0;
        if (isFenceMarker(trimmed, &fc, &fn)) {
            closeAll();
            inFence = true;
            fenceChar = fc;
            fenceLang = trimmed.mid(fn).trimmed().section(QLatin1Char(' '), 0, 0);
            fenceLines.clear();
            continue;
        }

        if (trimmed.isEmpty()) {
            closeAll();
            continue;
        }

        const auto hm = kAtx.match(line);
        if (hm.hasMatch()) {
            closeAll();
            const int lvl = toInt(hm.captured(1).size());
            html.append(QStringLiteral("<h%1>%2</h%1>\n")
                            .arg(QString::number(lvl),
                                 renderInlineHtml(hm.captured(2).trimmed())));
            continue;
        }

        if (isHorizontalRule(trimmed)) {
            closeAll();
            html.append(QLatin1String("<hr>\n"));
            continue;
        }

        // GFM tables: header row followed by separator row.
        if (!inTable && line.contains(QLatin1Char('|'))
            && i + 1 < lines.size()
            && isTableSeparatorLine(lines.at(i + 1).trimmed())) {
            closeAll();
            inTable = true;
            tableHeaderDone = true;
            html.append(QLatin1String("<table><thead><tr>"));
            for (const QString& cell : splitTableRow(line)) {
                html.append(QStringLiteral("<th>%1</th>")
                                .arg(renderInlineHtml(cell)));
            }
            html.append(QLatin1String("</tr></thead><tbody>\n"));
            ++i;  // Consume separator row.
            continue;
        }
        if (inTable && line.contains(QLatin1Char('|'))) {
            html.append(QLatin1String("<tr>"));
            for (const QString& cell : splitTableRow(line)) {
                html.append(QStringLiteral("<td>%1</td>")
                                .arg(renderInlineHtml(cell)));
            }
            html.append(QLatin1String("</tr>\n"));
            continue;
        }
        if (inTable && tableHeaderDone) {
            closeTable();
        }

        const auto qm = kQuote.match(line);
        if (qm.hasMatch()) {
            flushParagraph();
            closeLists();
            closeTable();
            if (!inQuote) {
                html.append(QLatin1String("<blockquote>"));
                inQuote = true;
            }
            html.append(QStringLiteral("<p>%1</p>\n")
                            .arg(renderInlineHtml(qm.captured(1))));
            continue;
        }
        closeQuote();

        const auto tm = kTask.match(line);
        if (tm.hasMatch()) {
            flushParagraph();
            closeTable();
            if (inOl) {
                html.append(QLatin1String("</ol>\n"));
                inOl = false;
            }
            if (!inUl) {
                html.append(QLatin1String("<ul>\n"));
                inUl = true;
            }
            const bool done = tm.captured(1).compare(QLatin1String("x"),
                                                     Qt::CaseInsensitive)
                              == 0;
            html.append(QStringLiteral("<li>%1 %2</li>\n")
                            .arg(done ? QStringLiteral("&#9745;")
                                      : QStringLiteral("&#9744;"),
                                 renderInlineHtml(tm.captured(2))));
            continue;
        }

        const auto um = kUl.match(line);
        if (um.hasMatch()) {
            flushParagraph();
            closeTable();
            if (inOl) {
                html.append(QLatin1String("</ol>\n"));
                inOl = false;
            }
            if (!inUl) {
                html.append(QLatin1String("<ul>\n"));
                inUl = true;
            }
            html.append(QStringLiteral("<li>%1</li>\n")
                            .arg(renderInlineHtml(um.captured(1))));
            continue;
        }

        const auto om = kOl.match(line);
        if (om.hasMatch()) {
            flushParagraph();
            closeTable();
            if (inUl) {
                html.append(QLatin1String("</ul>\n"));
                inUl = false;
            }
            if (!inOl) {
                html.append(QLatin1String("<ol>\n"));
                inOl = true;
            }
            html.append(QStringLiteral("<li>%1</li>\n")
                            .arg(renderInlineHtml(om.captured(1))));
            continue;
        }

        closeLists();
        paragraphLines.append(trimmed);
    }

    if (inFence) {
        html.append(QStringLiteral("<pre><code>%1</code></pre>\n")
                        .arg(escapeHtml(fenceLines.join(QLatin1Char('\n')))));
    }
    closeAll();
    return html;
}

QString buildOutlineHtml(const QList<MarkdownHeading>& headings)
{
    if (headings.isEmpty()) {
        return QStringLiteral("<p><i>No headings found.</i></p>");
    }
    QString out = QStringLiteral("<ul>\n");
    for (const MarkdownHeading& h : headings) {
        const int indentPx = (h.level - 1) * 14;
        out.append(QStringLiteral(
                       "<li style=\"margin-left:%1px;\"><b>H%2</b> %3 "
                       "<span style=\"color:#888;\">(L%4)</span></li>\n")
                       .arg(indentPx)
                       .arg(h.level)
                       .arg(escapeHtml(h.title))
                       .arg(h.line + 1));
    }
    out.append(QLatin1String("</ul>\n"));
    return out;
}

QString buildStatsHtml(const MarkdownStats& stats, const QString& fileName)
{
    return QStringLiteral(
               "<h3>%1</h3>"
               "<table>"
               "<tr><td>Lines</td><td><b>%2</b> (%3 non-empty)</td></tr>"
               "<tr><td>Words</td><td><b>%4</b></td></tr>"
               "<tr><td>Characters</td><td><b>%5</b></td></tr>"
               "<tr><td>Headings</td><td><b>%6</b></td></tr>"
               "<tr><td>Code blocks</td><td><b>%7</b></td></tr>"
               "<tr><td>Links / Images</td><td><b>%8</b> / <b>%9</b></td></tr>"
               "<tr><td>Tasks</td><td><b>%10</b> / <b>%11</b> done</td></tr>"
               "</table>")
        .arg(escapeHtml(fileName.isEmpty() ? QStringLiteral("Markdown")
                                           : fileName))
        .arg(stats.lines)
        .arg(stats.nonEmptyLines)
        .arg(stats.words)
        .arg(stats.chars)
        .arg(stats.headings)
        .arg(stats.codeBlocks)
        .arg(stats.links)
        .arg(stats.images)
        .arg(stats.tasksDone)
        .arg(stats.tasksTotal);
}

QString wrapPreviewDocument(const QString& bodyHtml, const QString& title)
{
    return QStringLiteral(
               "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
               "<title>%1</title>"
               "<style>"
               "body{font-family:sans-serif;line-height:1.55;margin:12px;}"
               "pre{background:#1e1e1e22;padding:8px;border-radius:4px;}"
               "code{font-family:monospace;}"
               "blockquote{border-left:3px solid #888;margin-left:0;padding-left:10px;opacity:0.85;}"
               "table{border-collapse:collapse;margin:8px 0;}"
               "th,td{border:1px solid #8888;padding:4px 8px;}"
               "</style></head><body>%2</body></html>")
        .arg(escapeHtml(title), bodyHtml);
}

bool parseMarkdownLintLine(const QString& line, PluginDiagnostic* out)
{
    if (out == nullptr) {
        return false;
    }
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }

    // Format 1: file.md:12:5 MD001/heading-increment message
    // Format 2: file.md:12 error MD013/line-length message
    static const QRegularExpression kLintWithCol(
        QStringLiteral("^(.+?):(\\d+):(\\d+)\\s+(error|warning)?\\s*(MD\\d+[^\\s]*\\s+.*)$"));
    auto m = kLintWithCol.match(trimmed);
    if (m.hasMatch()) {
        out->file = m.captured(1);
        out->line = qMax(0, m.captured(2).toInt() - 1);
        out->column = qMax(0, m.captured(3).toInt() - 1);
        const QString sev = m.captured(4).toLower();
        out->severity = (sev == QLatin1String("error")) ? 1 : 2;
        out->message = m.captured(5).trimmed();
        return true;
    }

    static const QRegularExpression kLintNoCol(
        QStringLiteral("^(.+?):(\\d+)\\s+(error|warning)?\\s*(MD\\d+[^\\s]*\\s+.*)$"));
    m = kLintNoCol.match(trimmed);
    if (m.hasMatch()) {
        out->file = m.captured(1);
        out->line = qMax(0, m.captured(2).toInt() - 1);
        out->column = 0;
        const QString sev = m.captured(3).toLower();
        out->severity = (sev == QLatin1String("error")) ? 1 : 2;
        out->message = m.captured(4).trimmed();
        return true;
    }

    return false;
}

}  // namespace LightCpp::Plugin::Markdown
