// Tests for schema binding and the formatter command lines the small
// language plugins hand the host.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QTemporaryDir>

#include "LanguageSchemaSupport.hpp"
#include "SimpleLanguage.hpp"

namespace Basics = LightCpp::Plugins::Basics;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

Basics::LanguageDescriptor prettierDescriptor()
{
    Basics::LanguageDescriptor descriptor;
    descriptor.pluginName = "TestLanguage";
    descriptor.version = "1.0.0";
    descriptor.extensions = {QStringLiteral("json")};
    descriptor.displayName = QStringLiteral("JSON");
    descriptor.languageId = QStringLiteral("json");
    descriptor.formatterProgram = QStringLiteral("prettier");
    descriptor.formatterBufferArgs = {QStringLiteral("--stdin-filepath"),
                                      QStringLiteral("{file}")};
    descriptor.formatterFileArgs = {QStringLiteral("--write"),
                                    QStringLiteral("{file}")};
    return descriptor;
}

}  // namespace

TEST(LanguageSchemaSupport, FindsASiblingSchema)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("config.json"));
    const QString schema = dir.filePath(QStringLiteral("config.schema.json"));
    writeFile(file, "{}");
    writeFile(schema, "{}");
    const Basics::SchemaBinding binding = Basics::findSchema(
        file, dir.path(), QStringLiteral("json"));
    ASSERT_TRUE(binding.isValid());
    EXPECT_EQ(binding.source, QStringLiteral("conventional"));
    EXPECT_EQ(binding.schema, QFileInfo(schema).absoluteFilePath());
}

TEST(LanguageSchemaSupport, ReadsJsonSchemasFromVscodeSettings)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("data/items.json"));
    const QString schema = dir.filePath(QStringLiteral("schemas/items.json"));
    writeFile(file, "[]");
    writeFile(schema, "{}");
    writeFile(dir.filePath(QStringLiteral(".vscode/settings.json")),
              R"({"json.schemas":[{"fileMatch":["*.json"],"url":"./schemas/items.json"}]})");
    const Basics::SchemaBinding binding = Basics::findSchema(
        file, dir.path(), QStringLiteral("json"));
    ASSERT_TRUE(binding.isValid());
    EXPECT_EQ(binding.source, QStringLiteral("settings"));
    EXPECT_EQ(binding.schema, QFileInfo(schema).absoluteFilePath());
}

TEST(LanguageSchemaSupport, ReadsYamlSchemaMapping)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("ci.yml"));
    const QString schema = dir.filePath(QStringLiteral("ci.schema.json"));
    writeFile(file, "a: 1\n");
    writeFile(schema, "{}");
    writeFile(dir.filePath(QStringLiteral(".vscode/settings.json")),
              R"({"yaml.schemas":{"./ci.schema.json":["*.yml"]}})");
    const Basics::SchemaBinding binding = Basics::findSchema(
        file, dir.path(), QStringLiteral("yaml"));
    ASSERT_TRUE(binding.isValid());
    EXPECT_EQ(binding.schema, QFileInfo(schema).absoluteFilePath());
}

TEST(LanguageSchemaSupport, SettingsNameTheServerKeys)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("config.json"));
    writeFile(file, "{}");
    writeFile(dir.filePath(QStringLiteral("config.schema.json")), "{}");
    const QJsonObject settings = Basics::schemaSettings(
        file, dir.path(), QStringLiteral("json"));
    ASSERT_TRUE(settings.contains(QStringLiteral("json")));
    const QJsonObject json = settings.value(QStringLiteral("json")).toObject();
    EXPECT_TRUE(json.contains(QStringLiteral("schemas")));
}

TEST(LanguageBasicsFormatter, BufferArgumentsUseTheFilePath)
{
    Basics::SimpleLanguage language(prettierDescriptor());
    LightCpp::Plugin::FormatOptions options;
    const LightCpp::Plugin::FormatCommand command = language.commandForBuffer(
        QStringLiteral("/tmp/a.json"), options);
    EXPECT_EQ(command.program, QStringLiteral("prettier"));
    EXPECT_EQ(command.arguments,
              (QStringList{QStringLiteral("--stdin-filepath"),
                           QStringLiteral("/tmp/a.json")}));
}

TEST(LanguageBasicsFormatter, FileArgumentsReplaceThePlaceholder)
{
    Basics::SimpleLanguage language(prettierDescriptor());
    LightCpp::Plugin::FormatOptions options;
    const LightCpp::Plugin::FormatCommand command = language.commandForFile(
        QStringLiteral("/tmp/a.json"), options);
    EXPECT_EQ(command.arguments,
              (QStringList{QStringLiteral("--write"),
                           QStringLiteral("/tmp/a.json")}));
}

TEST(LanguageBasicsFormatter, ExplicitToolPathWins)
{
    Basics::SimpleLanguage language(prettierDescriptor());
    LightCpp::Plugin::FormatOptions options;
    options.toolPath = QStringLiteral("/opt/bin/prettier");
    EXPECT_EQ(language.commandForBuffer(QStringLiteral("/tmp/a.json"), options)
                  .program,
              QStringLiteral("/opt/bin/prettier"));
}
