// MarkdownPluginTests — unit tests for MarkdownCore.

#include <gtest/gtest.h>

#include "MarkdownCore.hpp"

using namespace LightCpp::Plugin::Markdown;

namespace {

bool hasSpan(const QList<MarkdownSpan>& spans, MarkdownSpanKind kind,
             int level = -1)
{
    for (const MarkdownSpan& s : spans) {
        if (s.kind == kind && (level < 0 || s.level == level)) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(MarkdownCore, RecognisesMarkdownExtensions)
{
    EXPECT_TRUE(isMarkdownFile(QStringLiteral("README.md")));
    EXPECT_TRUE(isMarkdownFile(QStringLiteral("docs/guide.MARKDOWN")));
    EXPECT_TRUE(isMarkdownFile(QStringLiteral("notes.mdown")));
    EXPECT_TRUE(isMarkdownFile(QStringLiteral("spec.mkd")));
    EXPECT_FALSE(isMarkdownFile(QStringLiteral("main.cpp")));
    EXPECT_FALSE(isMarkdownFile(QStringLiteral("notes.txt")));
    EXPECT_TRUE(markdownFilePatterns().contains(QStringLiteral("*.md")));
    EXPECT_TRUE(markdownFilePatterns().contains(QStringLiteral("*.markdown")));
}

TEST(MarkdownCore, ScansHeadingsQuotesListsAndTasks)
{
    int next = BlockNormal;
    auto h = scanBlock(QStringLiteral("## Section Title"), BlockNormal, 0, &next);
    EXPECT_TRUE(hasSpan(h, MarkdownSpanKind::Heading, 2));
    EXPECT_EQ(next, BlockNormal);

    auto q = scanBlock(QStringLiteral("> quoted `code`"), BlockNormal, 1, &next);
    EXPECT_TRUE(hasSpan(q, MarkdownSpanKind::Quote));
    EXPECT_TRUE(hasSpan(q, MarkdownSpanKind::Code));

    auto tDone = scanBlock(QStringLiteral("- [x] Done **bold**"), BlockNormal, 2, &next);
    EXPECT_TRUE(hasSpan(tDone, MarkdownSpanKind::ListMarker));
    EXPECT_TRUE(hasSpan(tDone, MarkdownSpanKind::TaskChecked));
    EXPECT_TRUE(hasSpan(tDone, MarkdownSpanKind::Bold));

    auto tOpen = scanBlock(QStringLiteral("- [ ] Todo [link](https://example.com)"),
                           BlockNormal, 3, &next);
    EXPECT_TRUE(hasSpan(tOpen, MarkdownSpanKind::TaskUnchecked));
    EXPECT_TRUE(hasSpan(tOpen, MarkdownSpanKind::Link));

    auto rule = scanBlock(QStringLiteral("---"), BlockNormal, 5, &next);
    EXPECT_TRUE(hasSpan(rule, MarkdownSpanKind::Rule));
}

TEST(MarkdownCore, TracksFrontMatterAndFencedCodeStates)
{
    int next = BlockNormal;
    auto fmOpen = scanBlock(QStringLiteral("---"), BlockNormal, 0, &next);
    EXPECT_TRUE(hasSpan(fmOpen, MarkdownSpanKind::FrontMatter));
    EXPECT_EQ(next, BlockFrontMatter);

    auto fmBody = scanBlock(QStringLiteral("title: Demo"), next, 1, &next);
    EXPECT_TRUE(hasSpan(fmBody, MarkdownSpanKind::FrontMatter));
    EXPECT_EQ(next, BlockFrontMatter);

    auto fmClose = scanBlock(QStringLiteral("---"), next, 2, &next);
    EXPECT_TRUE(hasSpan(fmClose, MarkdownSpanKind::FrontMatter));
    EXPECT_EQ(next, BlockNormal);

    auto fenceOpen = scanBlock(QStringLiteral("```cpp"), BlockNormal, 3, &next);
    EXPECT_TRUE(hasSpan(fenceOpen, MarkdownSpanKind::Fence));
    EXPECT_TRUE(hasSpan(fenceOpen, MarkdownSpanKind::FenceInfo));
    EXPECT_EQ(next, BlockFencedBacktick);

    auto codeBody = scanBlock(QStringLiteral("# not a heading"), next, 4, &next);
    EXPECT_TRUE(hasSpan(codeBody, MarkdownSpanKind::Code));
    EXPECT_FALSE(hasSpan(codeBody, MarkdownSpanKind::Heading));
    EXPECT_EQ(next, BlockFencedBacktick);

    auto fenceClose = scanBlock(QStringLiteral("```"), next, 5, &next);
    EXPECT_TRUE(hasSpan(fenceClose, MarkdownSpanKind::Fence));
    EXPECT_EQ(next, BlockNormal);
}

TEST(MarkdownCore, ParsesOutlineSkippingFrontMatterAndFences)
{
    const QString doc = QStringLiteral(
        "---\n"
        "title: Sample\n"
        "---\n"
        "# Intro\n"
        "```bash\n"
        "# shell comment\n"
        "```\n"
        "## Details ###\n"
        "### Sub\n");
    const auto outline = parseOutline(doc);
    ASSERT_EQ(outline.size(), 3);
    EXPECT_EQ(outline.at(0).level, 1);
    EXPECT_EQ(outline.at(0).title, QStringLiteral("Intro"));
    EXPECT_EQ(outline.at(0).line, 3);
    EXPECT_EQ(outline.at(1).level, 2);
    EXPECT_EQ(outline.at(1).title, QStringLiteral("Details"));
    EXPECT_EQ(outline.at(2).level, 3);
    EXPECT_EQ(outline.at(2).title, QStringLiteral("Sub"));
}

TEST(MarkdownCore, ComputesStatsIncludingCjkAndTasks)
{
    const QString doc = QStringLiteral(
        "# Title\n"
        "你好 world\n"
        "- [x] done [site](https://example.com)\n"
        "- [ ] todo ![pic](img.png)\n"
        "```\n"
        "int x = 1;\n"
        "```\n");
    const MarkdownStats s = computeStats(doc);
    EXPECT_EQ(s.headings, 1);
    EXPECT_EQ(s.codeBlocks, 1);
    EXPECT_EQ(s.links, 1);
    EXPECT_EQ(s.images, 1);
    EXPECT_EQ(s.tasksDone, 1);
    EXPECT_EQ(s.tasksTotal, 2);
    // "Title" (1) + "你" (1) + "好" (1) + "world" (1) + ...
    EXPECT_GE(s.words, 6);
}

TEST(MarkdownCore, RendersSafeHtmlWithTablesAndCode)
{
    const QString doc = QStringLiteral(
        "# Hello <script>\n"
        "Use `a < b` and **bold** and [ok](https://example.com) and "
        "[bad](javascript:alert(1)).\n"
        "\n"
        "| A | B |\n"
        "| - | - |\n"
        "| 1 | 2 |\n"
        "\n"
        "```cpp\n"
        "int main() { return 0; }\n"
        "```\n");
    const QString html = renderMarkdownHtml(doc);
    EXPECT_TRUE(html.contains(QStringLiteral("<h1>Hello &lt;script&gt;</h1>")));
    EXPECT_FALSE(html.contains(QStringLiteral("<script>")));
    EXPECT_TRUE(html.contains(QStringLiteral("<code>a &lt; b</code>")));
    EXPECT_TRUE(html.contains(QStringLiteral("<b>bold</b>")));
    EXPECT_TRUE(html.contains(QStringLiteral("<a href=\"https://example.com\">ok</a>")));
    EXPECT_FALSE(html.contains(QStringLiteral("javascript:")));
    EXPECT_TRUE(html.contains(QStringLiteral("<table><thead><tr><th>A</th><th>B</th></tr></thead>")));
    EXPECT_TRUE(html.contains(QStringLiteral("<td>1</td><td>2</td>")));
    EXPECT_TRUE(html.contains(QStringLiteral("class=\"language-cpp\"")));

    const QString full = wrapPreviewDocument(html, QStringLiteral("Test"));
    EXPECT_TRUE(full.contains(QStringLiteral("<!DOCTYPE html>")));
}

TEST(MarkdownCore, ParsesMarkdownLintDiagnostics)
{
    LightCpp::Plugin::PluginDiagnostic d;
    ASSERT_TRUE(parseMarkdownLintLine(
        QStringLiteral("README.md:12:5 MD001/heading-increment Heading levels should only increment by one"),
        &d));
    EXPECT_EQ(d.file, QStringLiteral("README.md"));
    EXPECT_EQ(d.line, 11);
    EXPECT_EQ(d.column, 4);
    EXPECT_EQ(d.severity, 2);
    EXPECT_TRUE(d.message.contains(QStringLiteral("MD001")));

    ASSERT_TRUE(parseMarkdownLintLine(
        QStringLiteral("docs/a.md:4 error MD013/line-length Line length"),
        &d));
    EXPECT_EQ(d.file, QStringLiteral("docs/a.md"));
    EXPECT_EQ(d.line, 3);
    EXPECT_EQ(d.column, 0);
    EXPECT_EQ(d.severity, 1);

    EXPECT_FALSE(parseMarkdownLintLine(QStringLiteral("just plain text"), &d));
}
