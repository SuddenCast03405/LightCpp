// BuildBackendPluginTests — the build-backend gaps closed in the 08/09
// documents, exercised against the real plugin DLLs the build tree produces:
//
//   08: cmake settings page + presets / cache variables / install prefix,
//       qmake .pri includes + Qt kit settings + .pro highlight,
//       wxWidgets .cbp property overrides + wx-config selection,
//   09: compile_commands.json import + generation command,
//       custom-command configuration page + run command,
//       Meson / Bazel / Ninja highlighters.
//
// Dev-C++ and VS-project (.vcxproj) are Windows-only plugins; their pages
// are covered on Windows CI by the same schema assertions when the DLLs are
// present.

#include "CompileCommandsFormat.hpp"

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <functional>
#include <utility>

namespace {

bool writeBytes(const QString& path, const QByteArray& data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(data) == data.size();
}

bool writeText(const QString& path, const QString& text)
{
    return writeBytes(path, text.toUtf8());
}

class RecordingServices final : public LightCpp::Plugin::IdeServices {
public:
    struct Command {
        QString id;
        QString label;
        std::function<void()> callback;
    };

    QString configRoot;
    QString projectPath;
    QStringList workspace;
    QString logText;
    QString outputText;
    QList<Command> commands;
    QList<LightCpp::Plugin::ProcessRequest> processRequests;
    LightCpp::Plugin::ProcessResult nextResult;
    bool startProcess = true;

    void log(const QString& message) override { logText += message + QLatin1Char('\n'); }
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
    void registerCommand(const QString&, const QString& id, const QString& label,
                         const QString&, std::function<void()> callback) override
    {
        commands.append({id, label, std::move(callback)});
    }
    [[nodiscard]] QString pluginConfigRoot() const override { return configRoot; }
    [[nodiscard]] QString activeProjectPath() const override { return projectPath; }
    [[nodiscard]] QStringList workspaceFolders() const override { return workspace; }
    void appendOutput(const QString&, const QString& text) override
    {
        outputText += text;
    }
    bool writeFile(const QString& path, const QByteArray& data,
                   QString* error) override
    {
        if (writeBytes(path, data)) {
            return true;
        }
        if (error != nullptr) {
            *error = QStringLiteral("cannot write %1").arg(path);
        }
        return false;
    }
    bool readFile(const QString& path, QByteArray* data, QString* error) override
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            if (error != nullptr) {
                *error = QStringLiteral("cannot read %1").arg(path);
            }
            return false;
        }
        if (data != nullptr) {
            *data = file.readAll();
        }
        return true;
    }
    void runProcess(const QString&, const LightCpp::Plugin::ProcessRequest& request,
                    std::function<void(const LightCpp::Plugin::ProcessResult&)> done) override
    {
        processRequests.append(request);
        if (!done) {
            return;
        }
        LightCpp::Plugin::ProcessResult result = nextResult;
        result.started = startProcess;
        if (startProcess && result.exitCode < 0) {
            result.exitCode = 0;
        }
        done(result);
    }
};

void saveSettings(const RecordingServices& services, const QString& pluginId,
                  const QJsonObject& values)
{
    const QString dir =
        QDir(services.configRoot).filePath(QStringLiteral("plugins/") + pluginId);
    ASSERT_TRUE(QDir().mkpath(dir));
    ASSERT_TRUE(writeBytes(QDir(dir).filePath(QStringLiteral("settings.json")),
                           QJsonDocument(values).toJson(QJsonDocument::Compact)));
}

const LightCpp::Plugin::PluginSettingsSchema*
schemaFor(const QList<LightCpp::Plugin::PluginSettingsSchema>& schemas,
          const QString& pluginId)
{
    for (const auto& schema : schemas) {
        if (schema.pluginId == pluginId) {
            return &schema;
        }
    }
    return nullptr;
}

bool schemaHasField(const LightCpp::Plugin::PluginSettingsSchema& schema,
                    const QString& key)
{
    for (const auto& group : schema.groups) {
        for (const auto& field : group.fields) {
            if (field.key == key) {
                return true;
            }
        }
    }
    return false;
}

const RecordingServices::Command* commandFor(const RecordingServices& services,
                                             const QString& id)
{
    for (const auto& command : services.commands) {
        if (command.id == id) {
            return &command;
        }
    }
    return nullptr;
}

LightCpp::Plugin::BuildRequest requestFor(const QString& configuration)
{
    LightCpp::Plugin::BuildRequest r;
    r.configuration = configuration;
    return r;
}

