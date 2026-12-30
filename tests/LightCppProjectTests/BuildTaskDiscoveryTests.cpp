// Task discovery, monorepo packages and the unified diagnostic parser.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "BuildTaskDiscovery.hpp"

namespace Build = LightCpp::Plugins::BuildSystems;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(BuildTaskDiscovery, NpmScriptsBecomeTasksWithTheRightManager)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("pnpm-lock.yaml")), "");
    writeFile(dir.filePath(QStringLiteral("package.json")),
              R"({"scripts":{"build":"vite build","test":"vitest"}})");
    const QList<Build::BuildTask> tasks = Build::discoverTasks(dir.path());
    ASSERT_EQ(tasks.size(), 2);
    EXPECT_EQ(tasks.first().system, QStringLiteral("pnpm"));
    EXPECT_EQ(tasks.first().arguments,
              (QStringList{QStringLiteral("run"), QStringLiteral("build")}));
}

TEST(BuildTaskDiscovery, MakeAndMesonTargetsAreListed)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("Makefile")),
              "all: app\n\tcc app.c\n\nclean:\n\trm -f app\n");
    writeFile(dir.filePath(QStringLiteral("meson.build")),
              "executable('app', 'main.cpp')\n");
    QStringList names;
    for (const Build::BuildTask& task : Build::discoverTasks(dir.path())) {
        names.append(task.name);
    }
    EXPECT_TRUE(names.contains(QStringLiteral("all")));
    EXPECT_TRUE(names.contains(QStringLiteral("clean")));
    EXPECT_TRUE(names.contains(QStringLiteral("app")));
}

TEST(BuildTaskDiscovery, WorkspaceGlobsResolveToDirectories)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("package.json")),
              R"({"workspaces":["packages/*"]})");
    QDir().mkpath(dir.filePath(QStringLiteral("packages/a")));
    QDir().mkpath(dir.filePath(QStringLiteral("packages/b")));
    const QStringList packages = Build::workspacePackages(dir.path());
    ASSERT_EQ(packages.size(), 2);
}

TEST(BuildTaskDiscovery, ParsesMixedDiagnostics)
{
    const QString output =
        "main.cpp:12:5: error: expected ';'\n"
        "main.cpp(20,3): warning C4100: unreferenced parameter\n"
        "src/app.ts(4,7): error TS2322: Type mismatch\n"
        "CMake Error at CMakeLists.txt:9 (target_link_libraries):\n"
        "[ERROR] /src/Main.java:[7,2] cannot find symbol\n";
    const QList<LightCpp::Plugin::PluginDiagnostic> diagnostics =
        Build::parseBuildDiagnostics(output);
    ASSERT_EQ(diagnostics.size(), 5);
    EXPECT_EQ(diagnostics.at(0).file, QStringLiteral("main.cpp"));
    EXPECT_EQ(diagnostics.at(0).line, 12);
    EXPECT_EQ(diagnostics.at(0).severity, 1);
    EXPECT_EQ(diagnostics.at(1).severity, 2);
    EXPECT_EQ(diagnostics.at(2).column, 7);
    EXPECT_EQ(diagnostics.at(3).file, QStringLiteral("CMakeLists.txt"));
    EXPECT_EQ(diagnostics.at(4).file, QStringLiteral("/src/Main.java"));
}
