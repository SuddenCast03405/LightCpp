// MarkdownSyntaxHighlighter — Qt QSyntaxHighlighter backed by MarkdownCore.

#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace LightCpp::Plugin::Markdown {

class MarkdownSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit MarkdownSyntaxHighlighter(QTextDocument* document = nullptr);
    ~MarkdownSyntaxHighlighter() override = default;

protected:
    void highlightBlock(const QString& text) override;

private:
    QTextCharFormat headingFormat_;
    QTextCharFormat fenceFormat_;
    QTextCharFormat fenceInfoFormat_;
    QTextCharFormat codeFormat_;
    QTextCharFormat boldFormat_;
    QTextCharFormat italicFormat_;
    QTextCharFormat boldItalicFormat_;
    QTextCharFormat strikeFormat_;
    QTextCharFormat linkFormat_;
    QTextCharFormat imageFormat_;
    QTextCharFormat quoteFormat_;
    QTextCharFormat listMarkerFormat_;
    QTextCharFormat taskUncheckedFormat_;
    QTextCharFormat taskCheckedFormat_;
    QTextCharFormat ruleFormat_;
    QTextCharFormat tablePipeFormat_;
    QTextCharFormat commentFormat_;
    QTextCharFormat htmlTagFormat_;
    QTextCharFormat frontMatterFormat_;
};

}  // namespace LightCpp::Plugin::Markdown
