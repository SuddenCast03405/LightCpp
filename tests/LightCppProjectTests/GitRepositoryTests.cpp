// GitRepositoryTests — finding the repository that contains a folder.
//
// The panel needs this before `git status` returns so it can choose between
// "Create Repository" and the repository view. A plain directory, a normal
// checkout, a nested folder and a linked-worktree `.git` file are covered.

#include "LightCpp/Project/GitRepository.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <gtest/gtest.h>

namespace {

using LightCpp::Project::gitRepositoryRoot;

TEST(GitRepository, PlainFolderHasNoRepository)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    EXPECT_FALSE(gitRepositoryRoot(temp.path()).has_value());
}

TEST(GitRepository, DotGitDirectoryIsTheRoot)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    ASSERT_TRUE(QDir(temp.path()).mkdir(QStringLiteral(".git")));

    const auto root = gitRepositoryRoot(temp.path());
    ASSERT_TRUE(root.has_value());
    EXPECT_EQ(QDir(*root).absolutePath(), QDir(temp.path()).absolutePath());
}

TEST(GitRepository, NestedFolderFindsTheParentRepository)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    ASSERT_TRUE(QDir(temp.path()).mkdir(QStringLiteral(".git")));
    ASSERT_TRUE(QDir(temp.path()).mkpath(QStringLiteral("src/deep")));

    const auto root = gitRepositoryRoot(QDir(temp.path()).filePath(
        QStringLiteral("src/deep")));
    ASSERT_TRUE(root.has_value());
    EXPECT_EQ(QDir(*root).absolutePath(), QDir(temp.path()).absolutePath());
}

TEST(GitRepository, DotGitFileIsAlsoARepository)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QFile dotGit(QDir(temp.path()).filePath(QStringLiteral(".git")));
    ASSERT_TRUE(dotGit.open(QIODevice::WriteOnly));
    dotGit.write("gitdir: /elsewhere/worktrees/main\n");
    dotGit.close();

    const auto root = gitRepositoryRoot(temp.path());
    ASSERT_TRUE(root.has_value());
    EXPECT_EQ(QDir(*root).absolutePath(), QDir(temp.path()).absolutePath());
}

TEST(GitRepository, MissingFolderHasNoRepository)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    EXPECT_FALSE(gitRepositoryRoot(QDir(temp.path()).filePath(
        QStringLiteral("does-not-exist"))).has_value());
    EXPECT_FALSE(gitRepositoryRoot(QString()).has_value());
}

}  // namespace
