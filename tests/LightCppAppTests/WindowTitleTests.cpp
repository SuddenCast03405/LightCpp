// WindowTitleTests — the title-bar rules: a project file shows
// "file - project - LightC++ IDE"; a non-project file (including Untitled)
// never shows the project name; the start page is just the IDE name.

#include "LightCpp/App/WindowTitle.hpp"

#include <gtest/gtest.h>

namespace WT = LightCpp::App::WindowTitle;

TEST(WindowTitleTest, ProjectFileShowsFileProjectThenIde)
{
    const QString title = WT::compose(QStringLiteral("main.cpp"),
                                      QStringLiteral("Demo"),
                                      /*belongsToProject=*/true,
                                      /*isSavedFile=*/true);
    EXPECT_EQ(title, QStringLiteral("main.cpp - Demo - LightC++ IDE"));
}

TEST(WindowTitleTest, FileOutsideProjectShowsNoProjectName)
{
    const QString title = WT::compose(QStringLiteral("notes.txt"),
                                      QStringLiteral("Demo"),
                                      /*belongsToProject=*/false,
                                      /*isSavedFile=*/true);
    EXPECT_EQ(title, QStringLiteral("notes.txt - LightC++ IDE"));
}

TEST(WindowTitleTest, UntitledBufferNeverShowsProjectName)
{
    // An Untitled tab is a name but not a saved file: the project name must
    // not appear even with a project open and a path "inside" it.
    const QString title = WT::compose(QStringLiteral("Untitled-1"),
                                      QStringLiteral("Demo"),
                                      /*belongsToProject=*/true,
                                      /*isSavedFile=*/false);
    EXPECT_EQ(title, QStringLiteral("Untitled-1 - LightC++ IDE"));
}

TEST(WindowTitleTest, StartPageShowsOnlyTheIdeName)
{
    EXPECT_EQ(WT::compose(QString(), QStringLiteral("Demo"),
                          /*belongsToProject=*/true, /*isSavedFile=*/false),
              QStringLiteral("LightC++ IDE"));
    EXPECT_EQ(WT::compose(QString(), QString(), false, false),
              QStringLiteral("LightC++ IDE"));
}

TEST(WindowTitleTest, NoProjectOpenShowsFileThenIde)
{
    EXPECT_EQ(WT::compose(QStringLiteral("main.cpp"), QString(),
                          /*belongsToProject=*/false, /*isSavedFile=*/true),
              QStringLiteral("main.cpp - LightC++ IDE"));
}

TEST(WindowTitleTest, IsInsideProjectMatchesRootAndChildren)
{
    const QString root = QStringLiteral("/tmp/project");
    EXPECT_TRUE(WT::isInsideProject(QStringLiteral("/tmp/project/main.cpp"), root));
    EXPECT_TRUE(WT::isInsideProject(QStringLiteral("/tmp/project/src/a/b.cpp"), root));
    EXPECT_TRUE(WT::isInsideProject(root, root));
    EXPECT_FALSE(WT::isInsideProject(QStringLiteral("/tmp/project-other/main.cpp"), root));
    EXPECT_FALSE(WT::isInsideProject(QStringLiteral("/tmp/other/main.cpp"), root));
    EXPECT_FALSE(WT::isInsideProject(QString(), root));
    EXPECT_FALSE(WT::isInsideProject(QStringLiteral("/tmp/project/main.cpp"), QString()));
}
