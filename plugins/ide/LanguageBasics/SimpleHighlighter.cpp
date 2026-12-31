#include "SimpleHighlighter.hpp"

#include <QColor>
#include <QFont>
#include <QRegularExpressionMatch>
#include <QTextDocument>

#include <utility>

namespace {

/// QSyntaxHighlighter 只能在线程块之间带一个整数状态：1 = 本块结束时仍在
/// /* ... */ 注释里，下一块开头要接着画。
constexpr int kBlockCommentState = 1;

/// 一个类别的词表合成一个正则，每块只扫一遍。两侧用"前后不是单词字符"的
/// 环视而不是 \b：CSS 的 @media / !important、HTML 的标签名都不以单词字符
/// 开头，\b 在它们前面根本不会成立。先用 QRegularExpression::escape 转义
/// （!important 之类含元字符），再排序让结果稳定（QSet 的遍历顺序是不确定
/// 的，正则缓存才需要可复现）。
QRegularExpression wordPattern(const QSet<QString>& words, bool caseInsensitive)
{
    if (words.isEmpty()) {
        return {};
    }
    QStringList escaped;
    escaped.reserve(words.size());
    for (const QString& word : words) {
        escaped.append(QRegularExpression::escape(word));
    }
    escaped.sort();

    QRegularExpression pattern(
        QStringLiteral("(?<![\\w-])(?:%1)(?![\\w-])")
            .arg(escaped.join(QLatin1Char('|'))));
    if (caseInsensitive) {
        pattern.setPatternOptions(QRegularExpression::CaseInsensitiveOption);
    }
    return pattern;
}

}  // namespace

namespace LightCpp::Plugins::Basics {

SimpleHighlighter::SimpleHighlighter(QTextDocument* document,
                                     HighlightRules rules)
    : QSyntaxHighlighter(document)
    , rules_(std::move(rules))
{
    // 与 CppSyntaxHighlighter 一致的配色：同一份文档里切换语言时颜色不跳。
    keywordFormat_.setForeground(QColor(0xCF, 0x6A, 0x6A));
    keywordFormat_.setFontWeight(QFont::Bold);

    typeFormat_.setForeground(QColor(0x56, 0x9C, 0xD6));
    typeFormat_.setFontWeight(QFont::Bold);

    numberFormat_.setForeground(QColor(0x8F, 0x5C, 0xD6));

    stringFormat_.setForeground(QColor(0x6A, 0x8B, 0x5B));

    commentFormat_.setForeground(QColor(0x80, 0x80, 0x80));
    commentFormat_.setFontItalic(true);

    keywordPattern_ = wordPattern(rules_.keywords, rules_.caseInsensitiveKeywords);
    typePattern_ = wordPattern(rules_.types, rules_.caseInsensitiveKeywords);
    if (!rules_.numberPattern.isEmpty()) {
        numberPattern_ = QRegularExpression(rules_.numberPattern);
    }

    // 多个行注释前缀合并成一个列表，取行内最早出现的那个作为注释起点。
    if (!rules_.lineComment.isEmpty()) {
        lineCommentMarkers_.append(rules_.lineComment);
    }
    lineCommentMarkers_.append(rules_.lineComments);
    for (const QString& marker : rules_.lineStartComments) {
        if (marker.isEmpty()) {
            continue;
        }
        lineStartCommentPatterns_.append(
            QRegularExpression(QStringLiteral("^\\s*") + QRegularExpression::escape(marker)));
    }
}

QString SimpleHighlighter::highlighterName() const
{
    return rules_.name.isEmpty() ? QStringLiteral("Plain") : rules_.name;
}

void SimpleHighlighter::highlightBlock(const QString& text)
{
    // 默认本块不结束在注释里；paintBlockComment 找到未闭合的 /* 时改成 1。
    setCurrentBlockState(0);

    // 顺序即优先级：后面的 pass 覆盖前面的，所以字符串/注释里的关键字
    // 不会留下关键字的颜色。
    paintWords(text, keywordPattern_, keywordFormat_);
    paintWords(text, typePattern_, typeFormat_);
    paintNumbers(text);
    paintStrings(text);
    paintBlockComment(text);
    paintLineComment(text);
}

void SimpleHighlighter::paintWords(const QString& text,
                                   const QRegularExpression& pattern,
                                   const QTextCharFormat& format)
{
    if (!pattern.isValid()) {
        return;
    }
    auto it = pattern.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        setFormat(static_cast<int>(match.capturedStart()),
                  static_cast<int>(match.capturedLength()), format);
    }
}

