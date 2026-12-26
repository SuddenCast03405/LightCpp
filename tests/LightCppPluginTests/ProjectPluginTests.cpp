// ProjectPluginTests — the first-party language/framework project backends
// (Go, Rust, Python, Zig, Qt/qmake, wxWidgets/Code::Blocks) and the MSVC
// backend's solution support, exercised through the real plugin DLLs the
// build tree produces. Loading them through QPluginLoader (via PluginManager)
// is the contract that matters: the IDE only ever sees
// LightCpp::Plugin::ProjectBackend.
//
// The assertions stick to what does not depend on the host's installed
// toolchains: what opens the descriptor, the summary the IDE shows, the
// output path Run Project uses per configuration, and the shape of the build
// steps when the tool happens to be present. A machine without go/cargo/zig/
// qmake/codeblocks must still pass — buildSteps() answers an empty list
// there, which is the deliberate "declined, reason logged" contract.

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginTypes.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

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

QString hostExeSuffix()
{
#ifdef Q_OS_WIN
    return QStringLiteral(".exe");
#else
    return {};
#endif
}

bool writeFile(const QString& path, const QString& content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    file.write(content.toUtf8());
    return file.flush();
}

/// The backend that claims `descriptor`, or nullptr when the corresponding
/// plugin was not built (the Windows-only ones on POSIX builds). Each test
/// turns that into a GTEST_SKIP with the reason.
LightCpp::Plugin::ProjectBackend* backendFor(
    LightCpp::Plugin::PluginManager& manager, const QString& descriptor)
{
    return manager.backendFor(descriptor);
}

LightCpp::Plugin::BuildRequest makeRequest(const QString& configuration)
{
    LightCpp::Plugin::BuildRequest request;
    request.configuration = configuration;
    return request;
}

bool toolOnPath(const QString& name)
{
    if (!QStandardPaths::findExecutable(name).isEmpty()) {
        return true;
    }
#ifdef Q_OS_WIN
    // The plugins retry a bare name with .exe (QStandardPaths does not always
    // apply PATHEXT itself); mirror that so "no tool" is diagnosed the same
    // way the backend does it.
    if (!name.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive)
        && !QStandardPaths::findExecutable(name + QStringLiteral(".exe"))
                .isEmpty()) {
        return true;
    }
#endif
    return false;
}

bool anyToolInstalled(std::initializer_list<QString> names)
{
    for (const QString& name : names) {
        if (toolOnPath(name)) {
            return true;
        }
    }
    return false;
}

}  // namespace

// ---------------------------------------------------------------------------
// Go
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, GoModuleOpensWithItsMainPackage)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("go.mod"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Go plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/go.mod")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/main.go")));
    EXPECT_TRUE(backend->projectFilter().contains(QStringLiteral("go.mod")));

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("go.mod")),
                          QStringLiteral("module example.com/hello\n\ngo 1.21\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.go")),
                          QStringLiteral("package main\n\nfunc main() {}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("go.mod")),
                                     &summary, &error))
        << error.toStdString();

    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_EQ(summary.formatName, QStringLiteral("Go"));
    EXPECT_EQ(summary.projectDir, dir.path());
    EXPECT_EQ(summary.unitCount, 1);
    EXPECT_EQ(summary.buildUnitCount, 1);
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(summary.outputPath,
              dir.filePath(QStringLiteral("hello") + hostExeSuffix()));
    EXPECT_TRUE(summary.runProgram.isEmpty());  // the binary itself runs

    // Go has no Debug/Release output layout: both configurations name the
    // same file.
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")),
              summary.outputPath);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              summary.outputPath);

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_FALSE(steps.first().program.isEmpty());
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("build")));
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("-o")));
        EXPECT_TRUE(steps.first().arguments.contains(summary.outputPath));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    } else {
        EXPECT_FALSE(anyToolInstalled({QStringLiteral("go")}));
    }
    EXPECT_TRUE(backend->configureSteps(makeRequest(QStringLiteral("Debug")))
                    .isEmpty());
}

TEST(ProjectPlugins, GoModuleWithoutMainIsALibrary)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("go.mod"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Go plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("go.mod")),
                          QStringLiteral("module example.com/lib\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("lib.go")),
                          QStringLiteral("package lib\n\nfunc Answer() int { return 42 }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("go.mod")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("./...")));
    }
}

// ---------------------------------------------------------------------------
// Rust
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, CargoBinaryOpensWithProfileSpecificOutput)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("Cargo.toml"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Rust plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/Cargo.toml")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/main.rs")));

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("Cargo.toml")),
                          QStringLiteral("[package]\nname = \"hello\"\n"
                                         "version = \"0.1.0\"\nedition = \"2021\"\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/main.rs")),
                          QStringLiteral("fn main() {}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("Cargo.toml")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Rust")));
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(summary.outputPath,
              dir.filePath(QStringLiteral("target/debug/hello") + hostExeSuffix()));

    // The backend answers per configuration: the Release binary lives in
    // target/release, so Run Project picks it after a Release build instead
    // of the stale debug one.
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              dir.filePath(QStringLiteral("target/release/hello")
                           + hostExeSuffix()));

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Release")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("build")));
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("--release")));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    } else {
        EXPECT_FALSE(anyToolInstalled({QStringLiteral("cargo")}));
    }

    // A [[bin]] name overrides what the package would have produced.
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("Cargo.toml")),
                          QStringLiteral("[package]\nname = \"hello\"\n"
                                         "version = \"0.1.0\"\n\n"
                                         "[[bin]]\nname = \"tool\"\n"
                                         "path = \"src/main.rs\"\n")));
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("Cargo.toml")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")),
              dir.filePath(QStringLiteral("target/debug/tool") + hostExeSuffix()));
}

