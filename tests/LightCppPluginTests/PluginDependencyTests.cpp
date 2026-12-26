// PluginDependencyTests — 依赖图与清单解析。
//
// 这些是"禁用 X 之前先问谁依赖它"的全部判断逻辑，刻意做成纯数据：
// 不加载插件、不需要 GUI，因此可以在任何机器上跑，也能覆盖真实插件集里
// 不存在的形状（环、菱形、核心内置依赖）。

#include "LightCpp/Plugin/PluginDependencyGraph.hpp"
#include "LightCpp/Plugin/PluginManifest.hpp"

#include <gtest/gtest.h>

#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

using LightCpp::Plugin::PluginDependencyGraph;
using LightCpp::Plugin::PluginManifest;
using LightCpp::Plugin::PluginNode;

namespace {

PluginNode node(const QString& key, const QString& id,
                const QStringList& dependencies, bool available = true)
{
    PluginNode n;
    n.key = key;
    n.manifest.id = id;
    n.manifest.declaredId = true;
    n.manifest.dependencies = dependencies;
    n.available = available;
    return n;
}

}  // namespace

TEST(PluginManifest, ReadsIdDependenciesAndCapabilities)
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), QStringLiteral("cpp-support"));
    object.insert(QStringLiteral("name"), QStringLiteral("CppSupport"));
    object.insert(QStringLiteral("version"), QStringLiteral("1.0.0"));
    object.insert(QStringLiteral("dependencies"),
                  QJsonArray{QStringLiteral("cpp-base")});
    object.insert(QStringLiteral("capabilities"),
                  QJsonArray{QStringLiteral("cpp-base")});

    const PluginManifest manifest =
        LightCpp::Plugin::manifestFromMetadata(object);
    EXPECT_EQ(manifest.id, QStringLiteral("cpp-support"));
    ASSERT_TRUE(manifest.declaredId);
    ASSERT_EQ(manifest.dependencies.size(), 1);
    EXPECT_EQ(manifest.dependencies.first(), QStringLiteral("cpp-base"));
    ASSERT_EQ(manifest.capabilities.size(), 1);
    EXPECT_EQ(manifest.capabilities.first(), QStringLiteral("cpp-base"));
}

TEST(PluginManifest, AcceptsTheCommaShorthand)
{
    QJsonObject object;
    object.insert(QStringLiteral("dependencies"),
                  QStringLiteral("cpp-base, build-core"));
    const PluginManifest manifest =
        LightCpp::Plugin::manifestFromMetadata(object);
    EXPECT_EQ(manifest.dependencies,
              (QStringList{QStringLiteral("cpp-base"),
                           QStringLiteral("build-core")}));
}

TEST(PluginManifest, ReadsPermissionsAndFlagsDangerousOnes)
{
    QJsonObject object;
    object.insert(QStringLiteral("permissions"),
                  QJsonArray{QStringLiteral("filesystem.read"),
                             QStringLiteral("process.execute"),
                             QStringLiteral("network")});
    const PluginManifest manifest =
        LightCpp::Plugin::manifestFromMetadata(object);
    EXPECT_EQ(manifest.permissions,
              (QStringList{QStringLiteral("filesystem.read"),
                           QStringLiteral("process.execute"),
                           QStringLiteral("network")}));
    EXPECT_TRUE(LightCpp::Plugin::manifestHasPermission(
        manifest, QStringLiteral("PROCESS.EXECUTE")));
    EXPECT_FALSE(LightCpp::Plugin::manifestHasPermission(
        manifest, QStringLiteral("filesystem.write")));

    // Only the two capabilities that escape the IDE's own document model are
    // dangerous; network is listed but does not trigger the install warning.
    const QStringList dangerous =
        LightCpp::Plugin::dangerousPluginPermissions(manifest.permissions);
    EXPECT_EQ(dangerous, (QStringList{QStringLiteral("filesystem.read"),
                                      QStringLiteral("process.execute")}));
    EXPECT_TRUE(LightCpp::Plugin::pluginPermissionIsDangerous(
        QStringLiteral("filesystem.write")));
    EXPECT_FALSE(LightCpp::Plugin::pluginPermissionIsDangerous(
        QStringLiteral("network")));
    EXPECT_FALSE(LightCpp::Plugin::pluginPermissionTitle(
                     QStringLiteral("process.execute"))
                     .isEmpty());
}

