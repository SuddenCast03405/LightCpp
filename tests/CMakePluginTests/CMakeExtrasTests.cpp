// Presets, cache and codemodel parsing for the CMake backend.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "CMakeExtras.hpp"

namespace Cmake = LightCpp::Plugin::CMakeBackend;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(CMakeExtras, PresetsInheritAndMerge)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("CMakePresets.json")), R"({
        "version": 3,
        "configurePresets": [
            {"name": "base", "hidden": true, "generator": "Ninja",
             "cacheVariables": {"CMAKE_BUILD_TYPE": "Debug"}},
            {"name": "debug", "inherits": "base", "binaryDir": "${sourceDir}/build/debug",
             "cacheVariables": {"CMAKE_EXPORT_COMPILE_COMMANDS": "ON"}}
        ]
    })");
    const QVector<Cmake::CMakePreset> presets =
        Cmake::readPresets(dir.path(), QStringLiteral("configurePresets"));
    ASSERT_EQ(presets.size(), 2);
    const Cmake::CMakePreset debug = Cmake::findPreset(
        dir.path(), QStringLiteral("configurePresets"), QStringLiteral("debug"));
    EXPECT_EQ(debug.generator, QStringLiteral("Ninja"));
    EXPECT_EQ(debug.cacheVariables.value(QStringLiteral("CMAKE_BUILD_TYPE")),
              QStringLiteral("Debug"));
    EXPECT_EQ(debug.cacheVariables.value(
                  QStringLiteral("CMAKE_EXPORT_COMPILE_COMMANDS")),
              QStringLiteral("ON"));
}

TEST(CMakeExtras, CacheIsParsedWithTypesAndHelp)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("CMakeCache.txt")),
              "//Build type\n"
              "CMAKE_BUILD_TYPE:STRING=Release\n"
              "//Advanced variable\n"
              "//ADVANCED\n"
              "CMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON\n");
    const QVector<Cmake::CMakeCacheEntry> entries = Cmake::readCache(dir.path());
    ASSERT_EQ(entries.size(), 2);
    EXPECT_EQ(entries.at(0).key, QStringLiteral("CMAKE_BUILD_TYPE"));
    EXPECT_EQ(entries.at(0).type, QStringLiteral("STRING"));
    EXPECT_EQ(entries.at(0).value, QStringLiteral("Release"));
    EXPECT_EQ(entries.at(0).help, QStringLiteral("Build type"));
    EXPECT_TRUE(entries.at(1).advanced);
}

TEST(CMakeExtras, WritingACacheValueKeepsTheOtherLines)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("CMakeCache.txt")),
              "A:STRING=1\nB:BOOL=OFF\n");
    QString error;
    ASSERT_TRUE(Cmake::writeCacheValue(dir.path(), QStringLiteral("B"),
                                       QStringLiteral("ON"), &error))
        << error.toStdString();
    const QVector<Cmake::CMakeCacheEntry> entries = Cmake::readCache(dir.path());
    ASSERT_EQ(entries.size(), 2);
    EXPECT_EQ(entries.at(0).value, QStringLiteral("1"));
    EXPECT_EQ(entries.at(1).value, QStringLiteral("ON"));
}

TEST(CMakeExtras, CodemodelTargetsAreRead)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString reply = dir.filePath(
        QStringLiteral(".cmake/api/v1/reply"));
    writeFile(reply + QStringLiteral("/codemodel-v2-abc.json"), R"({
        "configurations": [{"targets": [{"name": "app", "jsonFile": "target-app.json"}]}]
    })");
    writeFile(reply + QStringLiteral("/target-app.json"), R"({
        "name": "app", "type": "EXECUTABLE",
        "sourceDirectory": "/src",
        "artifacts": [{"path": "/build/app"}]
    })");
    const QVector<Cmake::CMakeTargetInfo> targets =
        Cmake::readCodemodelTargets(dir.path());
    ASSERT_EQ(targets.size(), 1);
    EXPECT_EQ(targets.first().name, QStringLiteral("app"));
    EXPECT_EQ(targets.first().type, QStringLiteral("EXECUTABLE"));
    ASSERT_EQ(targets.first().artifacts.size(), 1);
}

TEST(CMakeExtras, PackageStepNamesCPack)
{
    const QList<LightCpp::Plugin::BuildStep> steps =
        Cmake::packageStepsFor(QStringLiteral("/build"),
                               QStringLiteral("ZIP"),
                               QStringLiteral("/out"), QStringLiteral("Release"));
    ASSERT_EQ(steps.size(), 1);
    EXPECT_EQ(steps.first().program, QStringLiteral("cpack"));
    EXPECT_EQ(steps.first().arguments,
              (QStringList{QStringLiteral("-G"), QStringLiteral("ZIP"),
                           QStringLiteral("-B"), QStringLiteral("/out"),
                           QStringLiteral("-C"), QStringLiteral("Release")}));
}