TEST(ProjectPlugins, CargoLibraryHasNothingToRun)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("Cargo.toml"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Rust plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("Cargo.toml")),
                          QStringLiteral("[package]\nname = \"hello\"\n"
                                         "version = \"0.1.0\"\n\n[lib]\n"
                                         "path = \"src/lib.rs\"\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/lib.rs")),
                          QStringLiteral("pub fn answer() -> i32 { 42 }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("Cargo.toml")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
}

TEST(ProjectPlugins, GoWorkspaceOpens)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("go.work"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Go plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("go.work")),
                          QStringLiteral("go 1.22\n\nuse ./app\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("app/go.mod")),
                          QStringLiteral("module example.com/app\n\ngo 1.22\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("app/main.go")),
                          QStringLiteral("package main\n\nfunc main() {}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("go.work")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.formatName, QStringLiteral("Go"));
    EXPECT_EQ(QFileInfo(summary.projectDir).absoluteFilePath(),
              QFileInfo(dir.path()).absoluteFilePath());
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_GE(summary.unitCount, 1);
}

// ---------------------------------------------------------------------------
// Python
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, PythonProjectRunsItsEntryScript)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("pyproject.toml"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Python plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/pyproject.toml")));
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/setup.py")));
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/requirements.txt")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/main.py")));

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("pyproject.toml")),
                          QStringLiteral("[project]\nname = \"hello\"\n"
                                         "version = \"0.1.0\"\n"
                                         "requires-python = \">=3.9\"\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.py")),
                          QStringLiteral("print('hello')\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("pyproject.toml")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Python")));
    EXPECT_EQ(summary.outputPath, dir.filePath(QStringLiteral("main.py")));

    // An interpreted project has no binary: Run Project starts the
    // interpreter with the entry script, and is unavailable when either the
    // interpreter or the script is missing. What the backend reports is the
    // truth here; the PATH probe only cross-checks it.
    const bool hasInterpreter = !summary.runProgram.isEmpty();
    EXPECT_EQ(summary.producesExecutable, hasInterpreter);
    EXPECT_EQ(summary.producesExecutable,
              anyToolInstalled({QStringLiteral("python"),
                                QStringLiteral("python3"),
                                QStringLiteral("py")}));
    if (hasInterpreter) {
        EXPECT_FALSE(summary.runProgram.isEmpty());
        ASSERT_EQ(summary.runArguments.size(), 1);
        EXPECT_EQ(summary.runArguments.first(),
                  dir.filePath(QStringLiteral("main.py")));
    } else {
        EXPECT_TRUE(summary.runProgram.isEmpty());
        EXPECT_TRUE(summary.runArguments.isEmpty());
    }
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")),
              dir.filePath(QStringLiteral("main.py")));

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (hasInterpreter) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().arguments.contains(
            QStringLiteral("compileall")));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    } else {
        EXPECT_TRUE(steps.isEmpty());
    }
    EXPECT_TRUE(backend->configureSteps(makeRequest(QStringLiteral("Debug")))
                    .isEmpty());
}

TEST(ProjectPlugins, PythonProjectWithoutAnEntryPointCannotRun)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("pyproject.toml"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Python plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("pyproject.toml")),
                          QStringLiteral("[project]\nname = \"hello\"\n")));
    // A module that is not one of the entry-point names the backend knows.
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("hello/module.py")),
                          QStringLiteral("VALUE = 1\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("pyproject.toml")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
    EXPECT_TRUE(summary.runProgram.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
}

// ---------------------------------------------------------------------------
// Zig
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, ZigExecutableOpensWithItsArtifactName)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("build.zig"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Zig plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("build.zig")),
        QStringLiteral("const std = @import(\"std\");\n\n"
                       "pub fn build(b: *std.Build) void {\n"
                       "    const target = b.standardTargetOptions(.{});\n"
                       "    const optimize = b.standardOptimizeOption(.{});\n"
                       "    const exe = b.addExecutable(.{\n"
                       "        .name = \"hello\",\n"
                       "        .root_source_file = b.path(\"src/main.zig\"),\n"
                       "        .target = target,\n"
                       "        .optimize = optimize,\n"
                       "    });\n"
                       "    b.installArtifact(exe);\n"
                       "}\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/main.zig")),
                          QStringLiteral("pub fn main() void {}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("build.zig")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Zig")));
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(summary.outputPath,
              QDir(dir.path()).filePath(QStringLiteral("zig-out/bin/hello")
                                        + hostExeSuffix()));
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              summary.outputPath);  // zig-out/bin is shared by optimize modes

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Release")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("build")));
        EXPECT_TRUE(steps.first().arguments.contains(
            QStringLiteral("-Doptimize=ReleaseFast")));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    } else {
        EXPECT_FALSE(anyToolInstalled({QStringLiteral("zig")}));
    }
}

TEST(ProjectPlugins, ZigLibraryIsNotRunnable)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("build.zig"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Zig plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("build.zig")),
        QStringLiteral("pub fn build(b: *std.Build) void {\n"
                       "    const lib = b.addStaticLibrary(.{ .name = \"hello\" });\n"
                       "    b.installArtifact(lib);\n"
                       "}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("build.zig")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
}

