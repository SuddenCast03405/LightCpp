// JSON 语言插件：认领 .json / .jsonc，主语言 lang-json，附带基础语法高亮。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules jsonHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("JSON");
    // JSON 没有注释；.jsonc 里的注释交给纯文本，不猜。
    rules.keywords = {QStringLiteral("true"), QStringLiteral("false"),
                      QStringLiteral("null")};
    rules.stringDelimiters = {QStringLiteral("\"")};
    rules.numberPattern =
        QStringLiteral("-?\\b[0-9]+(\\.[0-9]+)?([eE][+-]?[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor jsonDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "JsonLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("json"), QStringLiteral("jsonc"),
                    QStringLiteral("jsonl"), QStringLiteral("ndjson")};
    d.displayName = QStringLiteral("JSON");
    d.languageId = QStringLiteral("json");
    d.serverId = QStringLiteral("vscode-json-language-server");
    d.settingsId = QStringLiteral("lang-json");
    d.serverProgram = QStringLiteral("vscode-json-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.languageIdForFile = [](const QString& path) {
        if (path.endsWith(QStringLiteral(".jsonc"), Qt::CaseInsensitive)) {
            return QStringLiteral("jsonc");
        }
        if (path.endsWith(QStringLiteral(".jsonl"), Qt::CaseInsensitive)
            || path.endsWith(QStringLiteral(".ndjson"), Qt::CaseInsensitive)) {
            return QStringLiteral("jsonl");
        }
        return QStringLiteral("json");
    };
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, jsonHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("json"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("json"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::jsonDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class JsonLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-json.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    JsonLanguagePlugin() : SimpleLanguage(jsonDescriptor()) {}
};

#include "json.moc"
