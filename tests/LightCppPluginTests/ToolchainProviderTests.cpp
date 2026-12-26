// ToolchainProviderTests — the manager's toolchain surface.
//
// The core does not know any compiler name or version string: those come
// from a loaded ToolchainProvider. These tests register an in-process
// provider (the same path the Lua host uses) and ask the manager the two
// questions MainWindow asks: "what settings pages are there?" and "what
// compiler is this path?".

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ToolchainProvider.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QHash>
#include <QObject>
#include <QTemporaryDir>

#include <memory>

namespace {

class SilentServices : public LightCpp::Plugin::IdeServices {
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

class FakeToolchainPlugin final
    : public QObject,
      public LightCpp::Plugin::Plugin,
      public LightCpp::Plugin::ToolchainProvider {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::ToolchainProvider)

public:
    QString name() const override { return QStringLiteral("fake-toolchain"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("tests"); }

    bool initialize(LightCpp::Plugin::IdeServices*) override { return true; }
    void shutdown() override {}

    QStringList languages() const override
    {
        return {QStringLiteral("lang-fake")};
    }

    QVector<LightCpp::Plugin::ToolCandidate> toolCandidates() const override
    {
        return {};
    }

    QVector<LightCpp::Plugin::ToolchainPreset> presets() const override
    {
        return {};
    }

    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = QStringLiteral("Fake");
        schema.fileName = QStringLiteral("settings.json");
        LightCpp::Plugin::PluginSettingGroup group;
        group.title = QStringLiteral("Compiler");
        LightCpp::Plugin::PluginSettingField field;
        field.key = QStringLiteral("compiler.path");
        field.label = QStringLiteral("Compiler path");
        field.kind = QStringLiteral("path");
        field.toolRole = QStringLiteral("g++");
        field.toolGroup = QStringLiteral("compiler");
        group.fields.append(field);
        schema.groups.append(group);
        return schema;
    }

    LightCpp::Plugin::CompilerInfo describeCompiler(
        const QString& path, const QString&) const override
    {
        LightCpp::Plugin::CompilerInfo info;
        info.path = path;
        info.name = QStringLiteral("FakeCC");
        info.version = QStringLiteral("1.2.3");
        info.abi = QStringLiteral("Itanium C++ ABI");
        info.target = QStringLiteral("x86_64-fake");
        return info;
    }
};

/// A settings-only plugin: it owns a page but contributes no toolchain.
class FakeSettingsPlugin final
    : public QObject,
      public LightCpp::Plugin::Plugin,
      public LightCpp::Plugin::SettingsSchemaProvider {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SettingsSchemaProvider)

public:
    QString name() const override { return QStringLiteral("fake-settings"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("tests"); }

    bool initialize(LightCpp::Plugin::IdeServices*) override { return true; }
    void shutdown() override {}

    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = QStringLiteral("Fake settings");
        schema.fileName = QStringLiteral("settings.json");
        LightCpp::Plugin::PluginSettingGroup group;
        group.title = QStringLiteral("General");
        LightCpp::Plugin::PluginSettingField field;
        field.key = QStringLiteral("flag");
        field.label = QStringLiteral("Flag");
        field.kind = QStringLiteral("bool");
        group.fields.append(field);
        schema.groups.append(group);
        return schema;
    }
};

}  // namespace

TEST(ToolchainProviders, ASettingsOnlyPluginContributesAPage)
{
    LightCpp::Plugin::PluginManager manager;
    SilentServices services;
    manager.registerPlugin(std::make_unique<FakeSettingsPlugin>(), &services,
                           QStringLiteral("fake-settings"));

    const auto schemas = manager.settingsSchemas();
    ASSERT_EQ(schemas.size(), 1);
    EXPECT_EQ(schemas.first().pluginId, QStringLiteral("fake-settings"));
    EXPECT_EQ(schemas.first().title, QStringLiteral("Fake settings"));
}

TEST(ToolchainProviders, ARegisteredProviderIsListed)
{
    LightCpp::Plugin::PluginManager manager;
    SilentServices services;
    manager.registerPlugin(std::make_unique<FakeToolchainPlugin>(), &services,
                           QStringLiteral("fake"));
    ASSERT_EQ(manager.toolchainProviders().size(), 1);
    EXPECT_EQ(manager.toolchainProviders().first()->languages(),
              QStringList{QStringLiteral("lang-fake")});
}

TEST(ToolchainProviders, SettingsSchemasCarryThePluginIdFromThePlugin)
{
    LightCpp::Plugin::PluginManager manager;
    SilentServices services;
    manager.registerPlugin(std::make_unique<FakeToolchainPlugin>(), &services,
                           QStringLiteral("fake"));

    const QList<LightCpp::Plugin::PluginSettingsSchema> schemas =
        manager.settingsSchemas();
    ASSERT_EQ(schemas.size(), 1);
    EXPECT_EQ(schemas.first().pluginId, QStringLiteral("fake"));
    EXPECT_EQ(schemas.first().title, QStringLiteral("Fake"));
    ASSERT_EQ(schemas.first().groups.size(), 1);
    ASSERT_EQ(schemas.first().groups.first().fields.size(), 1);
    EXPECT_EQ(schemas.first().groups.first().fields.first().toolRole,
              QStringLiteral("g++"));
}