TEST(ProjectPlugins, ZigPackageManifestFindsBuildScript)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("build.zig.zon"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Zig plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("build.zig.zon")),
        QStringLiteral(".{ .name = .hello, .version = \"0.0.0\", .paths = .{\"\"} }\n")));
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("build.zig")),
        QStringLiteral("const std = @import(\"std\");\n\n"
                       "pub fn build(b: *std.Build) void {\n"
                       "    const exe = b.addExecutable(.{ .name = \"hello\" });\n"
                       "    b.installArtifact(exe);\n"
                       "}\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/main.zig")),
                          QStringLiteral("pub fn main() void {}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(
        dir.filePath(QStringLiteral("build.zig.zon")), &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Zig")));
    EXPECT_TRUE(summary.producesExecutable);
}

TEST(ProjectPlugins, PythonSetupCfgAndLockfilesOpen)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("setup.cfg"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Python plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("setup.cfg")),
                          QStringLiteral("[metadata]\nname = demo\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("app.py")),
                          QStringLiteral("print('hello')\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("setup.cfg")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("demo"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Python")));

    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("poetry.lock")),
                          QStringLiteral("package = []\n")));
    auto* lockBackend = backendFor(manager, QStringLiteral("poetry.lock"));
    ASSERT_NE(lockBackend, nullptr);
    ASSERT_TRUE(lockBackend->openProject(
        dir.filePath(QStringLiteral("poetry.lock")), &summary, &error))
        << error.toStdString();
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Python")));
}

// ---------------------------------------------------------------------------
// Qt for C++ (qmake .pro)
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, QtProUsesPerConfigurationShadowBuilds)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("app.pro"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Qt plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/app.pro")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/app.cpp")));

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("app.pro")),
                          QStringLiteral("QT += core gui\n"
                                         "TEMPLATE = app\n"
                                         "TARGET = hello\n"
                                         "SOURCES += main.cpp\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main() { return 0; }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("app.pro")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Qt")));
    EXPECT_TRUE(summary.producesExecutable);

    // Windows qmake puts a single-config build under build/<cfg>/<cfg>/, other
    // platforms keep it directly in build/<cfg>/.
    const QString debugDir = QDir(dir.path()).filePath(QStringLiteral("build/debug"));
    const QString releaseDir =
        QDir(dir.path()).filePath(QStringLiteral("build/release"));
#ifdef Q_OS_WIN
    const QString debugOutput =
        QDir(debugDir).filePath(QStringLiteral("debug/hello") + hostExeSuffix());
    const QString releaseOutput =
        QDir(releaseDir).filePath(QStringLiteral("release/hello")
                                  + hostExeSuffix());
#else
    const QString debugOutput =
        QDir(debugDir).filePath(QStringLiteral("hello") + hostExeSuffix());
    const QString releaseOutput =
        QDir(releaseDir).filePath(QStringLiteral("hello") + hostExeSuffix());
#endif
    EXPECT_EQ(summary.outputPath, debugOutput);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")), debugOutput);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")), releaseOutput);

    // Configure and build both regenerate the makefile in the shadow
    // directory; the exact number of steps depends on the host tools.
    const QList<LightCpp::Plugin::BuildStep> configure =
        backend->configureSteps(makeRequest(QStringLiteral("Debug")));
    if (!configure.isEmpty()) {
        ASSERT_EQ(configure.size(), 1);
        EXPECT_EQ(configure.first().workingDirectory, debugDir);
        EXPECT_TRUE(configure.first().arguments.contains(dir.filePath(
            QStringLiteral("app.pro"))));
        EXPECT_TRUE(configure.first().arguments.contains(
            QStringLiteral("CONFIG+=debug")));
        EXPECT_TRUE(configure.first().arguments.contains(
            QStringLiteral("CONFIG-=release")));
    } else {
        EXPECT_FALSE(anyToolInstalled({QStringLiteral("qmake6"),
                                       QStringLiteral("qmake-qt6"),
                                       QStringLiteral("qmake")}));
    }

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 2);
        EXPECT_EQ(steps.first().workingDirectory, debugDir);
        EXPECT_EQ(steps.last().workingDirectory, debugDir);
    } else {
        // Build needs both halves: qmake to write the Makefile and make to
        // drive it. Either one missing declines the build with a reason.
        const bool qmakeInstalled =
            anyToolInstalled({QStringLiteral("qmake6"),
                              QStringLiteral("qmake-qt6"),
                              QStringLiteral("qmake")});
        const bool makeInstalled =
            anyToolInstalled({QStringLiteral("make"),
                              QStringLiteral("gmake"),
                              QStringLiteral("mingw32-make")});
        EXPECT_TRUE(!qmakeInstalled || !makeInstalled);
    }
}

TEST(ProjectPlugins, QtProDestDirOverridesTheConfigurationDirectory)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("app.pro"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Qt plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("app.pro")),
                          QStringLiteral("TEMPLATE = app\n"
                                         "TARGET = hello\n"
                                         "DESTDIR = $$OUT_PWD/bin\n"
                                         "SOURCES += main.cpp\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main() { return 0; }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("app.pro")),
                                     &summary, &error))
        << error.toStdString();
    const QString expected =
        QDir(dir.path()).filePath(QStringLiteral("build/debug/bin/hello")
                                  + hostExeSuffix());
    EXPECT_EQ(summary.outputPath, expected);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              QDir(dir.path()).filePath(QStringLiteral("build/release/bin/hello")
                                        + hostExeSuffix()));
}

TEST(ProjectPlugins, QtSubdirsProjectIsNotRunnable)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("app.pro"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Qt plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("app.pro")),
                          QStringLiteral("TEMPLATE = subdirs\n"
                                         "SUBDIRS += lib app\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("app.pro")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
}

// ---------------------------------------------------------------------------
// wxWidgets (Code::Blocks .cbp)
// ---------------------------------------------------------------------------

