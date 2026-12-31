// DefaultSettingsTests — the starter configuration written on first run.
//
// F7: the first-run kit used to point at "/bin/gmake" and friends on a host
// that had no such file, so Committing the starter config was enough to make
// every build fail. The invariant pinned here: every absolute path the starter
// files name exists on the machine that wrote them.

#include "LightCpp/App/DefaultSettings.hpp"

#include "LightCpp/Settings/SettingsJson.hpp"
#include "LightCpp/Settings/SettingsTypes.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using LightCpp::Settings::GlobalDefaults;
using LightCpp::Settings::Kit;
using LightCpp::Settings::Toolchain;

namespace {

QJsonArray readArray(const QString& dir, const QString& name)
{
    QFile file(QDir(dir).filePath(name));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).array();
}

void collect(const QString& path, QStringList* out)
{
    if (!path.isEmpty()) {
        out->append(path);
    }
}

}  // namespace

TEST(DefaultSettingsTest, EveryPathTheStarterPossiblyNamesExistsOnDisk)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto result =
        LightCpp::App::DefaultSettings::ensureDefaultConfigFiles(temp.path());
    ASSERT_FALSE(result.written.isEmpty());

    QStringList paths;
    for (const QJsonValue& value : readArray(temp.path(), QStringLiteral("toolchains.json"))) {
        Toolchain toolchain;
        LightCpp::Settings::fromJson(value.toObject(), toolchain);
        for (auto it = toolchain.compilers.cbegin();
             it != toolchain.compilers.constEnd(); ++it) {
            collect(it.value(), &paths);
        }
        collect(toolchain.clangd, &paths);
        collect(toolchain.clangFormat, &paths);
        for (auto it = toolchain.buildTools.cbegin();
             it != toolchain.buildTools.constEnd(); ++it) {
            collect(it.value(), &paths);
        }
    }
    for (const QJsonValue& value : readArray(temp.path(), QStringLiteral("kits.json"))) {
        Kit kit;
        LightCpp::Settings::fromJson(value.toObject(), kit);
        collect(kit.cCompiler, &paths);
        collect(kit.cppCompiler, &paths);
        collect(kit.debugger, &paths);
        collect(kit.clangd, &paths);
        collect(kit.clangFormat, &paths);
        collect(kit.gitPath, &paths);
        for (auto it = kit.buildTools.cbegin(); it != kit.buildTools.constEnd(); ++it) {
            collect(it.value(), &paths);
        }
    }
    {
        QFile file(QDir(temp.path()).filePath(QStringLiteral("defaults.json")));
        if (file.open(QIODevice::ReadOnly)) {
            GlobalDefaults defaults;
            LightCpp::Settings::fromJson(
                QJsonDocument::fromJson(file.readAll()).object(), defaults);
            collect(defaults.gitPath, &paths);
            collect(defaults.clangdPath, &paths);
            collect(defaults.clangFormatPath, &paths);
        }
    }

    ASSERT_FALSE(paths.isEmpty());
    for (const QString& path : paths) {
        // A starter file must never send the user to a tool this machine
        // does not have — that is what "/bin/gmake" was.
        EXPECT_FALSE(QFileInfo(path).isRelative()) << path.toStdString();
        EXPECT_TRUE(QFileInfo::exists(path))
            << path.toStdString() << " does not exist on this machine";
        EXPECT_TRUE(QFileInfo(path).isFile()) << path.toStdString();
    }
}

TEST(DefaultSettingsTest, TheStarterKitInheritsFromAMatchingToolchain)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto written =
        LightCpp::App::DefaultSettings::ensureDefaultConfigFiles(temp.path());
    ASSERT_FALSE(written.written.isEmpty());
    const QJsonArray kits = readArray(temp.path(), QStringLiteral("kits.json"));
    ASSERT_FALSE(kits.isEmpty());
    Kit kit;
    LightCpp::Settings::fromJson(kits.first().toObject(), kit);
    // The kit must not carry its own copy of tool paths that could go stale;
    // it inherits them from the toolchain document.
    EXPECT_TRUE(kit.inheritToolchain);
    EXPECT_FALSE(kit.toolchainId.isEmpty());
    EXPECT_TRUE(kit.cCompiler.isEmpty());
    EXPECT_TRUE(kit.buildTools.value(QStringLiteral("gnuMake")).isEmpty());

    const QJsonArray toolchains =
        readArray(temp.path(), QStringLiteral("toolchains.json"));
    ASSERT_FALSE(toolchains.isEmpty());
    Toolchain toolchain;
    LightCpp::Settings::fromJson(toolchains.first().toObject(), toolchain);
    EXPECT_EQ(toolchain.id, kit.toolchainId);
}