TEST(ToolchainProviders, DescribeCompilerComesFromThePlugin)
{
    LightCpp::Plugin::PluginManager manager;
    SilentServices services;
    manager.registerPlugin(std::make_unique<FakeToolchainPlugin>(), &services,
                           QStringLiteral("fake"));

    const LightCpp::Plugin::CompilerInfo info =
        manager.describeCompiler(QStringLiteral("/usr/bin/g++"),
                                 QStringLiteral("gcc"));
    EXPECT_EQ(info.name, QStringLiteral("FakeCC"));
    EXPECT_EQ(info.version, QStringLiteral("1.2.3"));
    EXPECT_EQ(info.abi, QStringLiteral("Itanium C++ ABI"));
    EXPECT_EQ(info.target, QStringLiteral("x86_64-fake"));
    EXPECT_EQ(info.path, QStringLiteral("/usr/bin/g++"));
}

TEST(ToolchainProviders, NoProviderMeansNoInventedCompilerFacts)
{
    LightCpp::Plugin::PluginManager manager;
    const LightCpp::Plugin::CompilerInfo info =
        manager.describeCompiler(QStringLiteral("/usr/bin/g++"),
                                 QStringLiteral("gcc"));
    EXPECT_TRUE(info.isEmpty());
    EXPECT_TRUE(manager.settingsSchemas().isEmpty());
}

TEST(ToolchainProviders, ShutdownDropsTheToolchainList)
{
    LightCpp::Plugin::PluginManager manager;
    SilentServices services;
    manager.registerPlugin(std::make_unique<FakeToolchainPlugin>(), &services,
                           QStringLiteral("fake"));
    ASSERT_EQ(manager.toolchainProviders().size(), 1);
    manager.shutdownPlugins();
    EXPECT_TRUE(manager.toolchainProviders().isEmpty());
}

#ifdef LIGHTCPP_BUILT_PLUGIN_DIR
TEST(ToolchainProviders, RealCppToolchainPluginLoadsUnderItsManifestId)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QDir sourceDir(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR));
    const QStringList candidates =
        sourceDir.entryList({QStringLiteral("*CppToolchainPlugin*")},
                            QDir::Files);
    if (candidates.isEmpty()) {
        GTEST_SKIP() << "CppToolchainPlugin was not built in "
                     << LIGHTCPP_BUILT_PLUGIN_DIR;
    }
    // cpp-toolchain hard-depends on cpp-base, and the loader refuses a
    // plugin whose dependency is missing; stage the dependency too.
    const QStringList baseCandidates =
        sourceDir.entryList({QStringLiteral("*CppBasePlugin*")}, QDir::Files);
    ASSERT_FALSE(baseCandidates.isEmpty())
        << "CppBasePlugin was not built in " << LIGHTCPP_BUILT_PLUGIN_DIR;
    for (const QString& name : candidates + baseCandidates) {
        ASSERT_TRUE(QFile::copy(sourceDir.filePath(name),
                                dir.filePath(name)));
    }

    LightCpp::Plugin::PluginManager manager;
    SilentServices services;
    manager.loadSharedPlugins(dir.path(), &services);
    ASSERT_EQ(manager.toolchainProviders().size(), 1);

    const QList<LightCpp::Plugin::PluginSettingsSchema> schemas =
        manager.settingsSchemas();
    ASSERT_EQ(schemas.size(), 1);
    EXPECT_EQ(schemas.first().pluginId, QStringLiteral("cpp-toolchain"));
    EXPECT_EQ(schemas.first().replaces,
              QStringLiteral("general.languageServices"));

    // The core reads these by meaning; the plugin's key names are its own.
    QHash<QString, QString> semantics;
    for (const LightCpp::Plugin::PluginSettingGroup& group :
         schemas.first().groups) {
        for (const LightCpp::Plugin::PluginSettingField& field : group.fields) {
            if (!field.semantic.isEmpty()) {
                semantics.insert(field.semantic, field.key);
            }
        }
    }
    EXPECT_TRUE(semantics.contains(
        QString::fromLatin1(LightCpp::Plugin::Semantics::LanguageServerEnabled)));
    EXPECT_TRUE(semantics.contains(
        QString::fromLatin1(LightCpp::Plugin::Semantics::LanguageServerBackend)));
    EXPECT_TRUE(semantics.contains(
        QString::fromLatin1(LightCpp::Plugin::Semantics::LanguageServerTidy)));
    EXPECT_TRUE(semantics.contains(
        QString::fromLatin1(LightCpp::Plugin::Semantics::FormatterOnSave)));

    const LightCpp::Plugin::CompilerInfo info =
        manager.describeCompiler(QString(), QStringLiteral("gcc"));
    EXPECT_FALSE(info.isEmpty());
    EXPECT_EQ(info.abi, QStringLiteral("Itanium C++ ABI"));

    // The same plugin owns the C++ "Create Project" entries. The host writes
    // the files, so the templates are plain data and can be checked here.
    ASSERT_EQ(manager.projectTemplateProviders().size(), 1);
    const auto* templates = manager.projectTemplateProviders().first();
    EXPECT_TRUE(templates->languages().contains(QStringLiteral("lang-cpp")));
    const auto definitions = templates->templates();
    ASSERT_GE(definitions.size(), 2);
    for (const LightCpp::Plugin::ProjectTemplateDefinition& definition :
         definitions) {
        EXPECT_FALSE(definition.name.isEmpty());
        EXPECT_EQ(definition.projectDescriptor, QStringLiteral("CMakeLists.txt"));
        EXPECT_FALSE(definition.files.isEmpty());
        bool hasDescriptor = false;
        for (const LightCpp::Plugin::ProjectTemplateFile& file :
             definition.files) {
            EXPECT_FALSE(file.relativePath.isEmpty());
            EXPECT_FALSE(QDir::isAbsolutePath(file.relativePath));
            hasDescriptor = hasDescriptor
                || file.relativePath == definition.projectDescriptor;
        }
        EXPECT_TRUE(hasDescriptor);
    }
}
#endif

#include "ToolchainProviderTests.moc"
