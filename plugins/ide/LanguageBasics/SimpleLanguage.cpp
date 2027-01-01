#include "SimpleLanguage.hpp"

#include "LanguageToolSettings.hpp"
#include "PluginSupport.hpp"
#include "SimpleHighlighter.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSyntaxHighlighter>
#include <QTextDocument>

#include <utility>

namespace LightCpp::Plugins::Basics {

SimpleLanguage::SimpleLanguage(LanguageDescriptor descriptor)
    : descriptor_(std::move(descriptor)),
      formatter_(
          descriptor_.languageId, descriptor_.formatters,
          // Read when a command is built, not now: the settings file may be
          // edited while the IDE runs, and initialize() has not run yet.
          [this] {
              return LightCpp::Plugins::Support::loadLanguageToolSettings(
                         services_, settingsId())
                  .formatter;
          }),
      diagnostics_(descriptor_.languageId, descriptor_.diagnostics)
{
}

bool SimpleLanguage::initialize(LightCpp::Plugin::IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral("%1 ready (%2).")
                           .arg(descriptor_.displayName,
                                descriptor_.extensions.join(QLatin1Char(' '))));
    }
    return true;
}

QString SimpleLanguage::displayName() const
{
    // Keep the literals visible to lupdate; language names stay unchanged in
    // most locales, but the entries must exist so the UI never falls back to
    // an ambiguous dynamic translation.
    const QString& name = descriptor_.displayName;
    if (name == QLatin1String("Assembly")) {
        return tr("Assembly");
    }
    if (name == QLatin1String("JSON")) {
        return tr("JSON");
    }
    if (name == QLatin1String("YAML")) {
        return tr("YAML");
    }
    if (name == QLatin1String("CSS")) {
        return tr("CSS");
    }
    if (name == QLatin1String("HTML")) {
        return tr("HTML");
    }
    if (name == QLatin1String("JavaScript")) {
        return tr("JavaScript");
    }
    if (name == QLatin1String("TypeScript")) {
        return tr("TypeScript");
    }
    if (name == QLatin1String("Java")) {
        return tr("Java");
    }
    if (name == QLatin1String("INI")) {
        return tr("INI");
    }
    if (name == QLatin1String("Python")) {
        return tr("Python");
    }
    if (name == QLatin1String("Go")) {
        return tr("Go");
    }
    if (name == QLatin1String("Rust")) {
        return tr("Rust");
    }
    if (name == QLatin1String("Zig")) {
        return tr("Zig");
    }
    return name;
}

QString SimpleLanguage::displayNameForFile(const QString& path) const
{
    Q_UNUSED(path);
    // Every extension of one language shares its display name; returning an
    // uppercased suffix for secondary extensions made the file-type picker
    // show the same language under several names.
    return displayName();
}

QStringList SimpleLanguage::filePatterns() const
{
    QStringList patterns;
    patterns.reserve(descriptor_.extensions.size());
    for (const QString& extension : descriptor_.extensions) {
        patterns.append(QStringLiteral("*.") + extension);
    }
    patterns.append(descriptor_.extraPatterns);
    return patterns;
}

QSyntaxHighlighter*
SimpleLanguage::createHighlighter(QTextDocument* document) const
{
    if (document == nullptr || !descriptor_.highlighter) {
        return nullptr;
    }
    return descriptor_.highlighter(document);
}

bool SimpleLanguage::isAvailable() const
{
    if (descriptor_.serverProgram.isEmpty()) {
        return false;
    }
    // The configured path from this plugin's page wins over PATH, exactly as
    // launch() uses it; an unavailable configured path reports the server as
    // missing instead of silently starting another copy.
    const LightCpp::Plugins::Support::LanguageToolSettings tool =
        LightCpp::Plugins::Support::loadLanguageToolSettings(services_, settingsId());
    return LightCpp::Plugins::Support::configuredToolAvailable(
        tool.languageServer, {descriptor_.serverProgram});
}