TEST(PluginManifest, ReadsPermissionsFromALuaHeader)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("judge.lua"));
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
    file.write("-- lightcpp.id: judge\n"
               "-- lightcpp.permissions: filesystem.read, process.execute\n"
               "plugin = { name = \"judge\" }\n");
    file.close();

    const PluginManifest manifest =
        LightCpp::Plugin::readPluginManifest(path);
    EXPECT_EQ(manifest.id, QStringLiteral("judge"));
    EXPECT_EQ(manifest.permissions,
              (QStringList{QStringLiteral("filesystem.read"),
                           QStringLiteral("process.execute")}));
    EXPECT_EQ(LightCpp::Plugin::dangerousPluginPermissions(
                  manifest.permissions)
                  .size(),
              2);
}

TEST(PluginManifest, FallsBackToAReadableIdFromTheFileName)
{
    EXPECT_EQ(LightCpp::Plugin::fallbackPluginId(QStringLiteral("RustPlugin.so")),
              QStringLiteral("rust"));
    EXPECT_EQ(LightCpp::Plugin::fallbackPluginId(QStringLiteral("libQtCppPlugin.so")),
              QStringLiteral("qt-cpp"));
    EXPECT_EQ(LightCpp::Plugin::fallbackPluginId(QStringLiteral("zh-cn.lua")),
              QStringLiteral("zh-cn"));
}

TEST(PluginDependencyGraph, DirectAndTransitiveDependents)
{
    PluginDependencyGraph graph({QStringLiteral("build-core")});
    graph.addNode(node(QStringLiteral("cpp.so"), QStringLiteral("cpp-base"), {}));
    graph.addNode(node(QStringLiteral("qt.so"), QStringLiteral("qt-cpp"),
                       {QStringLiteral("cpp-base")}));
    graph.addNode(node(QStringLiteral("qtpack.so"), QStringLiteral("qt-pack"),
                       {QStringLiteral("qt-cpp")}));

    EXPECT_EQ(graph.directDependents(QStringLiteral("cpp-base")),
              QStringList{QStringLiteral("qt.so")});
    EXPECT_EQ(graph.transitiveDependents(QStringLiteral("cpp-base")),
              (QStringList{QStringLiteral("qt.so"),
                           QStringLiteral("qtpack.so")}));
    // The plugin itself is never its own dependent, even transitively.
    EXPECT_TRUE(graph.transitiveDependents(QStringLiteral("qt-pack")).isEmpty());
}

TEST(PluginDependencyGraph, DisabledPluginsDoNotBreakTheirDependentsTwice)
{
    PluginDependencyGraph graph;
    graph.addNode(node(QStringLiteral("a.so"), QStringLiteral("a"), {}));
    graph.addNode(node(QStringLiteral("b.so"), QStringLiteral("b"),
                       {QStringLiteral("a")}, /*available=*/false));

    // b is already off; disabling a should not report b again.
    EXPECT_TRUE(graph.directDependents(QStringLiteral("a")).isEmpty());
}

TEST(PluginDependencyGraph, CyclesTerminate)
{
    PluginDependencyGraph graph;
    graph.addNode(node(QStringLiteral("a.so"), QStringLiteral("a"),
                       {QStringLiteral("b")}));
    graph.addNode(node(QStringLiteral("b.so"), QStringLiteral("b"),
                       {QStringLiteral("a")}));

    const QStringList dependents = graph.transitiveDependents(QStringLiteral("a"));
    EXPECT_EQ(dependents, QStringList{QStringLiteral("b.so")});
}

