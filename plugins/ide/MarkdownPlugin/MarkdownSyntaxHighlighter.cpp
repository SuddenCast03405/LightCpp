// MarkdownSyntaxHighlighter — implementation.

#include "MarkdownSyntaxHighlighter.hpp"

#include <QColor>
#include <QFont>
#include <QTextBlock>

#include "MarkdownCore.hpp"

namespace LightCpp::Plugin::Markdown {

MarkdownSyntaxHighlighter::MarkdownSyntaxHighlighter(QTextDocument* document)
    : QSyntaxHighlighter(document)
{
    headingFormat_.setForeground(QColor(0x56, 0x9c, 0xd6));
    headingFormat_.setFontWeight(QFont::Bold);

    fenceFormat_.setForeground(QColor(0x6a, 0x99, 0x55));
    fenceFormat_.setFontWeight(QFont::Bold);

    fenceInfoFormat_.setForeground(QColor(0x4e, 0xc9, 0xb0));
    fenceInfoFormat_.setFontItalic(true);

    codeFormat_.setForeground(QColor(0xce, 0x91, 0x78));

    boldFormat_.setFontWeight(QFont::Bold);
    italicFormat_.setFontItalic(true);

    boldItalicFormat_.setFontWeight(QFont::Bold);
    boldItalicFormat_.setFontItalic(true);

    strikeFormat_.setFontStrikeOut(true);
    strikeFormat_.setForeground(QColor(0x80, 0x80, 0x80));

    linkFormat_.setForeground(QColor(0x37, 0x94, 0xff));
    linkFormat_.setFontUnderline(true);

    imageFormat_.setForeground(QColor(0xc5, 0x86, 0xc0));

    quoteFormat_.setForeground(QColor(0x6a, 0x99, 0x55));
    quoteFormat_.setFontItalic(true);

    listMarkerFormat_.setForeground(QColor(0xdc, 0xdc, 0xaa));
    listMarkerFormat_.setFontWeight(QFont::Bold);

    taskUncheckedFormat_.setForeground(QColor(0xd7, 0xba, 0x7d));
    taskCheckedFormat_.setForeground(QColor(0x6a, 0x99, 0x55));

    ruleFormat_.setForeground(QColor(0x80, 0x80, 0x80));
    tablePipeFormat_.setForeground(QColor(0x4e, 0xc9, 0xb0));

    commentFormat_.setForeground(QColor(0x6a, 0x99, 0x55));
    commentFormat_.setFontItalic(true);

    htmlTagFormat_.setForeground(QColor(0x80, 0x80, 0x80));
    frontMatterFormat_.setForeground(QColor(0x9c, 0xdc, 0xfe));
}

void MarkdownSyntaxHighlighter::highlightBlock(const QString& text)
{
    int nextState = BlockNormal;
    const auto spans = scanBlock(text, previousBlockState(),
                                 currentBlock().blockNumber(), &nextState);
    setCurrentBlockState(nextState);

    for (const MarkdownSpan& span : spans) {
        switch (span.kind) {
        case MarkdownSpanKind::Heading:
            setFormat(span.start, span.length, headingFormat_);
            break;
        case MarkdownSpanKind::Fence:
            setFormat(span.start, span.length, fenceFormat_);
            break;
        case MarkdownSpanKind::FenceInfo:
            setFormat(span.start, span.length, fenceInfoFormat_);
            break;
        case MarkdownSpanKind::Code:
            setFormat(span.start, span.length, codeFormat_);
            break;
        case MarkdownSpanKind::Bold:
            setFormat(span.start, span.length, boldFormat_);
            break;
        case MarkdownSpanKind::Italic:
            setFormat(span.start, span.length, italicFormat_);
            break;
        case MarkdownSpanKind::BoldItalic:
            setFormat(span.start, span.length, boldItalicFormat_);
            break;
        case MarkdownSpanKind::Strike:
            setFormat(span.start, span.length, strikeFormat_);
            break;
        case MarkdownSpanKind::Link:
            setFormat(span.start, span.length, linkFormat_);
            break;
        case MarkdownSpanKind::Image:
            setFormat(span.start, span.length, imageFormat_);
            break;
        case MarkdownSpanKind::Quote:
            setFormat(span.start, span.length, quoteFormat_);
            break;
        case MarkdownSpanKind::ListMarker:
            setFormat(span.start, span.length, listMarkerFormat_);
            break;
        case MarkdownSpanKind::TaskUnchecked:
            setFormat(span.start, span.length, taskUncheckedFormat_);
            break;
        case MarkdownSpanKind::TaskChecked:
            setFormat(span.start, span.length, taskCheckedFormat_);
            break;
        case MarkdownSpanKind::Rule:
            setFormat(span.start, span.length, ruleFormat_);
            break;
        case MarkdownSpanKind::TablePipe:
            setFormat(span.start, span.length, tablePipeFormat_);
            break;
        case MarkdownSpanKind::Comment:
            setFormat(span.start, span.length, commentFormat_);
            break;
        case MarkdownSpanKind::HtmlTag:
            setFormat(span.start, span.length, htmlTagFormat_);
            break;
        case MarkdownSpanKind::FrontMatter:
            setFormat(span.start, span.length, frontMatterFormat_);
            break;
        }
    }
}

}  // namespace LightCpp::Plugin::Markdown
