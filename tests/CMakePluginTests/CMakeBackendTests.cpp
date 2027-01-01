// CMakePluginTests — the CMake project backend, exercised through the real
// plugin DLL the build tree produces.
//
// CMake used to be the IDE's own special case, tested only indirectly through
// CMakeProjectTests (the argument-shape library). Now that the format goes
// through ProjectBackend like every other, the contract worth pinning is the
// plugin's: what it claims, what the summary says, and the exact command lines
// it asks the host to run. The library's own shapes are still covered by
// LightCppProjectTests; these cases prove the plugin wires them up right.
//
// No cmake binary is required: every assertion is about the command line, not
// about a build actually running.

#include "CMakeProjectPlugin.hpp"

#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginTypes.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

namespace {

class SilentServices final : public LightCpp::Plugin::IdeServices {
public:
    void log(const QString&) override {}
    [[nodiscard]] QString activeEditorPath() const override { return {}; }
    [[nodiscard]] QString editorText() const override { return {}; }
    void setEditorText(const QString&) override {}
    void insertAtCursor(const QString&) override {}
    void gotoLine(int) override {}
    [[nodiscard]] QStringList actionIds() const override { return {}; }
    [[nodiscard]] QString actionText(const QString&) const override { return {}; }
    void setActionText(const QString&, const QString&) override {}
    [[nodiscard]] QStringList menuIds() const override { return {}; }
    [[nodiscard]] QString menuTitle(const QString&) const override { return {}; }
    void setMenuTitle(const QString&, const QString&) override {}
    void registerCommand(const QString&, const QString&, const QString&,
                         const QString&, std::function<void()>) override
    {
    }
};

bool writeFile(const QString& path, const QByteArray& content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(content);
    return true;
}

/// A minimal CMake project on disk; returns its source directory.
QString makeProject(const QTemporaryDir& dir)
{
    writeFile(dir.filePath(QStringLiteral("CMakeLists.txt")),
              QByteArray("cmake_minimum_required(VERSION 3.20)\n"
                         "project(hello CXX)\n"
                         "add_executable(hello main.cpp)\n"));
    writeFile(dir.filePath(QStringLiteral("main.cpp")), QByteArray("int main(){return 0;}\n"));
    return dir.path();
}

LightCpp::Plugin::BuildRequest request(const QString& configuration)
{
    LightCpp::Plugin::BuildRequest r;
    r.configuration = configuration;
    return r;
}

}  // namespace

TEST(CMakeBackend, ClaimsCMakeListsWhateverItsCase)
{
    LightCpp::Plugin::CMakeProjectPlugin plugin;
    EXPECT_TRUE(plugin.canOpenProject(QStringLiteral("C:/p/CMakeLists.txt")));
    EXPECT_TRUE(plugin.canOpenProject(QStringLiteral("C:/p/cmakelists.TXT")));
    EXPECT_FALSE(plugin.canOpenProject(QStringLiteral("C:/p/main.cpp")));
    EXPECT_FALSE(plugin.canOpenProject(QStringLiteral("C:/p/build.ninja")));
}

TEST(CMakeBackend, OutranksEveryOtherFormat)
{
    // CMake's descriptor priority has to beat the plugin-backed formats, or a
    // folder holding a stray .dev would open as the .dev.
    LightCpp::Plugin::CMakeProjectPlugin plugin;
    EXPECT_GT(plugin.descriptorPriority(), 20);
}

TEST(CMakeBackend, OpenFillsTheSummary)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error))
        << error.toStdString();

    EXPECT_EQ(summary.formatName, QStringLiteral("CMake"));
    EXPECT_EQ(summary.projectDir, root);
    EXPECT_EQ(summary.name, QFileInfo(root).fileName());
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(QFileInfo(summary.filePath).fileName(), QStringLiteral("CMakeLists.txt"));
}

TEST(CMakeBackend, RefusesAPathThatIsNotThere)
{
    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    EXPECT_FALSE(plugin.openProject(QStringLiteral("/nonexistent/CMakeLists.txt"),
                                    &summary, &error));
    EXPECT_FALSE(error.isEmpty());
}

