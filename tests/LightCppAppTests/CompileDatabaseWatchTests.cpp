// CompileDatabaseWatchTests — the two pieces of bookkeeping that keep a
// language server honest across a build (G10) and a project switch (G11).

#include "LightCpp/App/CompileDatabaseWatch.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QString>
#include <QTemporaryDir>

using namespace LightCpp::App::CompileDatabaseWatch;

namespace {

void writeDatabase(const QString& root, const QString& relative,
                   const QByteArray& contents = QByteArray("[]"))
{
    const QString dir = QDir(root).filePath(relative);
    ASSERT_TRUE(QDir().mkpath(dir));
    QFile file(QDir(dir).filePath(QStringLiteral("compile_commands.json")));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(CompileDatabaseWatch, AbsentDatabaseIsAnEmptyStamp)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const Stamp stamp = stampFor(temp.path());
    EXPECT_TRUE(stamp.directory.isEmpty());
    EXPECT_EQ(stamp.stampMs, 0);
}

TEST(CompileDatabaseWatch, FirstDatabaseAppearingIsAChange)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const Stamp before = stampFor(temp.path());

    writeDatabase(temp.path(), QStringLiteral("build"));
    const Stamp after = stampFor(temp.path());

    // Before: no database anywhere; after: one under build/.
    EXPECT_TRUE(before.directory.isEmpty());
    EXPECT_FALSE(after.directory.isEmpty());
    EXPECT_TRUE(databaseChanged(before, after));
}

TEST(CompileDatabaseWatch, RewritingTheDatabaseIsAChange)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeDatabase(temp.path(), QStringLiteral("build"));
    const Stamp first = stampFor(temp.path());
    // Different length -> the fingerprint differs even when the mtime is
    // too coarse to tell (same second).
    writeDatabase(temp.path(), QStringLiteral("build"),
                  QByteArray("[] /* regenerated */"));
    const Stamp second = stampFor(temp.path());

    EXPECT_TRUE(databaseChanged(first, second));
}

TEST(CompileDatabaseWatch, SameDatabaseIsNotAChange)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeDatabase(temp.path(), QStringLiteral("build"));
    EXPECT_FALSE(databaseChanged(stampFor(temp.path()), stampFor(temp.path())));
}

TEST(CompileDatabaseWatch, MovingTheDatabaseIsAChange)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeDatabase(temp.path(), QStringLiteral("build"));
    const Stamp build = stampFor(temp.path());
    QFile(QDir(QDir(temp.path()).filePath(QStringLiteral("build")))
              .filePath(QStringLiteral("compile_commands.json")))
        .remove();
    writeDatabase(temp.path(), QStringLiteral("out/build/preset"));
    const Stamp preset = stampFor(temp.path());

    EXPECT_TRUE(databaseChanged(build, preset));
}

TEST(CompileDatabaseWatch, DocumentsInsideTheProjectAreKept)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString root = temp.path();
    const QString inside = QDir(root).filePath(QStringLiteral("src/main.cpp"));
    ASSERT_TRUE(QDir().mkpath(QDir(root).filePath(QStringLiteral("src"))));
    { QFile f(inside); ASSERT_TRUE(f.open(QIODevice::WriteOnly)); }

    const QSet<QString> open{inside, root};
    const QSet<QString> outside = documentsOutsideProject(open, root);
    EXPECT_TRUE(outside.isEmpty());
}

TEST(CompileDatabaseWatch, DocumentsFromTheOldProjectAreReported)
{
    QTemporaryDir first;
    QTemporaryDir second;
    ASSERT_TRUE(first.isValid());
    ASSERT_TRUE(second.isValid());
    const QString fromOld =
        QDir(first.path()).filePath(QStringLiteral("src/library.cpp"));
    ASSERT_TRUE(QDir().mkpath(QDir(first.path()).filePath(QStringLiteral("src"))));
    { QFile f(fromOld); ASSERT_TRUE(f.open(QIODevice::WriteOnly)); }
    const QString fromNew =
        QDir(second.path()).filePath(QStringLiteral("main.cpp"));
    { QFile f(fromNew); ASSERT_TRUE(f.open(QIODevice::WriteOnly)); }

    const QSet<QString> open{fromOld, fromNew};
    const QSet<QString> outside = documentsOutsideProject(open, second.path());
    EXPECT_TRUE(outside.contains(fromOld));
    EXPECT_FALSE(outside.contains(fromNew));
}

TEST(CompileDatabaseWatch, NoProjectMeansEveryDocumentIsOutside)
{
    const QSet<QString> open{QStringLiteral("/some/file.cpp")};
    EXPECT_EQ(documentsOutsideProject(open, QString()), open);
}
