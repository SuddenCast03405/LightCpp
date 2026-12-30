// Folding, auto-indent and snippets.

#include <gtest/gtest.h>

#include "CppEditing.hpp"

namespace Edit = LightCpp::Plugin::CppBase::Editing;

TEST(CppEditing, FoldsBracesRegionsAndPreprocessor)
{
    const QString text =
        "#pragma region Helpers\n"
        "int f()\n"
        "{\n"
        "    return 1;\n"
        "}\n"
        "#pragma endregion\n"
        "#if 0\n"
        "int dead;\n"
        "#endif\n";
    const auto regions = Edit::foldRegions(text);
    QStringList kinds;
    for (const auto& region : regions) {
        kinds.append(region.kind);
    }
    EXPECT_TRUE(kinds.contains(QStringLiteral("region")));
    EXPECT_TRUE(kinds.contains(QStringLiteral("brace")));
    EXPECT_TRUE(kinds.contains(QStringLiteral("preprocessor")));
}

TEST(CppEditing, BracesInsideStringsAndCommentsDoNotFold)
{
    const QString text =
        "const char* s = \"{\";\n"
        "// }\n"
        "int f() {\n"
        "    return 0;\n"
        "}\n";
    const auto regions = Edit::foldRegions(text);
    ASSERT_EQ(regions.size(), 1);
    EXPECT_EQ(regions.first().kind, QStringLiteral("brace"));
    EXPECT_EQ(regions.first().startLine, 2);
    EXPECT_EQ(regions.first().endLine, 4);
}

TEST(CppEditing, IndentFollowsOpeningBraceAndCaseLabel)
{
    EXPECT_EQ(Edit::indentForNewLine(QStringLiteral("    if (x) {")), QStringLiteral("        "));
    EXPECT_EQ(Edit::indentForNewLine(QStringLiteral("case 1:")), QStringLiteral("    "));
    EXPECT_TRUE(Edit::closesBlock(QStringLiteral("    }")));
}

TEST(CppEditing, SnippetsExpandByPrefix)
{
    EXPECT_TRUE(Edit::expandSnippet(QStringLiteral("main"))
                    .contains(QStringLiteral("int main")));
    EXPECT_TRUE(Edit::expandSnippet(QStringLiteral("for"))
                    .contains(QStringLiteral("for (int i")));
    EXPECT_TRUE(Edit::expandSnippet(QStringLiteral("missing")).isEmpty());
}