TEST(CMakeBackend, ConfigureStepNamesTheTreeAndTheBuildType)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    const QList<LightCpp::Plugin::BuildStep> steps =
        plugin.configureSteps(request(QStringLiteral("Release")));
    ASSERT_EQ(steps.size(), 1);
    const auto& step = steps.first();
    EXPECT_EQ(step.program, QStringLiteral("cmake"));
    EXPECT_EQ(step.workingDirectory, root);
    // -D values arrive as single arguments ("-DCMAKE_BUILD_TYPE=Release"), so
    // contains() is checked against the whole argument, not a substring.
    const QStringList& args = step.arguments;
    EXPECT_TRUE(args.contains(QStringLiteral("-S")));
    EXPECT_TRUE(args.contains(root));
    EXPECT_TRUE(args.contains(QStringLiteral("-DCMAKE_BUILD_TYPE=Release")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(args.contains(QStringLiteral("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")))
        << args.join(QLatin1Char(' ')).toStdString();
}

TEST(CMakeBackend, UsesTheResolvedCmakeAndNinjaPaths)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    LightCpp::Plugin::BuildRequest r = request(QStringLiteral("Debug"));
    r.cmake = QStringLiteral("C:/Visual Studio/CMake/bin/cmake.exe");
    r.ninja = QStringLiteral("C:/Visual Studio/CMake/Ninja/ninja.exe");
    const QList<LightCpp::Plugin::BuildStep> steps = plugin.configureSteps(r);
    ASSERT_EQ(steps.size(), 1);
    EXPECT_EQ(steps.first().program, r.cmake);
    EXPECT_TRUE(steps.first().arguments.contains(
        QStringLiteral("-DCMAKE_MAKE_PROGRAM=%1").arg(r.ninja)))
        << steps.first().arguments.join(QLatin1Char(' ')).toStdString();
}

TEST(CMakeBackend, AnUnconfiguredTreeIsConfiguredBeforeItIsBuilt)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    const QList<LightCpp::Plugin::BuildStep> steps =
        plugin.buildSteps(request(QStringLiteral("Debug")));
    ASSERT_EQ(steps.size(), 2);  // configure, then build
    EXPECT_TRUE(steps.at(0).arguments.contains(QStringLiteral("-S")));
    EXPECT_EQ(steps.at(1).arguments.value(0), QStringLiteral("--build"));
}

TEST(CMakeBackend, AConfiguredTreeIsBuiltInOneStep)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);
    // Configure has already run: the cache file is what the backend looks for.
    writeFile(QDir(QDir(root).filePath(QStringLiteral("build")))
                  .filePath(QStringLiteral("Debug/CMakeCache.txt")),
              QByteArray("CMAKE_PROJECT_NAME:STATIC=hello\n"));

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    const QList<LightCpp::Plugin::BuildStep> steps =
        plugin.buildSteps(request(QStringLiteral("Debug")));
    ASSERT_EQ(steps.size(), 1);
    EXPECT_EQ(steps.first().arguments.value(0), QStringLiteral("--build"));
}

TEST(CMakeBackend, KitBuildToolArgumentsAreForwardedAfterADoubleDash)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);
    writeFile(QDir(QDir(root).filePath(QStringLiteral("build")))
                  .filePath(QStringLiteral("Debug/CMakeCache.txt")),
              QByteArray("CMAKE_PROJECT_NAME:STATIC=hello\n"));

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    LightCpp::Plugin::BuildRequest r = request(QStringLiteral("Debug"));
    r.extraMakeArgs = {QStringLiteral("-j8")};
    const QList<LightCpp::Plugin::BuildStep> steps = plugin.buildSteps(r);
    ASSERT_EQ(steps.size(), 1);
    const QStringList& args = steps.first().arguments;
    const qsizetype dashDash = args.indexOf(QStringLiteral("--"));
    ASSERT_GE(dashDash, 0);
    EXPECT_EQ(args.mid(dashDash + 1), QStringList{QStringLiteral("-j8")});
}

TEST(CMakeBackend, LibraryProjectReportsProducesExecutableFalse)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("CMakeLists.txt")),
              QByteArray("cmake_minimum_required(VERSION 3.20)\n"
                         "project(mylib CXX)\n"
                         "add_library(mylib STATIC lib.cpp)\n"));
    writeFile(dir.filePath(QStringLiteral("lib.cpp")), QByteArray("int f(){return 1;}\n"));

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(dir.filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
}