void SimpleHighlighter::paintNumbers(const QString& text)
{
    if (!numberPattern_.isValid()) {
        return;
    }
    auto it = numberPattern_.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        setFormat(static_cast<int>(match.capturedStart()),
                  static_cast<int>(match.capturedLength()), numberFormat_);
    }
}

void SimpleHighlighter::paintStrings(const QString& text)
{
    // 单行字符串：从开引号找到配对的闭引号，途中跳过长转义符；找不到闭
    // 引号就把这一行剩下的部分都当字符串（跨行字符串不追踪状态）。
    const int length = static_cast<int>(text.length());
    for (const QString& delimiter : rules_.stringDelimiters) {
        if (delimiter.isEmpty()) {
            continue;
        }
        const int delimiterLength = static_cast<int>(delimiter.length());
        int index = 0;
        while (index < length) {
            const int start = static_cast<int>(text.indexOf(delimiter, index));
            if (start < 0) {
                break;
            }
            int pos = start + delimiterLength;
            bool closed = false;
            while (pos < length) {
                if (text.at(pos) == QLatin1Char('\\')) {
                    pos += 2;  // 转义符连同被转义的字符一起跳过
                    continue;
                }
                if (text.mid(pos, delimiterLength) == delimiter) {
                    pos += delimiterLength;
                    closed = true;
                    break;
                }
                ++pos;
            }
            const int end = qMin(pos, length);
            setFormat(start, end - start, stringFormat_);
            if (!closed) {
                break;
            }
            index = end;
        }
    }
}

void SimpleHighlighter::paintBlockComment(const QString& text)
{
    if (rules_.blockCommentStart.isEmpty() || rules_.blockCommentEnd.isEmpty()) {
        return;
    }
    const int length = static_cast<int>(text.length());
    const int startLength = static_cast<int>(rules_.blockCommentStart.length());
    const int endLength = static_cast<int>(rules_.blockCommentEnd.length());

    int index = 0;
    if (previousBlockState() == kBlockCommentState) {
        const int end = static_cast<int>(text.indexOf(rules_.blockCommentEnd));
        if (end < 0) {
            setFormat(0, length, commentFormat_);
            setCurrentBlockState(kBlockCommentState);
            return;
        }
        setFormat(0, end + endLength, commentFormat_);
        index = end + endLength;
    }

    while (index < length) {
        const int start =
            static_cast<int>(text.indexOf(rules_.blockCommentStart, index));
        if (start < 0) {
            break;
        }
        const int end =
            static_cast<int>(text.indexOf(rules_.blockCommentEnd, start + startLength));
        if (end < 0) {
            setFormat(start, length - start, commentFormat_);
            setCurrentBlockState(kBlockCommentState);
            return;
        }
        setFormat(start, end + endLength - start, commentFormat_);
        index = end + endLength;
    }
}

void SimpleHighlighter::paintLineComment(const QString& text)
{
    int start = -1;
    for (const QString& marker : lineCommentMarkers_) {
        const int index = static_cast<int>(text.indexOf(marker));
        if (index >= 0 && (start < 0 || index < start)) {
            start = index;
        }
    }
    for (const QRegularExpression& pattern : lineStartCommentPatterns_) {
        const QRegularExpressionMatch match = pattern.match(text);
        if (match.hasMatch()) {
            const int index = static_cast<int>(match.capturedStart());
            if (start < 0 || index < start) {
                start = index;
            }
        }
    }
    if (start >= 0) {
        setFormat(start, static_cast<int>(text.length()) - start, commentFormat_);
    }
}

}  // namespace LightCpp::Plugins::Basics
