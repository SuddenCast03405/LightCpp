// KeywordHighlighter — the small, generic QSyntaxHighlighter the non-C++
// language plugins share.
//
// Each language only differs in its word lists and comment syntax, so a
// plugin declares a Spec and gets a highlighter; there is no per-language
// highlighter class. It is header-only so every plugin DLL stays
// self-contained, like PluginSupport.hpp.

#pragma once

#include <QList>
#include <QPair>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QTextDocument>

#include <utility>

namespace LightCpp::Plugins::Support {

class KeywordHighlighter : public QSyntaxHighlighter {
public:
    struct Spec {
        QStringList keywords;
        QStringList types;
        QString lineComment;         ///< e.g. "//" or "#"
        QString blockCommentStart;   ///< e.g. "/*" (empty = none)
        QString blockCommentEnd;     ///< e.g. "*/" (empty = none)
        /// String delimiters as (open, close) pairs. Both may be the same.
        QList<QPair<QChar, QChar>> strings{{QChar('"'), QChar('"')},
                                           {QChar('\''), QChar('\'')}};
    };

    KeywordHighlighter(QTextDocument* document, Spec spec)
        : QSyntaxHighlighter(document), spec_(std::move(spec))
    {
        keywordFormat_.setForeground(QColor(86, 156, 214));
        keywordFormat_.setFontWeight(QFont::DemiBold);
        typeFormat_.setForeground(QColor(78, 201, 176));
        commentFormat_.setForeground(QColor(106, 153, 85));
        commentFormat_.setFontItalic(true);
        stringFormat_.setForeground(QColor(206, 145, 120));
        numberFormat_.setForeground(QColor(181, 206, 168));

        if (!spec_.keywords.isEmpty()) {
            keywordRx_ = QRegularExpression(
                QStringLiteral("\\b(?:%1)\\b").arg(spec_.keywords.join('|')));
        }
        if (!spec_.types.isEmpty()) {
            typeRx_ = QRegularExpression(
                QStringLiteral("\\b(?:%1)\\b").arg(spec_.types.join('|')));
        }
        numberRx_ = QRegularExpression(
            QStringLiteral("\\b(?:0[xX][0-9a-fA-F]+|[0-9]+(?:\\.[0-9]+)?)\\b"));
    }

protected:
    void highlightBlock(const QString& text) override
    {
        // Multi-line block comment carried over from the previous block.
        if (!spec_.blockCommentStart.isEmpty()) {
            const int start = text.indexOf(spec_.blockCommentStart);
            const int end = text.indexOf(spec_.blockCommentEnd);
            if (previousBlockState() == 1) {
                if (end < 0) {
                    setFormat(0, text.size(), commentFormat_);
                    setCurrentBlockState(1);
                    return;
                }
                setFormat(0, end + spec_.blockCommentEnd.size(), commentFormat_);
            } else if (start >= 0
                       && (end < 0 || end < start)) {
                setFormat(start, text.size() - start, commentFormat_);
                setCurrentBlockState(1);
                return;
            }
        }

        // Strings first: a keyword inside a string is still a string.
        for (const auto& pair : spec_.strings) {
            const QString open = QRegularExpression::escape(QString(pair.first));
            const QString close = QRegularExpression::escape(QString(pair.second));
            QRegularExpression rx(
                QStringLiteral("%1(?:\\\\.|[^%2\\\\])*%3")
                    .arg(open, close, close));
            auto it = rx.globalMatch(text);
            while (it.hasNext()) {
                const auto match = it.next();
                setFormat(match.capturedStart(), match.capturedLength(),
                          stringFormat_);
            }
        }

        if (!spec_.lineComment.isEmpty()) {
            const int comment = text.indexOf(spec_.lineComment);
            if (comment >= 0) {
                setFormat(comment, text.size() - comment, commentFormat_);
            }
        }

        apply(keywordRx_, keywordFormat_, text);
        apply(typeRx_, typeFormat_, text);
        apply(numberRx_, numberFormat_, text);
    }

private:
    void apply(const QRegularExpression& rx, const QTextCharFormat& format,
               const QString& text)
    {
        if (rx.pattern().isEmpty()) {
            return;
        }
        auto it = rx.globalMatch(text);
        while (it.hasNext()) {
            const auto match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), format);
        }
    }

    Spec spec_;
    QRegularExpression keywordRx_;
    QRegularExpression typeRx_;
    QRegularExpression numberRx_;
    QTextCharFormat keywordFormat_;
    QTextCharFormat typeFormat_;
    QTextCharFormat commentFormat_;
    QTextCharFormat stringFormat_;
    QTextCharFormat numberFormat_;
};

}  // namespace LightCpp::Plugins::Support