TEST(CMakeBackend, ForwardsExtraCmakeAndNinjaArgsAndHonorsGenerator)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    LightCpp::Plugin::BuildRequest r = request(QStringLiteral("Debug"));
    r.cmakeGenerator = QStringLiteral("Unix Makefiles");
    r.make = QStringLiteral("/usr/bin/make");
    r.extraCmakeArgs = {QStringLiteral("-DFOO=BAR")};
    const auto cfgSteps = plugin.configureSteps(r);
    ASSERT_EQ(cfgSteps.size(), 1);
    EXPECT_TRUE(cfgSteps.first().arguments.contains(QStringLiteral("Unix Makefiles")));
    EXPECT_TRUE(cfgSteps.first().arguments.contains(QStringLiteral("-DFOO=BAR")));
    EXPECT_TRUE(cfgSteps.first().arguments.contains(
        QStringLiteral("-DCMAKE_MAKE_PROGRAM=/usr/bin/make")));

    // Existing cache generator wins over request.cmakeGenerator, and Ninja
    // receives extraNinjaArgs after "--".
    writeFile(QDir(QDir(root).filePath(QStringLiteral("build")))
                  .filePath(QStringLiteral("Debug/CMakeCache.txt")),
              QByteArray("CMAKE_GENERATOR:INTERNAL=Ninja\n"));
    r.extraNinjaArgs = {QStringLiteral("-k"), QStringLiteral("0")};
    const auto bldSteps = plugin.buildSteps(r);
    ASSERT_EQ(bldSteps.size(), 1);
    const QStringList& args = bldSteps.first().arguments;
    const qsizetype dashDash = args.indexOf(QStringLiteral("--"));
    ASSERT_GE(dashDash, 0);
    EXPECT_EQ(args.mid(dashDash + 1),
              (QStringList{QStringLiteral("-k"), QStringLiteral("0")}));
}

TEST(CMakeBackend, BuildPageOptionsReachConfigureAndParallelReachesTheBuild)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);

    writeFile(QDir(QDir(root).filePath(QStringLiteral("build")))
                  .filePath(QStringLiteral("Debug/CMakeCache.txt")),
              QByteArray("CMAKE_PROJECT_NAME:STATIC=hello\n"));

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    LightCpp::Plugin::BuildRequest r = request(QStringLiteral("Debug"));
    r.configureArgs = {QStringLiteral("-DCMAKE_TOOLCHAIN_FILE=/tmp/tc.cmake"),
                       QStringLiteral("-DCMAKE_CXX_FLAGS=-DFOO=1")};
    r.parallelJobs = 6;
    const auto cfgSteps = plugin.configureSteps(r);
    ASSERT_EQ(cfgSteps.size(), 1);
    EXPECT_TRUE(cfgSteps.first().arguments.contains(
        QStringLiteral("-DCMAKE_TOOLCHAIN_FILE=/tmp/tc.cmake")))
        << cfgSteps.first().arguments.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(cfgSteps.first().arguments.contains(
        QStringLiteral("-DCMAKE_CXX_FLAGS=-DFOO=1")));

    const auto bldSteps = plugin.buildSteps(r);
    ASSERT_EQ(bldSteps.size(), 1);
    const QStringList& args = bldSteps.first().arguments;
    const qsizetype parallel = args.indexOf(QStringLiteral("--parallel"));
    ASSERT_GE(parallel, 0) << args.join(QLatin1Char(' ')).toStdString();
    ASSERT_LT(parallel + 1, args.size());
    EXPECT_EQ(args.at(parallel + 1), QStringLiteral("6"));
    // --parallel is a `cmake --build` option: it must not end up behind "--",
    // where the generator would read it as its own argument.
    const qsizetype dashDash = args.indexOf(QStringLiteral("--"));
    EXPECT_TRUE(dashDash < 0 || parallel < dashDash);

    // A request that asks for nothing adds nothing.
    LightCpp::Plugin::BuildRequest plain = request(QStringLiteral("Debug"));
    const auto plainSteps = plugin.buildSteps(plain);
    ASSERT_EQ(plainSteps.size(), 1);
    EXPECT_FALSE(plainSteps.first().arguments.contains(QStringLiteral("--parallel")));
}

TEST(CMakeBackend, OutputPathIsReadFromTheBuildTree)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);
    const QString tree = QDir(QDir(root).filePath(QStringLiteral("build")))
                             .filePath(QStringLiteral("Release"));
    writeFile(QDir(tree).filePath(QStringLiteral("CMakeCache.txt")),
              QByteArray("CMAKE_PROJECT_NAME:STATIC=hello\n"));
#ifdef Q_OS_WIN
    const QString exe = QDir(tree).filePath(QStringLiteral("hello.exe"));
#else
    const QString exe = QDir(tree).filePath(QStringLiteral("hello"));
#endif
    writeFile(exe, QByteArray("binary"));
    QFile::setPermissions(exe, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    EXPECT_EQ(plugin.outputPath(QStringLiteral("Release")), exe);
    // The other configuration has nothing built, so it names nothing — the
    // host then keeps the snapshot it already has.
    EXPECT_TRUE(plugin.outputPath(QStringLiteral("Debug")).isEmpty());
}

