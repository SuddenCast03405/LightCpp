// PluginDependencyLoadTests — 端到端验证"依赖没满足就不加载"。
//
// 用一个只存在于测试里的探针插件（声明 dependencies: ["rust"]）配一个真实的
// RustPlugin，走真正的 QPluginLoader 路径：
//   * 不禁用 rust  -> 两个都加载，且 rust 先于探针（依赖优先）
//   * 禁用 rust    -> 探针不加载，错误信息里点名 rust
// 这正是"关闭 C/C++ 之后依赖它的插件应当被关掉并说明原因"在运行时的行为。

#include "LightCpp/Plugin/PluginDependencyGraph.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"

#include <QLibrary>

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

namespace {

/// Copy every file matching `pattern` from `from` into `to`.
int copyMatching(const QDir& from, const QString& pattern, const QDir& to)
{
    int copied = 0;
    for (const QFileInfo& info :
         from.entryInfoList({pattern}, QDir::Files, QDir::Name)) {
        const QString target = to.filePath(info.fileName());
        if (QFile::copy(info.absoluteFilePath(), target)) {
            ++copied;
        }
    }
    return copied;
}

}  // namespace

TEST(PluginDependencyLoad, ADependentIsNotLoadedWhenItsDependencyIsDisabled)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QDir staging(temp.path());
    const QDir built(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR));
    ASSERT_EQ(copyMatching(built, QStringLiteral("*RustPlugin*"), staging), 1)
        << "RustPlugin was not built into " << LIGHTCPP_BUILT_PLUGIN_DIR;
    ASSERT_EQ(copyMatching(QDir(QStringLiteral(LIGHTCPP_PROBE_PLUGIN_DIR)),
                           QStringLiteral("*Plugin*"), staging),
              1)
        << "the dependency probe was not built";

    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        temp.path(), nullptr,
        {QStringLiteral("libRustPlugin.so")},  // rust disabled
        {QStringLiteral("build-core")});

    // Only the probe is left, and it must have been refused.
    for (const auto& loaded : manager.loaded()) {
        EXPECT_NE(loaded.id, QStringLiteral("dependency-probe"));
    }
    const QString joined = errors.join(QLatin1Char('\n'));
    // The loader names the file it refused; the reason names the id it wants.
    EXPECT_TRUE(joined.contains(QStringLiteral("DependencyProbe")))
        << joined.toStdString();
    EXPECT_TRUE(joined.contains(QStringLiteral("rust"))) << joined.toStdString();
    EXPECT_TRUE(joined.contains(QStringLiteral("disabled"))
                || joined.contains(QStringLiteral("missing")))
        << joined.toStdString();
}

TEST(PluginDependencyLoad, DependenciesAreLoadedFirst)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QDir staging(temp.path());
    const QDir built(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR));
    ASSERT_EQ(copyMatching(built, QStringLiteral("*RustPlugin*"), staging), 1);
    ASSERT_EQ(copyMatching(QDir(QStringLiteral(LIGHTCPP_PROBE_PLUGIN_DIR)),
                           QStringLiteral("*Plugin*"), staging),
              1);

    // RustProject now depends on the Rust *language* plugin, which is not
    // part of this staging directory — so the probe can never come up. Stage
    // the language plugin too: that is the real shape of the dependency chain
    // (lang-rust <- rust <- dependency-probe).
    ASSERT_EQ(copyMatching(built, QStringLiteral("*RustLanguagePlugin*"), staging), 1)
        << "RustLanguagePlugin was not built";

    LightCpp::Plugin::PluginManager manager;
    manager.loadSharedPlugins(temp.path(), nullptr, {},
                              {QStringLiteral("build-core")});

    ASSERT_EQ(manager.loaded().size(), 3);
    // Alphabetically the probe ("DependencyProbePlugin") would come first;
    // dependency-first ordering must put rust in front of it anyway, and the
    // language plugin in front of rust.
    EXPECT_EQ(manager.loaded().at(0).id, QStringLiteral("lang-rust"));
    EXPECT_EQ(manager.loaded().at(1).id, QStringLiteral("rust"));
    EXPECT_EQ(manager.loaded().at(2).id, QStringLiteral("dependency-probe"));
}

TEST(PluginDependencyLoad, CapabilitiesTravelWithThePlugin)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QDir staging(temp.path());
    QDir built(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR));
    ASSERT_EQ(copyMatching(built, QStringLiteral("*CppSupportPlugin*"), staging), 1)
        << "CppSupportPlugin was not built into " << LIGHTCPP_BUILT_PLUGIN_DIR;
    // cpp-support depends on lang-cpp (the CxxLanguagePlugin).
    ASSERT_EQ(copyMatching(built, QStringLiteral("*CxxLanguagePlugin*"), staging), 1)
        << "CxxLanguagePlugin was not built";

    LightCpp::Plugin::PluginManager manager;
    manager.loadSharedPlugins(temp.path(), nullptr, {},
                              {QStringLiteral("build-core")});
    ASSERT_EQ(manager.loaded().size(), 2);
    EXPECT_EQ(manager.loaded().first().id, QStringLiteral("lang-cpp"));
    EXPECT_EQ(manager.loaded().last().id, QStringLiteral("cpp-support"));
    // The language plugin brings its own capability pair; cpp-support brings
    // the ecosystem capability that used to be baked into the host.
    EXPECT_EQ(manager.loaded().first().capabilities,
              (QStringList{QStringLiteral("lang-c"), QStringLiteral("lang-cpp")}));
    EXPECT_EQ(manager.loaded().last().capabilities,
              QStringList{QStringLiteral("cpp-base")});

    // A plugin schema comes back with the id filled in by the host — the
    // folder its settings land in must not be chosen by the plugin.
    const auto schemas = manager.settingsSchemas();
    ASSERT_EQ(schemas.size(), 1);
    EXPECT_EQ(schemas.first().pluginId, QStringLiteral("cpp-support"));
    EXPECT_FALSE(schemas.first().isEmpty());
}

