// FileOperationsTests — the rules behind the Explorer / Project page file
// management actions: name validation, create file/folder, rename and
// delete-to-trash. No widgets are needed for these.

#include "LightCpp/App/FileOperations.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using LightCpp::App::FileOperations::NameCheck;

TEST(FileOperationsTest, RejectsNamesThatCannotBeAFileName)
{
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("main.cpp")),
              NameCheck::Ok);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("")),
              NameCheck::Empty);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("   ")),
              NameCheck::Empty);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("a/b")),
              NameCheck::Separator);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("a\\b")),
              NameCheck::Separator);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral(".")),
              NameCheck::ReservedName);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("..")),
              NameCheck::ReservedName);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("CON")),
              NameCheck::ReservedName);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("nul.txt")),
              NameCheck::ReservedName);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("a*b")),
              NameCheck::InvalidCharacter);
    EXPECT_EQ(LightCpp::App::FileOperations::checkName(QStringLiteral("trail.")),
              NameCheck::InvalidCharacter);
}

TEST(FileOperationsTest, CreatesFileAndRefusesOverwrite)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QString path;
    QString error;
    ASSERT_TRUE(LightCpp::App::FileOperations::createFile(
        temp.path(), QStringLiteral("hello.cpp"), &path, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo::exists(path));
    EXPECT_EQ(QFileInfo(path).fileName(), QStringLiteral("hello.cpp"));

    EXPECT_FALSE(LightCpp::App::FileOperations::createFile(
        temp.path(), QStringLiteral("hello.cpp"), &path, &error));
    EXPECT_FALSE(error.isEmpty());
}

TEST(FileOperationsTest, CreatesDirectoryAndRefusesBadNames)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QString path;
    QString error;
    ASSERT_TRUE(LightCpp::App::FileOperations::createDirectory(
        temp.path(), QStringLiteral("sub"), &path, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo(path).isDir());

    EXPECT_FALSE(LightCpp::App::FileOperations::createDirectory(
        temp.path(), QStringLiteral("sub"), &path, &error));
    EXPECT_FALSE(LightCpp::App::FileOperations::createDirectory(
        temp.path(), QStringLiteral("bad/name"), &path, &error));
}

TEST(FileOperationsTest, RenamesFileAndFolder)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(root.mkpath(QStringLiteral("oldDir")));
    {
        QFile file(root.filePath(QStringLiteral("oldDir/a.cpp")));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("int main() {}\n");
    }

    QString newPath;
    QString error;
    ASSERT_TRUE(LightCpp::App::FileOperations::rename(
        root.filePath(QStringLiteral("oldDir/a.cpp")),
        QStringLiteral("b.cpp"), &newPath, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo::exists(root.filePath(QStringLiteral("oldDir/b.cpp"))));
    EXPECT_FALSE(QFileInfo::exists(root.filePath(QStringLiteral("oldDir/a.cpp"))));

    ASSERT_TRUE(LightCpp::App::FileOperations::rename(
        root.filePath(QStringLiteral("oldDir")), QStringLiteral("newDir"),
        &newPath, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo(root.filePath(QStringLiteral("newDir"))).isDir());
    EXPECT_TRUE(QFileInfo::exists(
        root.filePath(QStringLiteral("newDir/b.cpp"))));

    // Renaming onto an existing name must fail.
    {
        QFile file(root.filePath(QStringLiteral("newDir/c.cpp")));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    }
    EXPECT_FALSE(LightCpp::App::FileOperations::rename(
        root.filePath(QStringLiteral("newDir/b.cpp")),
        QStringLiteral("c.cpp"), &newPath, &error));
    // Renaming to an invalid name must fail too.
    EXPECT_FALSE(LightCpp::App::FileOperations::rename(
        root.filePath(QStringLiteral("newDir/b.cpp")),
        QStringLiteral(".."), &newPath, &error));
}

TEST(FileOperationsTest, DeleteMovesToTrashInsteadOfUnlinking)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString path = QDir(temp.path()).filePath(QStringLiteral("gone.txt"));
    {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("bye\n");
    }
    QString error;
    const bool moved = LightCpp::App::FileOperations::moveToTrash(path, &error);
    if (moved) {
        // Moved to the trash: it is gone from the folder but the call says
        // the move happened (not an unlink).
        EXPECT_FALSE(QFileInfo::exists(path));
    } else {
        // No trash on this platform/environment: the entry must still be
        // there — the failure is reported, never a silent deletion.
        EXPECT_TRUE(QFileInfo::exists(path));
        EXPECT_FALSE(error.isEmpty());
    }
}

TEST(FileOperationsTest, DeleteRefusesMissingAndEmptyPaths)
{
    QString error;
    EXPECT_FALSE(LightCpp::App::FileOperations::moveToTrash(QString(), &error));
    EXPECT_FALSE(LightCpp::App::FileOperations::moveToTrash(
        QStringLiteral("/definitely/not/here/xyz.txt"), &error));
    EXPECT_FALSE(error.isEmpty());
}
