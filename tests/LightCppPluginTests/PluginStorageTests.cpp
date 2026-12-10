// PluginStorageTests — 每个插件的私有目录：路径规则、越界防护、读写与删除。
//
// 这些行为是"插件设置存在插件自己的文件里"的地基：目录名可预测、名字不能
// 逃出目录、写坏了不会留下半个文件、卸载时能整目录删掉。

#include "LightCpp/Plugin/PluginStorage.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>

using LightCpp::Plugin::PluginStorage;

TEST(PluginStorage, IdsBecomeFileSystemSafeDirectoryNames)
{
    EXPECT_EQ(PluginStorage::sanitizeId(QStringLiteral("cpp-support")),
              QStringLiteral("cpp-support"));
    EXPECT_EQ(PluginStorage::sanitizeId(QStringLiteral("Qt/C++")),
              QStringLiteral("qt-c"));
    EXPECT_EQ(PluginStorage::sanitizeId(QStringLiteral("  Rust  ")),
              QStringLiteral("rust"));
    // Runs of separators collapse and never leave a trailing dash.
    EXPECT_EQ(PluginStorage::sanitizeId(QStringLiteral("a..b//c--")),
              QStringLiteral("a-b-c"));
    EXPECT_TRUE(PluginStorage::sanitizeId(QStringLiteral("../../etc")).isEmpty()
                == false);
}

TEST(PluginStorage, TheDirectoryIsRootSlashId)
{
    PluginStorage storage(QStringLiteral("/tmp/config/plugins"),
                          QStringLiteral("cpp-support"));
    ASSERT_TRUE(storage.isValid());
    EXPECT_EQ(QDir::cleanPath(storage.directory()),
              QDir::cleanPath(QStringLiteral("/tmp/config/plugins/cpp-support")));
}

TEST(PluginStorage, EnsureCreatesTheFolder)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    PluginStorage storage(temp.path(), QStringLiteral("cpp-support"));
    QString error;
    EXPECT_TRUE(storage.ensure(&error)) << error.toStdString();
    EXPECT_TRUE(QDir(storage.directory()).exists());
}

TEST(PluginStorage, NamesThatEscapeTheFolderAreRejected)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    PluginStorage storage(temp.path(), QStringLiteral("demo"));
    EXPECT_TRUE(storage.filePath(QStringLiteral("../escape.json")).isEmpty());
    EXPECT_TRUE(storage.filePath(QStringLiteral("/etc/passwd")).isEmpty());
    EXPECT_TRUE(storage.filePath(QStringLiteral("a\\b.json")).isEmpty());
    EXPECT_TRUE(storage.filePath(QStringLiteral("a/../../b.json")).isEmpty());
    // Nested names inside the folder stay legal.
    EXPECT_FALSE(storage.filePath(QStringLiteral("cache/index.json")).isEmpty());
}

TEST(PluginStorage, JsonRoundTripsAndMissingFilesAreEmpty)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    PluginStorage storage(temp.path(), QStringLiteral("cpp-support"));

    // Never saved: an empty object, not an error.
    QString error;
    EXPECT_TRUE(storage.readJson(QStringLiteral("settings.json"), &error).isEmpty());
    EXPECT_TRUE(error.isEmpty());

    QJsonObject values;
    values.insert(QStringLiteral("compiler.path"), QStringLiteral("/usr/bin/g++"));
    values.insert(QStringLiteral("clangd.tidy"), true);
    values.insert(QStringLiteral("standard.cpp"), QStringLiteral("c++20"));
    ASSERT_TRUE(storage.writeJson(QStringLiteral("settings.json"), values, &error))
        << error.toStdString();

    const QJsonObject read = storage.readJson(QStringLiteral("settings.json"));
    EXPECT_EQ(read.value(QStringLiteral("compiler.path")).toString(),
              QStringLiteral("/usr/bin/g++"));
    EXPECT_TRUE(read.value(QStringLiteral("clangd.tidy")).toBool());
    EXPECT_EQ(read.value(QStringLiteral("standard.cpp")).toString(),
              QStringLiteral("c++20"));
    EXPECT_EQ(storage.files(), QStringList{QStringLiteral("settings.json")});
}

TEST(PluginStorage, RemoveAllDeletesTheFolderAndReportsSuccessWhenAbsent)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    PluginStorage storage(temp.path(), QStringLiteral("demo"));
    ASSERT_TRUE(storage.writeJson(QStringLiteral("settings.json"), {}));

    QString error;
    EXPECT_TRUE(storage.removeAll(&error)) << error.toStdString();
    EXPECT_FALSE(QDir(storage.directory()).exists());
    // Idempotent: deleting what is already gone is fine (uninstall runs it
    // for plugins that never saved anything).
    EXPECT_TRUE(storage.removeAll(&error)) << error.toStdString();
}