namespace {

const char* kCbpFixture =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<CodeBlocks_project_file>\n"
    "  <FileVersion major=\"1\" minor=\"6\"/>\n"
    "  <Project>\n"
    "    <Option title=\"hello\"/>\n"
    "    <Build>\n"
    "      <Target title=\"Debug\">\n"
    "        <Option output=\"bin/Debug/hello\"/>\n"
    "        <Option object_output=\"obj/Debug/\"/>\n"
    "        <Option type=\"0\"/>\n"
    "        <Add directory=\"$(#wx.include)\"/>\n"
    "      </Target>\n"
    "      <Target title=\"Release\">\n"
    "        <Option output=\"bin/Release/hello\"/>\n"
    "        <Option object_output=\"obj/Release/\"/>\n"
    "        <Option type=\"0\"/>\n"
    "      </Target>\n"
    "    </Build>\n"
    "    <Unit filename=\"main.cpp\"><Option compile=\"1\"/></Unit>\n"
    "    <Unit filename=\"data.txt\"><Option compile=\"0\"/></Unit>\n"
    "  </Project>\n"
    "</CodeBlocks_project_file>\n";

}  // namespace

TEST(ProjectPlugins, CodeBlocksProjectOpensAndSelectsTheConfigurationTarget)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("hello.cbp"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the wxWidgets plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->projectFilter().contains(QStringLiteral("*.cbp")));

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("hello.cbp")),
                          QString::fromUtf8(kCbpFixture)));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main() { return 0; }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("hello.cbp")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    // The file references wx through $(#wx, so the backend reports itself as
    // wxWidgets rather than a plain Code::Blocks project.
    EXPECT_EQ(summary.formatName, QStringLiteral("wxWidgets"));
    EXPECT_EQ(summary.unitCount, 2);       // both Unit elements
    EXPECT_EQ(summary.buildUnitCount, 1);  // compile="0" one is excluded
    EXPECT_TRUE(summary.producesExecutable);

    // Run uses the configuration the user built: Debug and Release name
    // different output files in the project itself.
    EXPECT_EQ(summary.outputPath,
              QDir(dir.path()).filePath(QStringLiteral("bin/Debug/hello")
                                        + hostExeSuffix()));
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")), summary.outputPath);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              QDir(dir.path()).filePath(QStringLiteral("bin/Release/hello")
                                        + hostExeSuffix()));

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Release")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().arguments.contains(
            QStringLiteral("--target=Release")));
        EXPECT_TRUE(steps.first().arguments.contains(
            dir.filePath(QStringLiteral("hello.cbp"))));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    } else {
        EXPECT_FALSE(anyToolInstalled({QStringLiteral("codeblocks"),
                                       QStringLiteral("CodeBlocks")}));
    }
    EXPECT_TRUE(backend->configureSteps(makeRequest(QStringLiteral("Debug")))
                    .isEmpty());
}

TEST(ProjectPlugins, CodeBlocksLibraryTargetHasNothingToRun)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("hello.cbp"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the wxWidgets plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("hello.cbp")),
        QStringLiteral("<?xml version=\"1.0\"?>\n"
                       "<CodeBlocks_project_file>\n"
                       "  <Project>\n"
                       "    <Option title=\"hello\"/>\n"
                       "    <Build>\n"
                       "      <Target title=\"Debug\">\n"
                       "        <Option output=\"lib/Debug/libhello\"/>\n"
                       "        <Option type=\"1\"/>\n"
                       "      </Target>\n"
                       "    </Build>\n"
                       "    <Unit filename=\"main.cpp\"/>\n"
                       "  </Project>\n"
                       "</CodeBlocks_project_file>\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("hello.cbp")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
}

// ---------------------------------------------------------------------------
// MSVC — solution support (Windows-only plugin)
// ---------------------------------------------------------------------------

#ifdef Q_OS_WIN

namespace {

const char* kVcxprojFixture =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
    "<Project DefaultTargets=\"Build\" "
    "xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n"
    "  <ItemGroup Label=\"ProjectConfigurations\">\n"
    "    <ProjectConfiguration Include=\"Debug|Win32\">\n"
    "      <Configuration>Debug</Configuration>\n"
    "      <Platform>Win32</Platform>\n"
    "    </ProjectConfiguration>\n"
    "    <ProjectConfiguration Include=\"Release|Win32\">\n"
    "      <Configuration>Release</Configuration>\n"
    "      <Platform>Win32</Platform>\n"
    "    </ProjectConfiguration>\n"
    "  </ItemGroup>\n"
    "  <PropertyGroup Label=\"Globals\">\n"
    "    <ProjectName>hello</ProjectName>\n"
    "  </PropertyGroup>\n"
    "  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='Debug|Win32'\" "
    "Label=\"Configuration\">\n"
    "    <ConfigurationType>Application</ConfigurationType>\n"
    "  </PropertyGroup>\n"
    "  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='Release|Win32'\" "
    "Label=\"Configuration\">\n"
    "    <ConfigurationType>Application</ConfigurationType>\n"
    "  </PropertyGroup>\n"
    "  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='Debug|Win32'\">\n"
    "    <OutDir>$(SolutionDir)build\\$(Configuration)\\</OutDir>\n"
    "    <TargetName>hello</TargetName>\n"
    "  </PropertyGroup>\n"
    "  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='Release|Win32'\">\n"
    "    <OutDir>$(SolutionDir)build\\$(Configuration)\\</OutDir>\n"
    "    <TargetName>hello</TargetName>\n"
    "  </PropertyGroup>\n"
    "  <ItemGroup>\n"
    "    <ClCompile Include=\"main.cpp\"/>\n"
    "  </ItemGroup>\n"
    "</Project>\n";

const char* kBrokenVcxprojFixture =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
    "<Project DefaultTargets=\"Build\" "
    "xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n"
    "  <ItemGroup>\n"
    "    <ClCompile Include=\"main.cpp\"/>\n"
    "  </ItemGroup>\n"
    "</Project>\n";

const char* kSolutionFixture =
    "Microsoft Visual Studio Solution File, Format Version 12.00\n"
    "# Visual Studio Version 17\n"
    "Project(\"{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}\") = \"hello\", "
    "\"proj\\hello.vcxproj\", "
    "\"{11111111-1111-1111-1111-111111111111}\"\n"
    "EndProject\n"
    "Global\n"
    "EndGlobal\n";

}  // namespace