TEST(CMakeBackend, CleanInstallAndDeployFollowTheTreeCapabilities)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);
    const QString tree = QDir(QDir(root).filePath(QStringLiteral("build")))
                             .filePath(QStringLiteral("Debug"));

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    // Before configure there is nothing to clean, install or package.
    EXPECT_TRUE(plugin.cleanSteps(request(QStringLiteral("Debug"))).isEmpty());
    EXPECT_TRUE(plugin.installSteps(request(QStringLiteral("Debug"))).isEmpty());
    EXPECT_TRUE(plugin.deploySteps(request(QStringLiteral("Debug"))).isEmpty());

    writeFile(QDir(tree).filePath(QStringLiteral("CMakeCache.txt")),
              QByteArray("CMAKE_PROJECT_NAME:STATIC=hello\n"));

    const auto clean = plugin.cleanSteps(request(QStringLiteral("Debug")));
    ASSERT_EQ(clean.size(), 1);
    EXPECT_EQ(clean.first().program, QStringLiteral("cmake"));
    EXPECT_EQ(clean.first().workingDirectory, root);
    EXPECT_TRUE(clean.first().arguments.contains(QStringLiteral("--build")));
    EXPECT_TRUE(clean.first().arguments.contains(tree));
    EXPECT_TRUE(clean.first().arguments.contains(QStringLiteral("clean")));

    const auto install = plugin.installSteps(request(QStringLiteral("Debug")));
    ASSERT_EQ(install.size(), 1);
    EXPECT_EQ(install.first().program, QStringLiteral("cmake"));
    EXPECT_TRUE(install.first().arguments.contains(QStringLiteral("--install")));
    EXPECT_TRUE(install.first().arguments.contains(tree));
    EXPECT_TRUE(install.first().arguments.contains(QStringLiteral("Debug")));

    // No CPackConfig.cmake in the tree: Deploy is not offered.
    EXPECT_TRUE(plugin.deploySteps(request(QStringLiteral("Debug"))).isEmpty());
    writeFile(QDir(tree).filePath(QStringLiteral("CPackConfig.cmake")),
              QByteArray("set(CPACK_PACKAGE_NAME hello)\n"));
    const auto deploy = plugin.deploySteps(request(QStringLiteral("Debug")));
    ASSERT_EQ(deploy.size(), 1);
    EXPECT_EQ(deploy.first().program, QStringLiteral("cpack"));
    EXPECT_TRUE(deploy.first().arguments.contains(
        QDir(tree).filePath(QStringLiteral("CPackConfig.cmake"))));
}

TEST(CMakeBackend, BuildTargetIsPassedAndUnsafeNamesAreIgnored)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString root = makeProject(dir);
    writeFile(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
              QByteArray("cmake_minimum_required(VERSION 3.20)\n"
                         "project(hello CXX)\n"
                         "add_executable(hello main.cpp)\n"
                         "add_executable(tool tool.cpp)\n"));
    const QString tree = QDir(QDir(root).filePath(QStringLiteral("build")))
                             .filePath(QStringLiteral("Debug"));
    writeFile(QDir(tree).filePath(QStringLiteral("CMakeCache.txt")),
              QByteArray("CMAKE_PROJECT_NAME:STATIC=hello\n"));

    LightCpp::Plugin::CMakeProjectPlugin plugin;
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(plugin.openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                   &summary, &error));

    EXPECT_EQ(plugin.buildTargets(),
              (QStringList{QStringLiteral("hello"), QStringLiteral("tool")}));

    LightCpp::Plugin::BuildRequest r = request(QStringLiteral("Debug"));
    r.target = QStringLiteral("tool");
    const auto steps = plugin.buildSteps(r);
    ASSERT_EQ(steps.size(), 1);
    const QStringList& args = steps.first().arguments;
    const qsizetype targetIndex = args.indexOf(QStringLiteral("--target"));
    ASSERT_GE(targetIndex, 0) << args.join(QLatin1Char(' ')).toStdString();
    ASSERT_LT(targetIndex + 1, args.size());
    EXPECT_EQ(args.at(targetIndex + 1), QStringLiteral("tool"));

    // An option-like target must never reach the command line.
    r.target = QStringLiteral("--config");
    const auto unsafe = plugin.buildSteps(r);
    ASSERT_EQ(unsafe.size(), 1);
    EXPECT_FALSE(unsafe.first().arguments.contains(QStringLiteral("--target")));
}

TEST(CMakeBackend, LoadsThroughThePluginManagerLikeEveryOtherBackend)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();

    auto* backend = manager.backendFor(QStringLiteral("C:/p/CMakeLists.txt"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the CMake plugin was not built";
    }
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/CMakeLists.txt")));
    EXPECT_FALSE(backend->projectFilter().isEmpty());
}