bool containsSequence(const QStringList& list, const QStringList& sequence)
{
    if (sequence.isEmpty() || sequence.size() > list.size()) {
        return false;
    }
    for (qsizetype i = 0; i + sequence.size() <= list.size(); ++i) {
        if (list.mid(i, sequence.size()) == sequence) {
            return true;
        }
    }
    return false;
}

}  // namespace

// ---------------------------------------------------------------------------
// 08 — settings pages of every build backend
// ---------------------------------------------------------------------------

TEST(BuildBackendPlugins, SettingsPagesAreDeclaredWithTheDocumentedKeys)
{
    RecordingServices services;
    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();

    const auto schemas = manager.settingsSchemas();

    const auto* cmake = schemaFor(schemas, QStringLiteral("cmake"));
    ASSERT_NE(cmake, nullptr) << "cmake settings page missing";
    EXPECT_TRUE(schemaHasField(*cmake, QStringLiteral("build.installPrefix")));
    EXPECT_TRUE(schemaHasField(*cmake, QStringLiteral("build.cacheVariables")));
    EXPECT_TRUE(schemaHasField(*cmake, QStringLiteral("build.extraArgs")));
    EXPECT_TRUE(schemaHasField(*cmake, QStringLiteral("presets.enabled")));
    EXPECT_TRUE(schemaHasField(*cmake, QStringLiteral("presets.configure")));
    EXPECT_TRUE(schemaHasField(*cmake, QStringLiteral("presets.build")));

    const auto* qmake = schemaFor(schemas, QStringLiteral("qmake"));
    ASSERT_NE(qmake, nullptr) << "qmake settings page missing";
    EXPECT_TRUE(schemaHasField(*qmake, QStringLiteral("tool.qmake")));
    EXPECT_TRUE(schemaHasField(*qmake, QStringLiteral("qt.kitPath")));
    EXPECT_TRUE(schemaHasField(*qmake, QStringLiteral("qt.kit")));
    EXPECT_TRUE(schemaHasField(*qmake, QStringLiteral("build.extraArgs")));
    EXPECT_TRUE(schemaHasField(*qmake, QStringLiteral("build.config")));

    const auto* wx = schemaFor(schemas, QStringLiteral("wxwidgets"));
    ASSERT_NE(wx, nullptr) << "wxWidgets settings page missing";
    EXPECT_TRUE(schemaHasField(*wx, QStringLiteral("tool.wxConfig")));
    EXPECT_TRUE(schemaHasField(*wx, QStringLiteral("build.wxConfigArgs")));
    EXPECT_TRUE(schemaHasField(*wx, QStringLiteral("cbp.target")));
    EXPECT_TRUE(schemaHasField(*wx, QStringLiteral("cbp.output")));
    EXPECT_TRUE(schemaHasField(*wx, QStringLiteral("cbp.workingDir")));

    const auto* compileCommands = schemaFor(schemas, QStringLiteral("compile-commands"));
    ASSERT_NE(compileCommands, nullptr) << "compile-commands settings page missing";
    EXPECT_TRUE(schemaHasField(*compileCommands, QStringLiteral("database.generator")));
    EXPECT_TRUE(schemaHasField(*compileCommands, QStringLiteral("database.buildDir")));
    EXPECT_TRUE(schemaHasField(*compileCommands, QStringLiteral("database.output")));
    EXPECT_TRUE(schemaHasField(*compileCommands, QStringLiteral("generate.args")));

    const auto* custom = schemaFor(schemas, QStringLiteral("custom-command"));
    ASSERT_NE(custom, nullptr) << "custom-command settings page missing";
    EXPECT_TRUE(schemaHasField(*custom, QStringLiteral("command.build")));
    EXPECT_TRUE(schemaHasField(*custom, QStringLiteral("command.workingDir")));
    EXPECT_TRUE(schemaHasField(*custom, QStringLiteral("command.timeoutSeconds")));
    EXPECT_TRUE(schemaHasField(*custom, QStringLiteral("command.env")));

    // Windows-only backends still declare their pages when their DLL is built.
    if (schemaFor(schemas, QStringLiteral("devcpp")) != nullptr) {
        const auto* devcpp = schemaFor(schemas, QStringLiteral("devcpp"));
        EXPECT_TRUE(schemaHasField(*devcpp, QStringLiteral("tool.compiler")));
        EXPECT_TRUE(schemaHasField(*devcpp, QStringLiteral("tool.make")));
        EXPECT_TRUE(schemaHasField(*devcpp, QStringLiteral("project.outputDir")));
        EXPECT_TRUE(schemaHasField(*devcpp, QStringLiteral("project.outputName")));
        EXPECT_TRUE(schemaHasField(*devcpp, QStringLiteral("project.runArguments")));
    }
    if (schemaFor(schemas, QStringLiteral("vs-project")) != nullptr) {
        const auto* msvc = schemaFor(schemas, QStringLiteral("vs-project"));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("tool.msbuild")));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("build.configuration")));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("build.platform")));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("build.verbosity")));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("build.properties")));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("build.maxCpu")));
        EXPECT_TRUE(schemaHasField(*msvc, QStringLiteral("build.extraArgs")));
    }
}