TEST(PluginDependencyGraph, CoreProvidedDependenciesAreSatisfied)
{
    PluginDependencyGraph graph({QStringLiteral("build-core")});
    graph.addNode(node(QStringLiteral("cmake.so"), QStringLiteral("cmake"),
                       {QStringLiteral("build-core")}));
    EXPECT_TRUE(graph.missingDependencies(QStringLiteral("cmake.so")).isEmpty());
}

TEST(PluginDependencyGraph, ACDisabledDependencyIsMissing)
{
    PluginDependencyGraph graph;
    graph.addNode(node(QStringLiteral("cpp.so"), QStringLiteral("cpp-base"), {},
                       /*available=*/false));
    graph.addNode(node(QStringLiteral("qt.so"), QStringLiteral("qt-cpp"),
                       {QStringLiteral("cpp-base")}));

    EXPECT_EQ(graph.missingDependencies(QStringLiteral("qt.so")),
              QStringList{QStringLiteral("cpp-base")});
    EXPECT_TRUE(graph.hardDependsOn(QStringLiteral("qt.so"),
                                    QStringLiteral("cpp-base")));
    EXPECT_FALSE(graph.hardDependsOn(QStringLiteral("qt.so"),
                                     QStringLiteral("build-core")));
}

TEST(PluginDependencyGraph, AnIdNothingProvidesIsMissing)
{
    PluginDependencyGraph graph;
    graph.addNode(node(QStringLiteral("a.so"), QStringLiteral("a"),
                       {QStringLiteral("nowhere")}));
    EXPECT_EQ(graph.missingDependencies(QStringLiteral("a.so")),
              QStringList{QStringLiteral("nowhere")});
}

TEST(PluginDependencyGraph, LoadOrderPutsDependenciesFirst)
{
    PluginDependencyGraph graph({QStringLiteral("build-core")});
    graph.addNode(node(QStringLiteral("a-probe.so"), QStringLiteral("probe"),
                       {QStringLiteral("rust")}));
    graph.addNode(node(QStringLiteral("b-rust.so"), QStringLiteral("rust"),
                       {QStringLiteral("build-core")}));
    graph.addNode(node(QStringLiteral("c-lang.so"), QStringLiteral("lang-rust"),
                       {}));
    graph.addNode(node(QStringLiteral("d-extra.so"), QStringLiteral("extra"),
                       {QStringLiteral("lang-rust")}));

    const QStringList order = graph.loadOrder();
    ASSERT_EQ(order.size(), 4);
    EXPECT_LT(order.indexOf(QStringLiteral("c-lang.so")),
              order.indexOf(QStringLiteral("d-extra.so")));
    EXPECT_LT(order.indexOf(QStringLiteral("b-rust.so")),
              order.indexOf(QStringLiteral("a-probe.so")));
    // Independent ready nodes keep insertion order.
    EXPECT_EQ(order.indexOf(QStringLiteral("b-rust.so")),
              order.indexOf(QStringLiteral("c-lang.so")) - 1);
}

TEST(PluginDependencyGraph, LoadOrderLeavesOutBrokenNodesAndCycles)
{
    PluginDependencyGraph graph;
    graph.addNode(node(QStringLiteral("ok.so"), QStringLiteral("ok"), {}));
    graph.addNode(node(QStringLiteral("disabled.so"), QStringLiteral("disabled"),
                       {}, /*available=*/false));
    graph.addNode(node(QStringLiteral("needs-disabled.so"),
                       QStringLiteral("needs-disabled"),
                       {QStringLiteral("disabled")}));
    graph.addNode(node(QStringLiteral("cycle-a.so"), QStringLiteral("cycle-a"),
                       {QStringLiteral("cycle-b")}));
    graph.addNode(node(QStringLiteral("cycle-b.so"), QStringLiteral("cycle-b"),
                       {QStringLiteral("cycle-a")}));

    EXPECT_EQ(graph.loadOrder(), QStringList{QStringLiteral("ok.so")});
}