TEST(ProjectPlugins, VcxprojOpensWithConfigurationSpecificOutput)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("hello.vcxproj"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the MSVC plugin was not built (Windows only)";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("hello.vcxproj")),
                          QString::fromUtf8(kVcxprojFixture)));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("hello.vcxproj")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(summary.unitCount, 1);
    // A standalone project expands $(SolutionDir) to its own directory.
    EXPECT_EQ(summary.outputPath,
              QDir(dir.path()).filePath(QStringLiteral("build/Debug/hello.exe")));

    // The summary is a snapshot; outputPath() answers for the built
    // configuration, which is what Run Project consults.
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")), summary.outputPath);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              QDir(dir.path()).filePath(QStringLiteral("build/Release/hello.exe")));
}

TEST(ProjectPlugins, SolutionOpensAndBuildsTheSolutionDescriptor)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("hello.sln"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the MSVC plugin was not built (Windows only)";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("hello.sln")),
                          QString::fromUtf8(kSolutionFixture)));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("proj/hello.vcxproj")),
                          QString::fromUtf8(kVcxprojFixture)));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("hello.sln")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.filePath, dir.filePath(QStringLiteral("hello.sln")));
    EXPECT_EQ(summary.projectDir, dir.path());
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("solution")));
    EXPECT_TRUE(summary.producesExecutable);

    // $(SolutionDir) is the solution root, not the project's subdirectory.
    EXPECT_EQ(summary.outputPath,
              QDir(dir.path()).filePath(QStringLiteral("build/Debug/hello.exe")));
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              QDir(dir.path()).filePath(QStringLiteral("build/Release/hello.exe")));
    // Reopening goes through the .sln, not the project inside it.
    EXPECT_TRUE(backend->canOpenProject(summary.filePath));

    // msbuild is pointed at the solution (it applies the solution's
    // configuration mapping), and runs from the solution root.
    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_EQ(steps.first().arguments.first(),
                  dir.filePath(QStringLiteral("hello.sln")));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
        EXPECT_TRUE(steps.first().arguments.join(QLatin1Char(' '))
                        .contains(QStringLiteral("/p:Configuration=Debug")));
    }
}

TEST(ProjectPlugins, FailedReopenDropsThePreviousProject)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("hello.vcxproj"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the MSVC plugin was not built (Windows only)";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("hello.vcxproj")),
                          QString::fromUtf8(kVcxprojFixture)));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("hello.vcxproj")),
                                     &summary, &error))
        << error.toStdString();
    ASSERT_FALSE(backend->outputPath(QStringLiteral("Debug")).isEmpty());

    // A project with no build configuration is rejected. The failed open
    // must not leave the previous project answerable: outputPath() drives
    // Run Project and buildSteps() drives Build Project.
    const QString broken =
        dir.filePath(QStringLiteral("broken.vcxproj"));
    ASSERT_TRUE(writeFile(broken, QString::fromUtf8(kBrokenVcxprojFixture)));
    EXPECT_FALSE(backend->openProject(broken, &summary, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_TRUE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
    EXPECT_TRUE(backend->buildSteps(makeRequest(QStringLiteral("Debug")))
                    .isEmpty());

    // And it is not wedged: reopening the good project works again.
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("hello.vcxproj")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_FALSE(backend->outputPath(QStringLiteral("Debug")).isEmpty());
}

#endif  // Q_OS_WIN

// ---------------------------------------------------------------------------
// Declarative build systems (Maven, Gradle, Ant, npm, TypeScript, Make, ...)
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, DeclarativeBuildSystemsClaimTheirDescriptors)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("pom.xml"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the build-systems plugin was not built";
    }

    for (const QString& descriptor :
         {QStringLiteral("pom.xml"), QStringLiteral("build.gradle"),
          QStringLiteral("build.gradle.kts"), QStringLiteral("build.xml"),
          QStringLiteral("package.json"), QStringLiteral("tsconfig.json"),
          QStringLiteral("Makefile"), QStringLiteral("meson.build"),
          QStringLiteral("build.ninja"), QStringLiteral("BUILD"),
          QStringLiteral("project.pbxproj")}) {
        EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/") + descriptor))
            << descriptor.toStdString();
    }
    // Formats with a dedicated backend keep it: the generic table must not
    // steal CMake, Go, Rust, Python, Zig or Qt projects.
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/CMakeLists.txt")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/go.mod")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/Cargo.toml")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/build.zig")));

    const QString filter = backend->projectFilter();
    EXPECT_TRUE(filter.contains(QStringLiteral("pom.xml")));
    EXPECT_TRUE(filter.contains(QStringLiteral("package.json")));
    EXPECT_TRUE(filter.contains(QStringLiteral("Makefile")));
}

