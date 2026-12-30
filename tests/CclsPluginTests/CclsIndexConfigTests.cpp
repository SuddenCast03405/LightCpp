// Tests for ccls' index configuration and progress parsing.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "CclsIndexConfig.hpp"

namespace Ccls = LightCpp::Plugin::Ccls;
using Ccls::CclsIndexSettings;
using LightCpp::Plugin::LanguageServerContext;

namespace {

void writeFile(const QString& path, const QByteArray& contents = {})
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

QJsonObject parse(const QString& text)
{
    return QJsonDocument::fromJson(text.toUtf8()).object();
}

}  // namespace

TEST(CclsIndexConfig, FindsADatabaseBelowTheProjectRoot)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString database =
        dir.filePath(QStringLiteral("build/compile_commands.json"));
    writeFile(database, "[]");
    EXPECT_EQ(Ccls::findCompilationDatabase(dir.path()),
              QFileInfo(database).absoluteFilePath());
}

TEST(CclsIndexConfig, DatabasePathWinsOverDiscovery)
{
    LanguageServerContext context;
    context.projectDatabaseDirectory = QStringLiteral("/explicit/build");
    const QJsonObject init = Ccls::initObject(context, {}, 8);
    EXPECT_EQ(init.value(QStringLiteral("compilationDatabaseDirectory"))
                  .toString(),
              QStringLiteral("/explicit/build"));
}

TEST(CclsIndexConfig, ThreadsAreClampedToTheMachine)
{
    CclsIndexSettings settings;
    settings.threads = 512;
    const QJsonObject init = Ccls::initObject({}, settings, 8);
    EXPECT_EQ(init.value(QStringLiteral("index"))
                  .toObject()
                  .value(QStringLiteral("threads"))
                  .toInt(),
              8);
}

TEST(CclsIndexConfig, ZeroThreadsLeavesTheKeyOut)
{
    CclsIndexSettings settings;
    const QJsonObject init = Ccls::initObject({}, settings, 8);
    EXPECT_FALSE(init.contains(QStringLiteral("index")));
}

TEST(CclsIndexConfig, CacheDirectoryAndDiagnosticsArePassedThrough)
{
    CclsIndexSettings settings;
    settings.cacheDirectory = QStringLiteral("/cache/ccls");
    settings.diagnosticsOnChange = false;
    const QJsonObject init = Ccls::initObject({}, settings, 4);
    EXPECT_EQ(init.value(QStringLiteral("cacheDirectory")).toString(),
              QStringLiteral("/cache/ccls"));
    EXPECT_FALSE(init.value(QStringLiteral("diagnostics"))
                     .toObject()
                     .value(QStringLiteral("onChange"))
                     .toBool(true));
}

TEST(CclsIndexConfig, ToolchainArgumentsBecomeClangExtraArgs)
{
    LanguageServerContext context;
    context.toolchainArguments = {QStringLiteral("-isystem"),
                                  QStringLiteral("/usr/include")};
    const QJsonObject init = Ccls::initObject(context, {}, 4);
    const QJsonArray extra =
        init.value(QStringLiteral("clang"))
            .toObject()
            .value(QStringLiteral("extraArgs"))
            .toArray();
    ASSERT_EQ(extra.size(), 2);
    EXPECT_EQ(extra.at(0).toString(), QStringLiteral("-isystem"));
}

TEST(CclsIndexConfig, EmptyConfigurationProducesNoArgument)
{
    LanguageServerContext context;
    EXPECT_TRUE(Ccls::initArgument(context, {}, 4).isEmpty());
}

TEST(CclsIndexConfig, ProgressParsing)
{
    const Ccls::IndexProgress progress = Ccls::parseIndexProgress(parse(
        QStringLiteral(R"({"title":"index","message":"parsing","percentage":42})")));
    ASSERT_TRUE(progress.valid);
    EXPECT_EQ(progress.percentage, 42);
    EXPECT_EQ(Ccls::statusText(progress),
              QStringLiteral("index: parsing 42%"));
}

TEST(CclsIndexConfig, ProgressPercentageIsClamped)
{
    const Ccls::IndexProgress progress = Ccls::parseIndexProgress(parse(
        QStringLiteral(R"({"title":"index","percentage":250,"done":true})")));
    EXPECT_EQ(progress.percentage, 100);
    EXPECT_EQ(Ccls::statusText(progress),
              QStringLiteral("index 100% (done)"));
}

TEST(CclsIndexConfig, InvalidProgressHasNoStatus)
{
    EXPECT_FALSE(Ccls::parseIndexProgress({}).valid);
    EXPECT_TRUE(Ccls::statusText({}).isEmpty());
}

TEST(CclsIndexConfig, BackendDescriptionNamesTheMissingPieces)
{
    const QString text = Ccls::backendDescription(
        QStringLiteral("/usr/bin/ccls"), {}, QString());
    EXPECT_TRUE(text.contains(QStringLiteral("ccls")));
    EXPECT_TRUE(text.contains(QStringLiteral(".ccls-cache")));
    EXPECT_TRUE(text.contains(QStringLiteral("no compile_commands.json")));
}
