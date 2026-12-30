// SECTION discovery and Catch2 filter/tag spelling.

#include <gtest/gtest.h>

#include "Catch2Support.hpp"

namespace Catch = LightCpp::Plugins::Catch2;

TEST(Catch2Support, FindsNestedSectionsWithLines)
{
    const QString source =
        "TEST_CASE(\"vector\", \"[math]\")\n"
        "{\n"
        "    SECTION(\"empty\") {\n"
        "        SECTION(\"reserve\") { }\n"
        "    }\n"
        "    SECTION(\"full\") { }\n"
        "}\n";
    const auto sections = Catch::sections(source);
    ASSERT_EQ(sections.size(), 3);
    EXPECT_EQ(sections.at(0).name, QStringLiteral("empty"));
    EXPECT_EQ(sections.at(0).depth, 1);
    EXPECT_EQ(sections.at(0).line, 3);
    EXPECT_EQ(sections.at(1).name, QStringLiteral("reserve"));
    EXPECT_EQ(sections.at(1).depth, 2);
    EXPECT_EQ(sections.at(2).depth, 1);
}

TEST(Catch2Support, BuildsTagExpressionsAndQuotedFilters)
{
    EXPECT_EQ(Catch::tagExpression({QStringLiteral("fast"),
                                    QStringLiteral("[math]")}),
              QStringLiteral("[fast][math]"));
    EXPECT_EQ(Catch::runFilter(QStringLiteral("can resize"), {}),
              QStringLiteral("\"can resize\""));
    EXPECT_EQ(Catch::runFilter(QStringLiteral("adds"), {QStringLiteral("slow")}),
              QStringLiteral("adds [slow]"));
}