TEST(ProjectPlugins, MavenProjectOpensWithoutGuessingAnArtifact)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("pom.xml"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the build-systems plugin was not built";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("pom.xml")),
                          QStringLiteral("<project/>\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/Main.java")),
                          QStringLiteral("class Main {}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("pom.xml")),
                                     &summary, &error))
        << error.toStdString();

    EXPECT_EQ(summary.formatName, QStringLiteral("Maven"));
    EXPECT_EQ(summary.projectDir, dir.path());
    EXPECT_EQ(summary.name, QFileInfo(dir.path()).fileName());
    EXPECT_EQ(summary.unitCount, 1);
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().program.endsWith(QStringLiteral("mvn"))
                    || steps.first().program.endsWith(QStringLiteral("mvnw")));
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("package")));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    }
}

TEST(ProjectPlugins, PackageJsonPicksThePackageManagerFromItsLockfile)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("package.json"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the build-systems plugin was not built";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("package.json")),
                          QStringLiteral("{\"scripts\":{\"build\":\"tsc\"}}\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("pnpm-lock.yaml")),
                          QStringLiteral("lockfileVersion: 9\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/index.ts")),
                          QStringLiteral("export {};\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(
        backend->openProject(dir.filePath(QStringLiteral("package.json")),
                             &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.formatName, QStringLiteral("pnpm"));
    EXPECT_EQ(summary.unitCount, 1);
    EXPECT_FALSE(summary.producesExecutable);

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().program.endsWith(QStringLiteral("pnpm"))
                    || steps.first().program.endsWith(QStringLiteral("pnpm.cmd")));
        EXPECT_EQ(steps.first().arguments,
                  (QStringList{QStringLiteral("run"), QStringLiteral("build")}));
    }
}

TEST(ProjectPlugins, TypeScriptAndMakeProjectsOpen)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    if (manager.backends().isEmpty()) {
        GTEST_SKIP() << "no project plugins were built";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("tsconfig.json")),
                          QStringLiteral("{}\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("src/main.ts")),
                          QStringLiteral("export {};\n")));

    auto* typescript = backendFor(manager, QStringLiteral("tsconfig.json"));
    if (typescript == nullptr) {
        GTEST_SKIP() << "the TypeScript plugin was not built for this platform";
    }
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(typescript->openProject(
        dir.filePath(QStringLiteral("tsconfig.json")), &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.formatName, QStringLiteral("TypeScript"));

    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("Makefile")),
                          QStringLiteral("all:\n\t@true\n")));
    auto* make = backendFor(manager, QStringLiteral("Makefile"));
    if (make == nullptr) {
        GTEST_SKIP() << "the Make plugin was not built for this platform";
    }
    ASSERT_TRUE(make->openProject(dir.filePath(QStringLiteral("Makefile")),
                                  &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.formatName, QStringLiteral("Make"));

    LightCpp::Plugin::BuildRequest request = makeRequest(QStringLiteral("Debug"));
    request.extraMakeArgs = {QStringLiteral("-j2")};
    const QList<LightCpp::Plugin::BuildStep> steps = make->buildSteps(request);
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_EQ(steps.first().arguments, (QStringList{QStringLiteral("-j2")}));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    }
}

// The wizard's language list is built from ProjectTemplateProvider, so a
// format that can be opened but not created would leave the manifest's
// promise half-kept. Every template must write its descriptor, and the same
// backend that ships it must claim that descriptor.
TEST(ProjectPlugins, BuildSystemsTemplatesAreOpenable)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    if (manager.backends().isEmpty()) {
        GTEST_SKIP() << "no project plugins were built";
    }

    LightCpp::Plugin::ProjectTemplateProvider* provider = nullptr;
    for (LightCpp::Plugin::ProjectTemplateProvider* candidate :
         manager.projectTemplateProviders()) {
        for (const LightCpp::Plugin::ProjectTemplateDefinition& definition :
             candidate->templates()) {
            if (definition.name == QStringLiteral("Maven 应用")) {
                provider = candidate;
                break;
            }
        }
        if (provider != nullptr) {
            break;
        }
    }
    if (provider == nullptr) {
        GTEST_SKIP() << "the build-systems plugin provides no templates";
    }
    EXPECT_TRUE(provider->languages().contains(QStringLiteral("lang-java")));
    EXPECT_TRUE(
        provider->languages().contains(QStringLiteral("lang-javascript")));
    EXPECT_TRUE(
        provider->languages().contains(QStringLiteral("lang-typescript")));

    const QVector<LightCpp::Plugin::ProjectTemplateDefinition> templates =
        provider->templates();
    ASSERT_GE(templates.size(), 9);
    for (const LightCpp::Plugin::ProjectTemplateDefinition& definition :
         templates) {
        SCOPED_TRACE(definition.name.toStdString());
        EXPECT_FALSE(definition.files.isEmpty());
        EXPECT_FALSE(definition.projectDescriptor.isEmpty());
        EXPECT_FALSE(definition.language.isEmpty());

        QTemporaryDir dir;
        ASSERT_TRUE(dir.isValid());
        for (const LightCpp::Plugin::ProjectTemplateFile& item :
             definition.files) {
            QString contents = item.contents;
            contents.replace(QStringLiteral("${PROJECT_NAME}"),
                             QStringLiteral("DemoApp"));
            ASSERT_TRUE(writeFile(dir.filePath(item.relativePath), contents))
                << item.relativePath.toStdString();
        }

        const QString descriptor =
            dir.filePath(definition.projectDescriptor);
        EXPECT_TRUE(QFileInfo::exists(descriptor)) << descriptor.toStdString();
        auto* backend = backendFor(manager, descriptor);
        ASSERT_NE(backend, nullptr) << definition.projectDescriptor.toStdString();
        LightCpp::Plugin::ProjectSummary summary;
        QString error;
        EXPECT_TRUE(backend->openProject(descriptor, &summary, &error))
            << error.toStdString();
    }
}