LightCpp::Plugin::PluginSettingsSchema SimpleLanguage::settingsSchema() const
{
    LightCpp::Plugin::PluginSettingsSchema schema;
    if (descriptor_.serverProgram.isEmpty()) {
        return schema;
    }
    schema.title = tr("%1 Tools").arg(displayName());
    schema.category = tr("Languages");
    schema.order = 200;
    schema.fileName = QStringLiteral("settings.json");

    LightCpp::Plugin::PluginSettingGroup tools;
    tools.title = tr("Tools");
    tools.description = tr(
        "The language server this plugin starts. Empty means the plugin "
        "resolves the tool from PATH.");
    tools.fields = {Support::pathField(
        Support::ToolKeys::LanguageServer,
        tr("Language server (%1)").arg(descriptor_.serverProgram),
        tr("Executable of the language server; empty = PATH"))};
    if (!descriptor_.formatters.isEmpty()) {
        tools.fields.append(Support::pathField(
            Support::ToolKeys::Formatter,
            tr("Formatter (%1)").arg(descriptor_.formatters.first().id),
            tr("Executable used by Format Document; empty = PATH")));
    }
    schema.groups.append(tools);

    LightCpp::Plugin::PluginSettingGroup server;
    server.title = tr("Language server");
    server.description = tr(
        "Arguments appended to the language-server command line, one per "
        "line.");
    server.fields = {Support::multilineField(
        Support::ToolKeys::ServerArgs, tr("Extra arguments"), QString(),
        tr("One argument per line"), QStringLiteral("--stdio"))};
    schema.groups.append(server);
    return schema;
}

LightCpp::Plugin::LanguageServerLaunch SimpleLanguage::launch(
    const LightCpp::Plugin::LanguageServerContext& context) const
{
    const LightCpp::Plugins::Support::LanguageToolSettings tool =
        LightCpp::Plugins::Support::loadLanguageToolSettings(services_, settingsId());
    LightCpp::Plugin::LanguageServerLaunch result;
    result.id = id();
    // Only the C/C++ engines accept a host-configured executable path; every
    // other language resolves its own server. Using context.toolPath here is
    // what let clangd be launched for Python/JSON/YAML files.
    result.program =
        LightCpp::Plugins::Support::resolveTool(
            tool.languageServer, {descriptor_.serverProgram});
    result.arguments = descriptor_.serverArguments + tool.serverArgs;
    result.settings = context.settings;
    result.languageId = descriptor_.languageIdForFile
                            ? descriptor_.languageIdForFile(context.filePath)
                            : descriptor_.languageId;
    if (result.languageId.isEmpty()) {
        result.languageId = descriptor_.languageId;
    }

    // Eclipse JDT LS insists on a workspace directory. The host gives every
    // plugin a scratch directory precisely so a server's state does not land
    // in the user's source tree.
    if ((result.id == QStringLiteral("jdtls")
         || descriptor_.serverProgram == QStringLiteral("jdtls"))
        && !context.scratchDirectory.isEmpty()) {
        const QString dataDir =
            QDir(context.scratchDirectory).filePath(QStringLiteral("jdtls-workspace"));
        QDir().mkpath(dataDir);
        result.arguments << QStringLiteral("-data") << dataDir;
    }
    return result;
}

bool SimpleLanguage::isAvailable(
    const LightCpp::Plugin::FormatOptions& options) const
{
    return formatter_.isAvailable(options);
}

LightCpp::Plugin::FormatCommand SimpleLanguage::commandForBuffer(
    const QString& filePath,
    const LightCpp::Plugin::FormatOptions& options) const
{
    return formatter_.commandForBuffer(filePath, options);
}

LightCpp::Plugin::FormatCommand SimpleLanguage::commandForFile(
    const QString& filePath,
    const LightCpp::Plugin::FormatOptions& options) const
{
    return formatter_.commandForFile(filePath, options);
}

bool SimpleLanguage::supportsFormatOnSave() const
{
    return formatter_.supportsFormatOnSave();
}

bool SimpleLanguage::parseLine(const QString& line,
                               LightCpp::Plugin::PluginDiagnostic* out) const
{
    return diagnostics_.parseLine(line, out);
}

}  // namespace LightCpp::Plugins::Basics
