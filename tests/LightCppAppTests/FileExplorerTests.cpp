// FileExplorerTests — the Explorer's file-management API: create a file or
// folder in a directory, rename an entry, delete an entry (to the trash).
// The context menu is built on these methods; the dialogs are the only part
// that is not exercised here.

#include "LightCpp/App/FileExplorer.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <gtest/gtest.h>

namespace {

bool writeFile(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(contents) == contents.size();
}

}  // namespace

TEST(FileExplorerTest, CreatesFileAndFolderInRoot)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    FileExplorer explorer;
    explorer.setRootPath(temp.path());

    int changed = 0;
    QObject::connect(&explorer, &FileExplorer::filesystemChanged,
                     [&](const QString&) { ++changed; });

    QString path;
    QString error;
    ASSERT_TRUE(explorer.createFileIn(temp.path(), QStringLiteral("notes.txt"),
                                      &path, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo::exists(path));
    EXPECT_EQ(changed, 1);

    ASSERT_TRUE(explorer.createFolderIn(temp.path(), QStringLiteral("sub"), &path, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo(path).isDir());
    EXPECT_EQ(changed, 2);
}

TEST(FileExplorerTest, RenamesEntryAndEmitsOldAndNewPath)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    const QString original = root.filePath(QStringLiteral("a.cpp"));
    ASSERT_TRUE(writeFile(original, QByteArrayLiteral("int main() {}\n")));

    FileExplorer explorer;
    explorer.setRootPath(temp.path());

    QString oldPath;
    QString newPath;
    QObject::connect(&explorer, &FileExplorer::entryRenamed,
                     [&](const QString& from, const QString& to) {
                         oldPath = from;
                         newPath = to;
                     });

    QString result;
    QString error;
    ASSERT_TRUE(explorer.renameEntry(original, QStringLiteral("b.cpp"), &result, &error))
        << error.toStdString();
    EXPECT_EQ(oldPath, original);
    EXPECT_EQ(QFileInfo(newPath).fileName(), QStringLiteral("b.cpp"));
    EXPECT_FALSE(QFileInfo::exists(original));
    EXPECT_TRUE(QFileInfo::exists(root.filePath(QStringLiteral("b.cpp"))));
}

TEST(FileExplorerTest, DeletesEntryToTrashOrReportsFailure)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    const QString path = root.filePath(QStringLiteral("trashme.txt"));
    ASSERT_TRUE(writeFile(path, QByteArrayLiteral("bye\n")));

    FileExplorer explorer;
    explorer.setRootPath(temp.path());
    int changed = 0;
    QObject::connect(&explorer, &FileExplorer::filesystemChanged,
                     [&](const QString&) { ++changed; });

    QString error;
    if (explorer.deleteEntry(path, &error)) {
        EXPECT_EQ(changed, 1);
        EXPECT_FALSE(QFileInfo::exists(path));
    } else {
        EXPECT_TRUE(QFileInfo::exists(path));
        EXPECT_FALSE(error.isEmpty());
    }
}

TEST(FileExplorerTest, RefusesInvalidNames)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    FileExplorer explorer;
    explorer.setRootPath(temp.path());

    QString error;
    EXPECT_FALSE(explorer.createFileIn(temp.path(), QStringLiteral("a/b.txt"),
                                       nullptr, &error));
    EXPECT_FALSE(error.isEmpty());
    error.clear();
    EXPECT_FALSE(explorer.createFolderIn(temp.path(), QString(), nullptr, &error));
    EXPECT_FALSE(error.isEmpty());
}