// ---------------------------------------------------------------------------
// 08 — CMake: cache variables, install prefix, presets
// ---------------------------------------------------------------------------

TEST(BuildBackendPlugins, CMakeSettingsDriveConfigureAndInstall)
{
    RecordingServices services;
    const QTemporaryDir configDir;
    ASSERT_TRUE(configDir.isValid());
    services.configRoot = configDir.path();

    QJsonObject values;
    values.insert(QStringLiteral("build.installPrefix"), QStringLiteral("/opt/hello"));
    values.insert(QStringLiteral("build.cacheVariables"),
                  QStringLiteral("CMAKE_CXX_STANDARD=20\n"
                                 "FOO:BOOL=ON\n"
                                 "not a variable\n"
                                 "# comment\n"));
    values.insert(QStringLiteral("build.extraArgs"), QStringLiteral("--fresh"));
    saveSettings(services, QStringLiteral("cmake"), values);

    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                          &services).isEmpty());
    auto* backend = manager.backendFor(QStringLiteral("CMakeLists.txt"));
    ASSERT_NE(backend, nullptr) << "CMake backend not loaded";

    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    const QString root = projectDir.path();
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                          QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                                         "project(hello CXX)\n"
                                         "add_executable(hello main.cpp)\n")));
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main(){return 0;}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                     &summary, &error))
        << error.toStdString();

    const auto configure = backend->configureSteps(requestFor(QStringLiteral("Debug")));
    ASSERT_EQ(configure.size(), 1);
    const QStringList& args = configure.first().arguments;
    EXPECT_TRUE(args.contains(QStringLiteral("-DCMAKE_INSTALL_PREFIX=/opt/hello")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(args.contains(QStringLiteral("-DCMAKE_CXX_STANDARD=20")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(args.contains(QStringLiteral("-DFOO:BOOL=ON")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(args.contains(QStringLiteral("--fresh")))
        << args.join(QLatin1Char(' ')).toStdString();
    for (const QString& argument : args) {
        EXPECT_FALSE(argument.contains(QLatin1String("not a variable")));
    }

    // Install needs a configured tree and takes the prefix at install time.
    const QString tree = QDir(QDir(root).filePath(QStringLiteral("build")))
                             .filePath(QStringLiteral("Debug"));
    ASSERT_TRUE(writeText(QDir(tree).filePath(QStringLiteral("CMakeCache.txt")),
                          QStringLiteral("CMAKE_PROJECT_NAME:STATIC=hello\n")));
    const auto install = backend->installSteps(requestFor(QStringLiteral("Debug")));
    ASSERT_EQ(install.size(), 1);
    const qsizetype prefixIndex =
        install.first().arguments.indexOf(QStringLiteral("--prefix"));
    ASSERT_GE(prefixIndex, 0);
    ASSERT_LT(prefixIndex + 1, install.first().arguments.size());
    EXPECT_EQ(install.first().arguments.at(prefixIndex + 1),
              QStringLiteral("/opt/hello"));
}

TEST(BuildBackendPlugins, CMakePresetsDriveConfigureAndBuild)
{
    RecordingServices services;
    const QTemporaryDir configDir;
    ASSERT_TRUE(configDir.isValid());
    services.configRoot = configDir.path();

    QJsonObject values;
    values.insert(QStringLiteral("presets.enabled"), true);
    values.insert(QStringLiteral("presets.configure"), QStringLiteral("dev"));
    values.insert(QStringLiteral("presets.build"), QStringLiteral("dev-build"));
    saveSettings(services, QStringLiteral("cmake"), values);

    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                          &services).isEmpty());
    auto* backend = manager.backendFor(QStringLiteral("CMakeLists.txt"));
    ASSERT_NE(backend, nullptr);

    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    const QString root = projectDir.path();
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                          QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                                         "project(hello CXX)\n"
                                         "add_executable(hello main.cpp)\n")));
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main(){return 0;}\n")));
    ASSERT_TRUE(writeText(
        QDir(root).filePath(QStringLiteral("CMakePresets.json")),
        QStringLiteral("{\"version\": 6,\n"
                       " \"configurePresets\": [{\"name\": \"dev\", \"binaryDir\": \"${sourceDir}/out/dev\"}],\n"
                       " \"buildPresets\": [{\"name\": \"dev-build\", \"configurePreset\": \"dev\"}]}\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                                     &summary, &error))
        << error.toStdString();

    const auto configure = backend->configureSteps(requestFor(QStringLiteral("Debug")));
    ASSERT_EQ(configure.size(), 1);
    EXPECT_EQ(configure.first().arguments.value(0), QStringLiteral("--preset"));
    EXPECT_EQ(configure.first().arguments.value(1), QStringLiteral("dev"));
    EXPECT_TRUE(configure.first().arguments.contains(
        QStringLiteral("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")));

    // The preset binaryDir (out/dev) is not configured yet, so the build
    // starts with the configure preset and then builds through the build
    // preset instead of the per-configuration tree.
    const auto build = backend->buildSteps(requestFor(QStringLiteral("Debug")));
    ASSERT_EQ(build.size(), 2);
    EXPECT_EQ(build.first().arguments.value(1), QStringLiteral("dev"));
    EXPECT_EQ(build.last().arguments.value(0), QStringLiteral("--build"));
    EXPECT_EQ(build.last().arguments.value(1), QStringLiteral("--preset"));
    EXPECT_EQ(build.last().arguments.value(2), QStringLiteral("dev-build"));
}

// ---------------------------------------------------------------------------
// 08 — qmake: .pri include parsing, settings, highlighter
// ---------------------------------------------------------------------------

TEST(BuildBackendPlugins, QMakeResolvesPriIncludesAndAppliesSettings)
{
    RecordingServices services;
    const QTemporaryDir configDir;
    ASSERT_TRUE(configDir.isValid());
    services.configRoot = configDir.path();

    QJsonObject values;
    values.insert(QStringLiteral("tool.qmake"), QStringLiteral("/opt/fake/qmake"));
    values.insert(QStringLiteral("qt.kit"), QStringLiteral("Qt Test Kit"));
    values.insert(QStringLiteral("build.config"), QStringLiteral("c++20 release"));
    values.insert(QStringLiteral("build.extraArgs"), QStringLiteral("-after\n-v"));
    saveSettings(services, QStringLiteral("qmake"), values);

    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                          &services).isEmpty());
    auto* backend = manager.backendFor(QStringLiteral("app.pro"));
    ASSERT_NE(backend, nullptr) << "qmake backend not loaded";

    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    const QString root = projectDir.path();
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("common.pri")),
                          QStringLiteral("CONFIG += c++17\n"
                                         "CONFIG -= debug_and_release\n"
                                         "SOURCES += main.cpp\n")));
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("app.pro")),
                          QStringLiteral("include($$PWD/common.pri)\n"
                                         "TEMPLATE = app\n"
                                         "TARGET = hello\n")));
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main() { return 0; }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(QDir(root).filePath(QStringLiteral("app.pro")),
                                     &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.name, QStringLiteral("hello"));
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("Qt")));
    EXPECT_EQ(summary.unitCount, 1);  // SOURCES += main.cpp from common.pri

    const auto configure = backend->configureSteps(requestFor(QStringLiteral("Debug")));
    ASSERT_EQ(configure.size(), 1);
    EXPECT_EQ(configure.first().program, QStringLiteral("/opt/fake/qmake"));
    const QStringList& args = configure.first().arguments;
    EXPECT_TRUE(args.contains(QStringLiteral("CONFIG+=debug")));
    EXPECT_TRUE(args.contains(QStringLiteral("CONFIG-=release")));
    EXPECT_TRUE(args.contains(QStringLiteral("CONFIG+=c++20")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(args.contains(QStringLiteral("CONFIG+=release")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_TRUE(args.contains(QStringLiteral("-after")));
    EXPECT_TRUE(args.contains(QStringLiteral("-v")));
}

TEST(BuildBackendPlugins, QMakeOwnsTheProAndPriHighlighter)
{
    RecordingServices services;
    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                          &services).isEmpty());
    auto* provider = manager.highlighterFor(QStringLiteral("C:/p/app.pro"));
    ASSERT_NE(provider, nullptr);
    EXPECT_EQ(provider->languageId(), QStringLiteral("qmake"));
    EXPECT_EQ(provider->displayName(), QStringLiteral("QMake"));
    EXPECT_TRUE(provider->filePatterns().contains(QStringLiteral("*.pro")));
    EXPECT_TRUE(provider->filePatterns().contains(QStringLiteral("*.pri")));
}

// ---------------------------------------------------------------------------
// 08 — wxWidgets: .cbp property overrides + wx-config selection
// ---------------------------------------------------------------------------

namespace {

const char* kWxCbp =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<CodeBlocks_project_file>\n"
    "  <Project>\n"
    "    <Option title=\"hello\"/>\n"
    "    <Build>\n"
    "      <Target title=\"Debug\">\n"
    "        <Option output=\"bin/Debug/hello\"/>\n"
    "        <Option type=\"0\"/>\n"
    "      </Target>\n"
    "      <Target title=\"Release\">\n"
    "        <Option output=\"bin/Release/hello\"/>\n"
    "        <Option type=\"0\"/>\n"
    "      </Target>\n"
    "    </Build>\n"
    "    <Unit filename=\"main.cpp\"><Option compile=\"1\"/></Unit>\n"
    "    <Compiler><Add option=\"-I$(#wx.include)\"/></Compiler>\n"
    "    <Linker><Add library=\"wxmsw32u_core\"/></Linker>\n"
    "  </Project>\n"
    "</CodeBlocks_project_file>\n";

bool writeExecutableScript(const QString& path, const QByteArray& body)
{
    if (!writeBytes(path, body)) {
        return false;
    }
    return QFile::setPermissions(path,
                                 QFile::ReadOwner | QFile::WriteOwner
                                     | QFile::ExeOwner);
}

}  // namespace

TEST(BuildBackendPlugins, WxWidgetsSettingsOverrideCbpPropertiesAndSelectWxConfig)
{
#ifndef Q_OS_WIN
    const QTemporaryDir binDir;
    ASSERT_TRUE(binDir.isValid());
    const QString codeblocks = QDir(binDir.path()).filePath(QStringLiteral("codeblocks"));
    const QString wxConfig = QDir(binDir.path()).filePath(QStringLiteral("wx-config"));
    ASSERT_TRUE(writeExecutableScript(codeblocks, QByteArray("#!/bin/sh\nexit 0\n")));
    ASSERT_TRUE(writeExecutableScript(
        wxConfig,
        QByteArray("#!/bin/sh\n"
                   "for a in \"$@\"; do\n"
                   "  case \"$a\" in\n"
                   "    --version) echo 3.2.5 ;;\n"
                   "    --cxxflags) echo \"-I/opt/wx/include\" ;;\n"
                   "    --libs) echo \"-lwx_gtk3u_core\" ;;\n"
                   "  esac\n"
                   "done\n")));
    const QByteArray oldPath = qgetenv("PATH");
    qputenv("PATH", binDir.path().toUtf8() + ":" + oldPath);
    struct PathGuard {
        QByteArray old;
        ~PathGuard() { qputenv("PATH", old); }
    } pathGuard{oldPath};
#endif

    RecordingServices services;
    const QTemporaryDir configDir;
    ASSERT_TRUE(configDir.isValid());
    services.configRoot = configDir.path();

    QJsonObject values;
    values.insert(QStringLiteral("cbp.target"), QStringLiteral("Release"));
    values.insert(QStringLiteral("cbp.output"), QStringLiteral("out/custom-app"));
#ifndef Q_OS_WIN
    values.insert(QStringLiteral("tool.wxConfig"), wxConfig);
    values.insert(QStringLiteral("build.wxConfigArgs"), QStringLiteral("--unicode=yes"));
#endif
    saveSettings(services, QStringLiteral("wxwidgets"), values);

    LightCpp::Plugin::PluginManager manager;
    const QStringList errors = manager.loadSharedPlugins(
        QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR), &services);
    ASSERT_TRUE(errors.isEmpty()) << errors.join(QStringLiteral("; ")).toStdString();
    auto* backend = manager.backendFor(QStringLiteral("hello.cbp"));
    ASSERT_NE(backend, nullptr) << "wxWidgets backend not loaded";

    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    ASSERT_TRUE(writeText(QDir(projectDir.path()).filePath(QStringLiteral("hello.cbp")),
                          QString::fromLatin1(kWxCbp)));
    ASSERT_TRUE(writeText(QDir(projectDir.path()).filePath(QStringLiteral("main.cpp")),
                          QStringLiteral("int main() { return 0; }\n")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(
                    QDir(projectDir.path()).filePath(QStringLiteral("hello.cbp")),
                    &summary, &error))
        << error.toStdString();
    EXPECT_EQ(summary.formatName, QStringLiteral("wxWidgets"));
    const QString expectedOutput =
        QDir(projectDir.path()).filePath(QStringLiteral("out/custom-app"))
#ifdef Q_OS_WIN
        + QStringLiteral(".exe")
#endif
        ;
    EXPECT_EQ(summary.outputPath, expectedOutput);
    EXPECT_EQ(backend->outputPath(QStringLiteral("Release")), expectedOutput);

#ifndef Q_OS_WIN
    const auto steps = backend->buildSteps(requestFor(QStringLiteral("Debug")));
    ASSERT_EQ(steps.size(), 1);
    const QStringList& args = steps.first().arguments;
    EXPECT_TRUE(args.contains(QStringLiteral("--target=Release")))
        << args.join(QLatin1Char(' ')).toStdString();
    EXPECT_EQ(steps.first().workingDirectory, projectDir.path());
    EXPECT_TRUE(steps.first().environment.contains(
        QStringLiteral("WX_CONFIG=") + wxConfig));
    EXPECT_TRUE(steps.first().environment.contains(
        QStringLiteral("WX_CXXFLAGS=-I/opt/wx/include")));
    EXPECT_TRUE(steps.first().environment.contains(
        QStringLiteral("WX_LIBS=-lwx_gtk3u_core")));
#endif
}

// ---------------------------------------------------------------------------
// 09 — compile_commands.json import and generation
// ---------------------------------------------------------------------------

TEST(BuildBackendPlugins, CompileDatabaseParserCountsEntriesAndReportsErrors)
{
    using namespace LightCpp::Plugins::CompileCommands;
    const QByteArray valid =
        "[{\"directory\":\"/p/build\",\"file\":\"/p/a.cpp\",\"command\":\"c++ -c /p/a.cpp\"},"
        " {\"directory\":\"/p/build\",\"file\":\"/p/b.cpp\",\"arguments\":[\"c++\",\"-c\",\"/p/b.cpp\"]},"
        " {\"not-a-file\":true}]";
    const DatabaseSummary summary = parseCompileDatabase(valid);
    EXPECT_TRUE(summary.ok) << summary.error.toStdString();
    EXPECT_EQ(summary.entryCount, 2);
    EXPECT_EQ(summary.directories, QStringList{QStringLiteral("/p/build")});

    const DatabaseSummary notJson = parseCompileDatabase("not json");
    EXPECT_FALSE(notJson.ok);
    EXPECT_FALSE(notJson.error.isEmpty());

    const DatabaseSummary empty = parseCompileDatabase("[]");
    EXPECT_FALSE(empty.ok);
    EXPECT_FALSE(empty.error.isEmpty());
}

TEST(BuildBackendPlugins, CompileDatabaseGenerationPlansCMakeAndNinja)
{
    using namespace LightCpp::Plugins::CompileCommands;
    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    const QString root = projectDir.path();
    ASSERT_TRUE(writeText(QDir(root).filePath(QStringLiteral("CMakeLists.txt")),
                          QStringLiteral("project(hello CXX)\n")));

    // Auto picks CMake when CMakeLists.txt exists; with the build directory
    // set, the database is copied from the build tree to the requested path.
    const GenerationPlan cmakePlan =
        planGeneration(root, Generator::Auto, QStringLiteral("build"), QString(),
                       {QStringLiteral("--fresh")});
    EXPECT_TRUE(cmakePlan.error.isEmpty()) << cmakePlan.error.toStdString();
    EXPECT_TRUE(cmakePlan.needsCMake);
    EXPECT_EQ(cmakePlan.program, QStringLiteral("cmake"));
    EXPECT_EQ(cmakePlan.outputPath, QDir(root).filePath(QStringLiteral("compile_commands.json")));
    EXPECT_EQ(cmakePlan.copyFrom,
              QDir(root).filePath(QStringLiteral("build/compile_commands.json")));
    EXPECT_TRUE(containsSequence(cmakePlan.arguments,
                                 {QStringLiteral("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"),
                                  QStringLiteral("--fresh")}));

    // Ninja: explicit generator, build.ninja in the build directory, output
    // captured from stdout.
    const QString buildDir = QDir(root).filePath(QStringLiteral("out"));
    ASSERT_TRUE(writeText(QDir(buildDir).filePath(QStringLiteral("build.ninja")),
                          QStringLiteral("rule cc\n  command = c++\n")));
    const GenerationPlan ninjaPlan =
        planGeneration(root, Generator::Ninja, QStringLiteral("out"),
                       QStringLiteral("db/compile_commands.json"), {});
    EXPECT_TRUE(ninjaPlan.error.isEmpty()) << ninjaPlan.error.toStdString();
    EXPECT_TRUE(ninjaPlan.needsNinja);
    EXPECT_TRUE(ninjaPlan.captureStdout);
    EXPECT_EQ(ninjaPlan.program, QStringLiteral("ninja"));
    EXPECT_EQ(ninjaPlan.arguments,
              (QStringList{QStringLiteral("-C"), buildDir, QStringLiteral("-t"),
                           QStringLiteral("compdb")}));
    EXPECT_EQ(ninjaPlan.outputPath,
              QDir(root).filePath(QStringLiteral("db/compile_commands.json")));

    // Nothing to generate from: a clear error instead of a broken command.
    const QTemporaryDir emptyDir;
    ASSERT_TRUE(emptyDir.isValid());
    const GenerationPlan noPlan =
        planGeneration(emptyDir.path(), Generator::Auto, QString(), QString(), {});
    EXPECT_FALSE(noPlan.error.isEmpty());
}

TEST(BuildBackendPlugins, CompileCommandsBackendOpensAndGeneratesThroughTheCommand)
{
    RecordingServices services;
    const QTemporaryDir configDir;
    ASSERT_TRUE(configDir.isValid());
    services.configRoot = configDir.path();

    QJsonObject values;
    values.insert(QStringLiteral("database.generator"), QStringLiteral("ninja"));
    values.insert(QStringLiteral("database.buildDir"), QStringLiteral("build"));
    saveSettings(services, QStringLiteral("compile-commands"), values);

    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(LIGHTCPP_BUILT_PLUGIN_DIR, &services).isEmpty());
    auto* backend = manager.backendFor(QStringLiteral("compile_commands.json"));
    ASSERT_NE(backend, nullptr) << "compile_commands.json backend not loaded";

    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    const QString root = projectDir.path();
    const QString databasePath =
        QDir(root).filePath(QStringLiteral("compile_commands.json"));
    ASSERT_TRUE(writeText(databasePath,
                          QStringLiteral("[{\"directory\":\"/p\",\"file\":\"/p/a.cpp\","
                                         "\"command\":\"c++ -c a.cpp\"},"
                                         "{\"directory\":\"/p\",\"file\":\"/p/b.cpp\","
                                         "\"command\":\"c++ -c b.cpp\"}]")));

    LightCpp::Plugin::ProjectSummary summary;
    QString error;
    ASSERT_TRUE(backend->openProject(databasePath, &summary, &error))
        << error.toStdString();
    EXPECT_TRUE(summary.formatName.contains(QStringLiteral("compile_commands")));
    EXPECT_EQ(summary.unitCount, 2);
    EXPECT_EQ(summary.buildUnitCount, 2);
    EXPECT_FALSE(summary.producesExecutable);
    EXPECT_TRUE(backend->buildSteps(requestFor(QStringLiteral("Debug"))).isEmpty());
    EXPECT_TRUE(backend->configureSteps(requestFor(QStringLiteral("Debug"))).isEmpty());

    const auto* command = commandFor(services, QStringLiteral("compileCommands.generate"));
    ASSERT_NE(command, nullptr) << "compileCommands.generate was not registered";
    ASSERT_TRUE(command->callback);

    // Generate through Ninja: stdout becomes the database at the output path.
    const QString buildDir = QDir(root).filePath(QStringLiteral("build"));
    ASSERT_TRUE(writeText(QDir(buildDir).filePath(QStringLiteral("build.ninja")),
                          QStringLiteral("rule cc\n  command = c++\n")));
    services.projectPath = root;
    services.nextResult.standardOutput =
        QByteArray("[{\"directory\":\"/p\",\"file\":\"/p/main.cpp\","
                   "\"command\":\"c++ -c main.cpp\"}]");
    services.nextResult.exitCode = 0;

    const QString generatedPath =
        QDir(root).filePath(QStringLiteral("generated/compile_commands.json"));
    QJsonObject regenerate;
    regenerate.insert(QStringLiteral("database.generator"), QStringLiteral("ninja"));
    regenerate.insert(QStringLiteral("database.buildDir"), QStringLiteral("build"));
    regenerate.insert(QStringLiteral("database.output"),
                      QStringLiteral("generated/compile_commands.json"));
    saveSettings(services, QStringLiteral("compile-commands"), regenerate);

    command->callback();
    ASSERT_EQ(services.processRequests.size(), 1);
    const auto& request = services.processRequests.first();
    EXPECT_EQ(request.program, QStringLiteral("ninja"));
    EXPECT_TRUE(containsSequence(request.arguments,
                                 {QStringLiteral("-C"), buildDir, QStringLiteral("-t"),
                                  QStringLiteral("compdb")}));
    EXPECT_EQ(request.workingDirectory, root);

    QFile generated(generatedPath);
    ASSERT_TRUE(generated.open(QIODevice::ReadOnly))
        << generatedPath.toStdString();
    const auto parsed =
        LightCpp::Plugins::CompileCommands::parseCompileDatabase(generated.readAll());
    EXPECT_TRUE(parsed.ok) << parsed.error.toStdString();
    EXPECT_EQ(parsed.entryCount, 1);
    EXPECT_TRUE(services.outputText.contains(QStringLiteral("(1 entries)")))
        << services.outputText.toStdString();
}