// ---------------------------------------------------------------------------
// 真实插件集里的"关闭 C/C++ 会发生什么"
//
// 上面两个用例用测试探针证明机制；下面两个用**实际发布的插件**证明关系：
// CppSupport 提供 cpp-base 能力，qt-cpp / wxwidgets 声明依赖它。
// ---------------------------------------------------------------------------

TEST(PluginDependencyLoad, DisablingCppSupportListsThePluginsThatNeedIt)
{
    const QDir dir(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR));
    LightCpp::Plugin::PluginDependencyGraph graph({QStringLiteral("build-core")});
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& info : entries) {
        if (!QLibrary::isLibrary(info.filePath())) {
            continue;
        }
        LightCpp::Plugin::PluginNode node;
        node.key = info.fileName();
        node.manifest = LightCpp::Plugin::readPluginManifest(info.filePath());
        node.available = true;
        graph.addNode(node);
    }

    QString cppKey;
    for (const QString& key : graph.keys()) {
        const auto* node = graph.node(key);
        if (node != nullptr
            && node->manifest.capabilities.contains(QStringLiteral("cpp-base"))) {
            cppKey = key;
        }
    }
    ASSERT_FALSE(cppKey.isEmpty()) << "no plugin declares the cpp-base capability";

    const QStringList dependents = graph.transitiveDependentsOfPlugin(cppKey);
    const QString joined = dependents.join(QLatin1Char(' '));
    EXPECT_TRUE(joined.contains(QStringLiteral("QtCpp"))) << joined.toStdString();
    EXPECT_TRUE(joined.contains(QStringLiteral("WxWidgets"))) << joined.toStdString();
}

TEST(PluginDependencyLoad, DisablingCppSupportStopsTheDependentBackends)
{
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), nullptr,
        {QStringLiteral("libCppSupportPlugin.so")},
        {QStringLiteral("build-core")});

    // Nothing may claim a Qt/C::B project any more: their dependency is gone.
    EXPECT_EQ(manager.backendFor(QStringLiteral("demo.pro")), nullptr);
    EXPECT_EQ(manager.backendFor(QStringLiteral("demo.cbp")), nullptr);
    // And the reason is spelled out, not swallowed.
    const QString joined = errors.join(QLatin1Char('\n'));
    EXPECT_TRUE(joined.contains(QStringLiteral("cpp-base"))) << joined.toStdString();
}

TEST(PluginDependencyLoad, ADisabledPluginContributesNoSettingsPage)
{
    // "设置项随插件关闭而消失" is not a UI decision: the host asks only the
    // loaded plugins for their schemas, so a disabled plugin's page cannot
    // reach the dialog at all. Its file stays in <config>/plugins/<id>/.
    LightCpp::Plugin::PluginManager disabled;
    disabled.loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), nullptr,
                               {QStringLiteral("libCppSupportPlugin.so")},
                               {QStringLiteral("build-core")});
    EXPECT_TRUE(disabled.settingsSchemas().isEmpty());

    // Two C/C++ pages now: cpp-support (capability + language settings) and
    // cpp-toolchain (compiler/ABI/standards/flags/clangd). Both vanish when
    // their own plugin is disabled — the assertion is per plugin id, not a
    // count, so adding a third page later does not silently weaken the test.
    LightCpp::Plugin::PluginManager enabled;
    enabled.loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), nullptr,
                              {}, {QStringLiteral("build-core")});
    const auto schemas = enabled.settingsSchemas();
    QStringList ids;
    for (const auto& schema : schemas) {
        ids.append(schema.pluginId);
    }
    EXPECT_TRUE(ids.contains(QStringLiteral("cpp-support"))) << ids.join(' ').toStdString();
    EXPECT_TRUE(ids.contains(QStringLiteral("cpp-toolchain")))
        << ids.join(' ').toStdString();

    // Disabling either one removes exactly that page.
    LightCpp::Plugin::PluginManager noToolchain;
    noToolchain.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), nullptr,
        {QStringLiteral("libCppToolchainPlugin.so")},
        {QStringLiteral("build-core")});
    QStringList toolchainIds;
    for (const auto& schema : noToolchain.settingsSchemas()) {
        toolchainIds.append(schema.pluginId);
    }
    EXPECT_TRUE(toolchainIds.contains(QStringLiteral("cpp-support")));
    EXPECT_FALSE(toolchainIds.contains(QStringLiteral("cpp-toolchain")));
}
