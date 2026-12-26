// PascalSyntaxHighlighter — Free Pascal / Object Pascal / Delphi colouring.
//
// Pascal is case-insensitive, has two block-comment spellings and treats
// `{$...}` / `(*$...*)` as compiler directives rather than comments.
// PascalTokenScan answers the comment/literal question in one pass; this class
// only paints words and numbers that do not touch those spans.

#pragma once

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace LightCpp::Plugin::Pascal {

class PascalSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit PascalSyntaxHighlighter(QTextDocument* document = nullptr);
    ~PascalSyntaxHighlighter() override;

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

}  // namespace LightCpp::Plugin::Pascal