// ---------------------------------------------------------------------------
// 09 — custom command
// ---------------------------------------------------------------------------

TEST(BuildBackendPlugins, CustomCommandRunsTheConfiguredShellLine)
{
    RecordingServices services;
    const QTemporaryDir configDir;
    ASSERT_TRUE(configDir.isValid());
    services.configRoot = configDir.path();
    const QTemporaryDir projectDir;
    ASSERT_TRUE(projectDir.isValid());
    services.projectPath = projectDir.path();

    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(LIGHTCPP_BUILT_PLUGIN_DIR, &services).isEmpty());
    const auto* command = commandFor(services, QStringLiteral("customCommand.run"));
    ASSERT_NE(command, nullptr) << "customCommand.run was not registered";
    ASSERT_TRUE(command->callback);

    // No settings yet: the command reports what to configure and runs nothing.
    command->callback();
    EXPECT_TRUE(services.processRequests.isEmpty());
    EXPECT_TRUE(services.outputText.contains(QStringLiteral("No build command configured")));

    QJsonObject values;
    values.insert(QStringLiteral("command.build"),
                  QStringLiteral("echo one\necho two"));
    values.insert(QStringLiteral("command.timeoutSeconds"), QStringLiteral("30"));
    values.insert(QStringLiteral("command.env"), QStringLiteral("FOO=bar"));
    saveSettings(services, QStringLiteral("custom-command"), values);
    services.outputText.clear();
    services.nextResult.standardOutput = QByteArray("one\ntwo\n");
    services.nextResult.exitCode = 0;

    command->callback();
    ASSERT_EQ(services.processRequests.size(), 1);
    const auto& request = services.processRequests.first();
