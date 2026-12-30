// CMakeCache parsing and value editing.

#include <gtest/gtest.h>

#include <QFile>
#include <QTemporaryDir>

#include "CMakeCache.hpp"

namespace CM = LightCpp::Plugin::CMake;

TEST(CMakeCache, ReadsEntriesAndAdvancedFlag)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("CMakeCache.txt"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(
        "//No help, variable specified on the command line.\n"
        "CMAKE_BUILD_TYPE:STRING=Debug\n"
        "\n"
        "//ADVANCED property for variable: HIDDEN_OPTION\n"
        "HIDDEN_OPTION:BOOL=ON\n"
        "//Internal bookkeeping\n"
        "CMAKE_INTERNAL:INTERNAL=1\n");
    file.close();

    const auto entries = CM::readCMakeCache(path);
    ASSERT_EQ(entries.size(), 3);
    EXPECT_EQ(entries.first().name, QStringLiteral("CMAKE_BUILD_TYPE"));
    EXPECT_EQ(entries.first().type, QStringLiteral("STRING"));
    EXPECT_EQ(entries.first().value, QStringLiteral("Debug"));
    EXPECT_TRUE(entries.at(1).advanced);
    EXPECT_EQ(CM::editableCacheEntries(entries).size(), 1);
}

TEST(CMakeCache, WriteKeepsTheTypeAndOtherLines)
{
    const QString text = QStringLiteral(
        "A:BOOL=ON\nB:PATH=/usr\n");
    const QString updated = CM::writeCacheVariable(text, QStringLiteral("A"),
                                                   QStringLiteral("OFF"));
    EXPECT_TRUE(updated.contains(QStringLiteral("A:BOOL=OFF")));
    EXPECT_TRUE(updated.contains(QStringLiteral("B:PATH=/usr")));
    EXPECT_EQ(CM::writeCacheVariable(text, QStringLiteral("missing"),
                                     QStringLiteral("x")),
              text);
}