namespace {

bool writeTemplate(const QString& root,
                   const LightCpp::Plugin::ProjectTemplateDefinition& definition)
{
    for (const LightCpp::Plugin::ProjectTemplateFile& item : definition.files) {
        QString contents = item.contents;
        contents.replace(QStringLiteral("${PROJECT_NAME}"),
                         QStringLiteral("DemoApp"));
        if (!writeFile(QDir(root).filePath(item.relativePath), contents)) {
            return false;
        }
    }
    return true;
}

bool runTool(const QString& program, const QStringList& arguments,
             const QString& directory, QString* output)
{
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    process.setWorkingDirectory(directory);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();
    if (!process.waitForFinished(120000)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    *output = QString::fromLocal8Bit(process.readAll());
    return process.exitStatus() == QProcess::NormalExit
           && process.exitCode() == 0;
}

}  // namespace

// Opening a template is not enough: the files it writes must actually build
// with the tool the backend names. Only the tools installed on this host run;
// the rest are skipped, so a minimal CI image still passes.
TEST(ProjectPlugins, BuildSystemsTemplatesBuildWithInstalledTools)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    if (manager.backends().isEmpty()) {
        GTEST_SKIP() << "no project plugins were built";
    }

    LightCpp::Plugin::ProjectTemplateProvider* provider = nullptr;
    for (LightCpp::Plugin::ProjectTemplateProvider* candidate :
         manager.projectTemplateProviders()) {
        for (const LightCpp::Plugin::ProjectTemplateDefinition& definition :
             candidate->templates()) {
            if (definition.name == QStringLiteral("Maven 应用")) {
                provider = candidate;
                break;
            }
        }
        if (provider != nullptr) {
            break;
        }
    }
    if (provider == nullptr) {
        GTEST_SKIP() << "the build-systems plugin provides no templates";
    }

    const auto find = [](const QString& name) {
        return QStandardPaths::findExecutable(name);
    };
    for (const LightCpp::Plugin::ProjectTemplateDefinition& definition :
         provider->templates()) {
        QString program;
        QStringList arguments;
        QStringList expectedFiles;
        if (definition.name == QStringLiteral("Make 应用")) {
            program = find(QStringLiteral("make"));
            // MinGW gcc appends .exe to an output name without an extension.
            expectedFiles = {QStringLiteral("DemoApp") + hostExeSuffix()};
        } else if (definition.name == QStringLiteral("npm 应用")) {
            program = find(QStringLiteral("npm"));
            arguments = {QStringLiteral("run"), QStringLiteral("build")};
        } else {
            continue;
        }
        if (program.isEmpty()) {
            continue;
        }
        SCOPED_TRACE(definition.name.toStdString());
        QTemporaryDir dir;
        ASSERT_TRUE(dir.isValid());
        ASSERT_TRUE(writeTemplate(dir.path(), definition));
        QString output;
        ASSERT_TRUE(runTool(program, arguments, dir.path(), &output))
            << output.toStdString();
        for (const QString& expected : expectedFiles) {
            EXPECT_TRUE(QFileInfo::exists(dir.filePath(expected)))
                << expected.toStdString();
        }
    }
}


TEST(ProjectPlugins, HtmlAndNpmLockfilesOpen)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    if (manager.backends().isEmpty()) {
        GTEST_SKIP() << "no project plugins were built";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("index.html")),
                          QStringLiteral("<!doctype html><title>Demo</title>\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("styles.css")),
                          QStringLiteral("body {}\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.js")),
                          QStringLiteral("console.log('hello');\n")));
    auto* html = backendFor(manager, QStringLiteral("index.html"));
    if (html == nullptr) {
        GTEST_SKIP() << "the HTML plugin was not built for this platform";
    }
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(html->openProject(dir.filePath(QStringLiteral("index.html")),
                                  &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.formatName, QStringLiteral("HTML"));

    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("package.json")),
                          QStringLiteral("{\"scripts\":{\"build\":\"node --check index.js\"}}\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("index.js")),
                          QStringLiteral("console.log('hello');\n")));
    const QList<QPair<QString, QString>> locks = {
        {QStringLiteral("package-lock.json"), QStringLiteral("npm")},
        {QStringLiteral("pnpm-lock.yaml"), QStringLiteral("pnpm")},
        {QStringLiteral("yarn.lock"), QStringLiteral("yarn")},
        {QStringLiteral("bun.lock"), QStringLiteral("bun")}};
    for (const auto& lock : locks) {
        ASSERT_TRUE(writeFile(dir.filePath(lock.first), QStringLiteral("{}\n")));
        auto* backend = backendFor(manager, lock.first);
        if (backend == nullptr) {
            GTEST_SKIP() << "the build-systems plugin was not built";
        }
        ASSERT_TRUE(backend->openProject(dir.filePath(lock.first), &summary,
                                         &error))
            << error.toStdString();
        EXPECT_EQ(summary.formatName, lock.second);
    }
}

// ---------------------------------------------------------------------------
// BASIC / FreeBASIC
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, BasicProgramOpensWithFbcOutput)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("main.bas"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the BASIC plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/main.bas")));
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/main.fbas")));
    EXPECT_FALSE(backend->canOpenProject(QStringLiteral("C:/p/main.bi")));

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("main.bas")),
                          QStringLiteral("#lang \"fb\"\nprint \"hi\"\n")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("util.bi")),
                          QStringLiteral("declare sub helper()\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("main.bas")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("main"));
    EXPECT_EQ(summary.formatName, QStringLiteral("FreeBASIC"));
    EXPECT_EQ(summary.projectDir, dir.path());
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(summary.outputPath,
              dir.filePath(QStringLiteral("main") + hostExeSuffix()));
    EXPECT_EQ(backend->outputPath(QStringLiteral("Debug")),
              summary.outputPath);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")),
              summary.outputPath);

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Release")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("-x")));
        EXPECT_TRUE(steps.first().arguments.contains(summary.outputPath));
        EXPECT_EQ(steps.first().workingDirectory, dir.path());
    } else {
        EXPECT_FALSE(anyToolInstalled(
            {QStringLiteral("fbc"), QStringLiteral("fbc64"),
             QStringLiteral("fbc32")}));
    }
    EXPECT_TRUE(backend->configureSteps(makeRequest(QStringLiteral("Debug")))
                    .isEmpty());
}