#ifdef Q_OS_WIN
    EXPECT_EQ(request.program, QStringLiteral("cmd.exe"));
    EXPECT_EQ(request.arguments.value(0), QStringLiteral("/c"));
    EXPECT_EQ(request.arguments.value(1), QStringLiteral("echo one && echo two"));
#else
    EXPECT_EQ(request.program, QStringLiteral("/bin/sh"));
    EXPECT_EQ(request.arguments.value(0), QStringLiteral("-c"));
    EXPECT_EQ(request.arguments.value(1), QStringLiteral("echo one\necho two"));
#endif
    EXPECT_EQ(request.workingDirectory, projectDir.path());
    EXPECT_EQ(request.timeoutMs, 30000);
    ASSERT_TRUE(request.environment.contains(
        qMakePair(QStringLiteral("FOO"), QStringLiteral("bar"))));
    EXPECT_TRUE(services.outputText.contains(QStringLiteral("echo one")));
    EXPECT_TRUE(services.outputText.contains(QStringLiteral("finished successfully")))
        << services.outputText.toStdString();
}

// ---------------------------------------------------------------------------
// 09 — Meson / Bazel / Ninja highlighters
// ---------------------------------------------------------------------------

TEST(BuildBackendPlugins, MesonBazelAndNinjaLanguagesAreHighlighted)
{
    RecordingServices services;
    LightCpp::Plugin::PluginManager manager;
    ASSERT_TRUE(manager.loadSharedPlugins(LIGHTCPP_BUILT_PLUGIN_DIR, &services).isEmpty());

    auto* meson = manager.highlighterFor(QStringLiteral("C:/p/meson.build"));
    ASSERT_NE(meson, nullptr) << "meson.build not claimed";
    EXPECT_EQ(meson->languageId(), QStringLiteral("meson"));
    EXPECT_EQ(meson->displayName(), QStringLiteral("Meson"));
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/meson_options.txt")), nullptr);
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/meson.options")), nullptr);

    auto* bazel = manager.highlighterFor(QStringLiteral("C:/p/BUILD"));
    ASSERT_NE(bazel, nullptr) << "BUILD not claimed";
    EXPECT_EQ(bazel->languageId(), QStringLiteral("starlark"));
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/BUILD.bazel")), nullptr);
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/pkg.rules.bzl")), nullptr);
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/WORKSPACE")), nullptr);
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/MODULE.bazel")), nullptr);

    auto* ninja = manager.highlighterFor(QStringLiteral("C:/p/build.ninja"));
    ASSERT_NE(ninja, nullptr) << "build.ninja not claimed";
    EXPECT_EQ(ninja->languageId(), QStringLiteral("ninja"));
    EXPECT_NE(manager.highlighterFor(QStringLiteral("C:/p/obj/foo.ninja")), nullptr);
}
