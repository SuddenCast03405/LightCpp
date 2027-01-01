// YAML 语言插件：认领 .yaml / .yml，主语言 lang-yaml，附带基础语法高亮。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules yamlHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("YAML");
    rules.lineComment = QStringLiteral("#");
    rules.keywords = {QStringLiteral("true"),  QStringLiteral("false"),
                      QStringLiteral("null"),  QStringLiteral("yes"),
                      QStringLiteral("no"),    QStringLiteral("on"),
                      QStringLiteral("off")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor yamlDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "YamlLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("yaml"), QStringLiteral("yml")};
    d.displayName = QStringLiteral("YAML");
    d.languageId = QStringLiteral("yaml");
    d.serverId = QStringLiteral("yaml-language-server");
    d.settingsId = QStringLiteral("lang-yaml");
    d.serverProgram = QStringLiteral("yaml-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, yamlHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("yaml"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("yaml"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::yamlDescriptor;

class YamlLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-yaml.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    YamlLanguagePlugin() : SimpleLanguage(yamlDescriptor()) {}
};

#include "yaml.moc"