// ---------------------------------------------------------------------------
// Pascal / Object Pascal
// ---------------------------------------------------------------------------

TEST(ProjectPlugins, PascalLpiOpensAndNamesItsProgram)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("demo.lpi"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Pascal plugin was not built for this platform";
    }

    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/demo.lpi")));
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/demo.lpr")));
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/demo.dpr")));
    EXPECT_TRUE(backend->canOpenProject(QStringLiteral("C:/p/demo.pas")));

    const QTemporaryDir dir;
    ASSERT_TRUE(QDir(dir.path()).mkpath(QStringLiteral("bin")));
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("demo.lpr")),
                          QStringLiteral("program demo;\nbegin\nend.\n")));
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("demo.lpi")),
        QStringLiteral("<CONFIG>\n"
                       "  <General><Title Value=\"Demo App\"/></General>\n"
                       "  <Target><Filename Value=\"bin/demo\"/></Target>\n"
                       "  <Units><Unit><Filename Value=\"demo.lpr\"/></Unit></Units>\n"
                       "</CONFIG>\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("demo.lpi")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("demo"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Pascal")));
    EXPECT_EQ(summary.projectDir, dir.path());
    EXPECT_TRUE(summary.producesExecutable);
    EXPECT_EQ(summary.outputPath,
              QDir::cleanPath(
                  dir.filePath(QStringLiteral("bin/demo") + hostExeSuffix())));

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (!steps.isEmpty()) {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().workingDirectory == dir.path());
        EXPECT_FALSE(steps.first().program.isEmpty());
    } else {
        EXPECT_FALSE(anyToolInstalled({QStringLiteral("fpc"),
                                       QStringLiteral("lazbuild")}));
    }
}

TEST(ProjectPlugins, PascalUnitIsNotRunnable)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("unit1.pas"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Pascal plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("unit1.pas")),
        QStringLiteral("unit Unit1;\ninterface\nimplementation\nend.\n")));
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("unit1.pas")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("Unit1"));
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(summary.outputPath.isEmpty());

    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (steps.isEmpty()) {
        EXPECT_FALSE(toolOnPath(QStringLiteral("fpc")));
    } else {
        ASSERT_EQ(steps.size(), 1);
        EXPECT_TRUE(steps.first().arguments.contains(QStringLiteral("-Mobjfpc")));
        EXPECT_FALSE(steps.first().arguments.contains(QStringLiteral("-o")));
    }
}

TEST(ProjectPlugins, PascalProgramBuildsAndRunsWhenFpcIsInstalled)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("demo.lpr"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the Pascal plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(
        dir.filePath(QStringLiteral("demo.lpr")),
        QStringLiteral("program demo;\nbegin\n  writeln('built');\nend.\n")));
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("demo.lpr")),
                                     &summary, &error))
        << error.toStdString();
    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Release")));
    if (steps.isEmpty()) {
        GTEST_SKIP() << "fpc is not installed on this host";
    }
    ASSERT_EQ(steps.size(), 1);
    QString output;
    ASSERT_TRUE(runTool(steps.first().program, steps.first().arguments,
                        steps.first().workingDirectory, &output))
        << output.toStdString();
    ASSERT_TRUE(QFileInfo::exists(summary.outputPath))
        << summary.outputPath.toStdString();

    QString runOutput;
    ASSERT_TRUE(runTool(summary.outputPath, summary.runArguments, dir.path(),
                        &runOutput))
        << runOutput.toStdString();
    EXPECT_TRUE(runOutput.contains(QStringLiteral("built")));
}

TEST(ProjectPlugins, BasicProgramBuildsAndRunsWhenFbcIsInstalled)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = backendFor(manager, QStringLiteral("demo.bas"));
    if (backend == nullptr) {
        GTEST_SKIP() << "the BASIC plugin was not built for this platform";
    }

    const QTemporaryDir dir;
    ASSERT_TRUE(writeFile(dir.filePath(QStringLiteral("demo.bas")),
                          QStringLiteral("print \"built\"\n")));
    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(dir.filePath(QStringLiteral("demo.bas")),
                                     &summary, &error))
        << error.toStdString();
    const QList<LightCpp::Plugin::BuildStep> steps =
        backend->buildSteps(makeRequest(QStringLiteral("Debug")));
    if (steps.isEmpty()) {
        GTEST_SKIP() << "fbc is not installed on this host";
    }
    ASSERT_EQ(steps.size(), 1);
    QString output;
    ASSERT_TRUE(runTool(steps.first().program, steps.first().arguments,
                        steps.first().workingDirectory, &output))
        << output.toStdString();
    ASSERT_TRUE(QFileInfo::exists(summary.outputPath))
        << summary.outputPath.toStdString();

    QString runOutput;
    ASSERT_TRUE(runTool(summary.outputPath, summary.runArguments, dir.path(),
                        &runOutput))
        << runOutput.toStdString();
    EXPECT_TRUE(runOutput.contains(QStringLiteral("built")));
}
