// BasicSyntaxHighlighter — FreeBASIC / classic BASIC colouring.
//
// The generic KeywordHighlighter shared by the small language plugins is
// case-sensitive and knows one comment marker. BASIC needs the opposite:
// keywords and types are case-insensitive, `'` and `rem` introduce comments,
// `/' ... '/` spans lines, and `#` starts a preprocessor directive. The one
// left-to-right scan in BasicTokenScan answers the literal/comment question so
// the word passes cannot paint inside them.

#pragma once

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace LightCpp::Plugin::Basic {

class BasicSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit BasicSyntaxHighlighter(QTextDocument* document = nullptr);
    ~BasicSyntaxHighlighter() override;

protected:
    void highlightBlock(const QString& text) override;

private:
    struct WordClass {
        QRegularExpression pattern;
        QHash<QString, QTextCharFormat> formats;
    };

    QList<WordClass> wordClasses_;
    QRegularExpression numberPattern_;
    QTextCharFormat keywordFormat_;
    QTextCharFormat typeFormat_;
    QTextCharFormat literalFormat_;
    QTextCharFormat commentFormat_;
    QTextCharFormat directiveFormat_;
    QTextCharFormat numberFormat_;
    QTextCharFormat functionFormat_;
};

}  // namespace LightCpp::Plugin::Basic
