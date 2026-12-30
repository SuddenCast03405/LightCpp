// cdb symbol paths, pdb discovery and dump command lines.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "CdbSupport.hpp"

namespace Cdb = LightCpp::Plugin::Cdb;

TEST(CdbSupport, SymbolConfigIncludesLocalAndServerPaths)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString binary = dir.filePath(QStringLiteral("app.exe"));
    QFile file(binary);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.close();

    const Cdb::SymbolConfig config = Cdb::symbolConfigFor(binary);
    EXPECT_TRUE(config.localPaths.contains(dir.path()));
    const QStringList commands = Cdb::symbolCommands(config);
    ASSERT_EQ(commands.size(), 2);
    EXPECT_TRUE(commands.first().startsWith(QStringLiteral(".sympath ")));
    EXPECT_TRUE(commands.first().contains(QStringLiteral("msdl.microsoft.com")));
    EXPECT_EQ(commands.at(1), QStringLiteral(".reload"));
}

TEST(CdbSupport, FindsPdbNextToTheImage)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QFile pdb(dir.filePath(QStringLiteral("app.pdb")));
    ASSERT_TRUE(pdb.open(QIODevice::WriteOnly));
    pdb.close();
    const QStringList files = Cdb::pdbFilesFor(dir.filePath(QStringLiteral("app.exe")));
    ASSERT_EQ(files.size(), 1);
    EXPECT_TRUE(files.first().endsWith(QStringLiteral("app.pdb")));
}

TEST(CdbSupport, DumpAnalysisCommandNamesTheDumpAndBinary)
{
    const QStringList arguments =
        Cdb::dumpAnalysisCommand(QStringLiteral("/tmp/crash.dmp"),
                                 QStringLiteral("/tmp/app.exe"));
    EXPECT_TRUE(arguments.contains(QStringLiteral("/tmp/crash.dmp")));
    EXPECT_TRUE(arguments.contains(QStringLiteral("!analyze -v; kv; q")));
    EXPECT_TRUE(arguments.contains(QStringLiteral("/tmp")));
}
