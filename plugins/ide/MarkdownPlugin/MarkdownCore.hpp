// MarkdownCore — pure Qt Core logic behind MarkdownPlugin.
//
// Keeps block/inline scanning, heading outline extraction, document statistics,
// strict HTML-escaped rendering and markdownlint diagnostic parsing free of Qt
// Gui / Widgets so the full contract can be unit-tested headlessly.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/PluginTypes.hpp"

namespace LightCpp::Plugin::Markdown {

enum class MarkdownSpanKind {
    Heading,
    Fence,
    FenceInfo,
    Code,
    Bold,
    Italic,
    BoldItalic,
    Strike,
    Link,
    Image,
    Quote,
    ListMarker,
    TaskUnchecked,
    TaskChecked,
    Rule,
    TablePipe,
    Comment,
    HtmlTag,
    FrontMatter,
};

enum MarkdownBlockState : int {
    BlockNormal = 0,
    BlockFencedBacktick = 1,
    BlockFencedTilde = 2,
    BlockFrontMatter = 3,
    BlockHtmlComment = 4,
};

struct MarkdownSpan {
    int start = 0;
    int length = 0;
    MarkdownSpanKind kind = MarkdownSpanKind::Code;
    int level = 0;  ///< Heading level (1..6) when kind == Heading.
};

struct MarkdownHeading {
    int level = 1;
    int line = 0;  ///< 0-based line number.
    QString title;
};

struct MarkdownStats {
    int lines = 0;
    int nonEmptyLines = 0;
    int words = 0;
    int chars = 0;
    int headings = 0;
    int codeBlocks = 0;
    int links = 0;
    int images = 0;
    int tasksDone = 0;
    int tasksTotal = 0;
};

/// True for .md, .markdown, .mdown and .mkd (case-insensitive).
[[nodiscard]] bool isMarkdownFile(const QString& path);

/// Returns the canonical glob patterns claimed by MarkdownPlugin.
[[nodiscard]] QStringList markdownFilePatterns();

/// Scans one line given the previous block state and returns highlight spans
/// plus the resulting state for the next line.
[[nodiscard]] QList<MarkdownSpan> scanBlock(const QString& line,
                                            int previousState,
                                            int blockIndex,
                                            int* nextState);

/// Extracts ATX headings (outside YAML front-matter and fenced code blocks).
[[nodiscard]] QList<MarkdownHeading> parseOutline(const QString& text);

/// Computes basic document statistics (ASCII words + CJK code points).
[[nodiscard]] MarkdownStats computeStats(const QString& text);

/// Renders a GFM-subset Markdown document into a strict HTML-escaped fragment.
[[nodiscard]] QString renderMarkdownHtml(const QString& text);

/// Builds a readable HTML fragment for the heading outline panel.
[[nodiscard]] QString buildOutlineHtml(const QList<MarkdownHeading>& headings);

/// Builds a readable HTML fragment for the document statistics panel.
[[nodiscard]] QString buildStatsHtml(const MarkdownStats& stats,
                                     const QString& fileName);

/// Wraps an HTML fragment in a self-contained document with lightweight styling.
[[nodiscard]] QString wrapPreviewDocument(const QString& bodyHtml,
                                          const QString& title);

/// Parses a single line of `markdownlint` / `markdownlint-cli` output into a
/// 0-based PluginDiagnostic. Returns false if the line is not a diagnostic.
[[nodiscard]] bool parseMarkdownLintLine(const QString& line,
                                         PluginDiagnostic* out);

}  // namespace LightCpp::Plugin::Markdown
