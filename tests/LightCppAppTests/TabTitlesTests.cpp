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

TEST(TabTitlesTest, WindowsStylePathsDisambiguateToo)
{
    // A session or project file written on Windows carries backslashes; the
    // splitter has to treat them as separators on every host, otherwise both
    // tabs end up labelled "main.cpp".
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("C:\\work\\alpha\\main.cpp"),
         QStringLiteral("C:\\work\\beta\\main.cpp")});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("alpha/main.cpp"),
                           QStringLiteral("beta/main.cpp")}));
}

TEST(TabTitlesTest, BackslashAndSlashSpellingsAreTheSamePath)
{
    const QStringList titles = TT::disambiguatedTabTitles(
        {QStringLiteral("C:\\work\\proj\\main.cpp"),
         QStringLiteral("C:/work/proj/main.cpp")});
    EXPECT_EQ(titles,
              (QStringList{QStringLiteral("main.cpp"),
                           QStringLiteral("main.cpp")}));
}

TEST(TabTitlesTest, PathsUnderADirectoryAreRecognised)
{
    EXPECT_TRUE(TT::pathIsUnderDirectory(
        QStringLiteral("/tmp/proj/src/main.cpp"), QStringLiteral("/tmp/proj")));
    // A backslash path from a Windows session is understood on any host.
    EXPECT_TRUE(TT::pathIsUnderDirectory(
        QStringLiteral("C:\\work\\proj\\src\\main.cpp"),
        QStringLiteral("C:\\work\\proj")));
    EXPECT_TRUE(TT::pathIsUnderDirectory(
        QStringLiteral("C:/work/proj/src/main.cpp"),
        QStringLiteral("C:/work/proj")));
}

TEST(TabTitlesTest, ADirectoryNamePrefixIsNotAContainment)
{
    // "/tmp/project" starts with "/tmp/proj" as a string but is a sibling
    // directory, not a child — the previous prefix comparison closed the
    // wrong project's tabs.
    EXPECT_FALSE(TT::pathIsUnderDirectory(
        QStringLiteral("/tmp/project/main.cpp"), QStringLiteral("/tmp/proj")));
    EXPECT_FALSE(TT::pathIsUnderDirectory(
        QStringLiteral("/tmp/proj"), QStringLiteral("/tmp/proj")));
    EXPECT_FALSE(TT::pathIsUnderDirectory(QString(), QStringLiteral("/tmp/proj")));
}
