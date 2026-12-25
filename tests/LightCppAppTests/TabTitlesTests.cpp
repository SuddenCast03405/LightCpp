// TabTitlesTests — two open files with the same base name must not produce
// two identical tab labels; the shortest distinguishing parent prefix wins.

#include "LightCpp/App/TabTitles.hpp"

#include <gtest/gtest.h>

namespace TT = LightCpp::App;

TEST(TabTitlesTest, UniqueNamesKeepTheirBaseName)
{
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("/tmp/one/main.cpp"),
         QStringLiteral("/tmp/two/notes.txt")});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("main.cpp"),
                           QStringLiteral("notes.txt")}));
}

TEST(TabTitlesTest, SameBaseNameGainsTheParentDirectory)
{
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("/tmp/lcpp-test-repo/src/main.cpp"),
         QStringLiteral("/tmp/lcpp-newproj/cpp-demo/main.cpp")});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("src/main.cpp"),
                           QStringLiteral("cpp-demo/main.cpp")}));
}

TEST(TabTitlesTest, RepeatedParentNameGrowsFurtherUp)
{
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("/tmp/a/src/main.cpp"),
         QStringLiteral("/tmp/b/src/main.cpp")});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("a/src/main.cpp"),
                           QStringLiteral("b/src/main.cpp")}));
}

TEST(TabTitlesTest, EmptyPathsStayEmpty)
{
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("/tmp/one/main.cpp"), QString()});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("main.cpp"), QString()}));
}

TEST(TabTitlesTest, TheSameFileOpenedTwiceKeepsOneName)
{
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("/tmp/one/main.cpp"),
         QStringLiteral("/tmp/one/main.cpp")});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("main.cpp"),
                           QStringLiteral("main.cpp")}));
}
