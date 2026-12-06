// ClangConfigDiscoveryTests — the "automatic discovery" promise of
// lightcpp.1.md §2, tested without a compiler.
//
// The interesting cases are not "a file exists in the project root" but the
// mixed ones: a project that overrides .clang-format locally while inheriting
// .clang-tidy from a shared parent must get exactly that, nearest file per
// name, not one directory for all three.

#include "ClangConfigDiscovery.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>

using LightCpp::Plugin::ClangCore::ClangConfigDiscovery;
using LightCpp::Plugin::ClangCore::ClangConfigFiles;

namespace {

bool writeFile(const QString& path)
{
    const QDir parent = QFileInfo(path).absoluteDir();
    if (!parent.exists() && !QDir().mkpath(parent.absolutePath())) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write("{}\n");
    return true;
}

}  // namespace

TEST(ClangConfigDiscovery, EmptyInputFindsNothing)
{
    EXPECT_FALSE(ClangConfigDiscovery::discover(QString()).any());
    EXPECT_FALSE(ClangConfigDiscovery::inDirectory(QString()).any());
}

TEST(ClangConfigDiscovery, FindsFilesInTheStartingDirectory)
{
    QTemporaryDir root;
    ASSERT_TRUE(root.isValid());
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral(".clang-format"))));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral(".clang-tidy"))));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral(".clangd"))));

    // inDirectory() does no walking: it is the project-root query.
    const ClangConfigFiles local =
        ClangConfigDiscovery::inDirectory(root.path());
    EXPECT_EQ(local.clangFormat,
              QDir(root.path()).filePath(QStringLiteral(".clang-format")));
    EXPECT_EQ(local.clangTidy,
              QDir(root.path()).filePath(QStringLiteral(".clang-tidy")));
    EXPECT_EQ(local.clangd, QDir(root.path()).filePath(QStringLiteral(".clangd")));
    EXPECT_TRUE(local.hasFormat());
    EXPECT_TRUE(local.hasTidy());
}

TEST(ClangConfigDiscovery, WalksUpFromASourceFile)
{
    QTemporaryDir root;
    ASSERT_TRUE(root.isValid());
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral(".clang-format"))));

    const QString deep = root.filePath(QStringLiteral("src/core/detail"));
    ASSERT_TRUE(QDir().mkpath(deep));
    const QString source = QDir(deep).filePath(QStringLiteral("main.cpp"));
    ASSERT_TRUE(writeFile(source));

    const ClangConfigFiles found = ClangConfigDiscovery::discover(source);
    EXPECT_EQ(found.clangFormat, root.filePath(QStringLiteral(".clang-format")));
    EXPECT_FALSE(found.hasTidy());
}

TEST(ClangConfigDiscovery, NearestFileWinsPerName)
{
    QTemporaryDir root;
    ASSERT_TRUE(root.isValid());
    // Shared parent owns tidy; the subproject overrides formatting only.
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral(".clang-tidy"))));
    const QString project = root.filePath(QStringLiteral("project"));
    ASSERT_TRUE(QDir().mkpath(project));
    ASSERT_TRUE(writeFile(QDir(project).filePath(QStringLiteral(".clang-format"))));

    const ClangConfigFiles found =
        ClangConfigDiscovery::discover(QDir(project).filePath(QStringLiteral("a.cpp")));
    EXPECT_EQ(found.clangFormat,
              QDir(project).filePath(QStringLiteral(".clang-format")));
    EXPECT_EQ(found.clangTidy, root.filePath(QStringLiteral(".clang-tidy")));
}

TEST(ClangConfigDiscovery, MissingDirectoryIsNotAnError)
{
    const ClangConfigFiles found =
        ClangConfigDiscovery::discover(QStringLiteral("/definitely/not/here/a.cpp"));
    EXPECT_FALSE(found.any());
}
