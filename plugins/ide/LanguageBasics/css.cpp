// CSS 语言插件：认领 .css，主语言 lang-css，附带基础语法高亮。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules cssHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("CSS");
    rules.blockCommentStart = QStringLiteral("/*");
    rules.blockCommentEnd = QStringLiteral("*/");
    rules.keywords = {QStringLiteral("@media"), QStringLiteral("@import"),
                      QStringLiteral("@supports"), QStringLiteral("@keyframes"),
                      QStringLiteral("!important")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    // 颜色（#fff / #a1b2c3）和带单位的长度放在一条正则里，都按数字着色。
    rules.numberPattern = QStringLiteral(
        "#[0-9a-fA-F]{3,8}|\\b[0-9]+(\\.[0-9]+)?(px|em|rem|%|vh|vw|s|ms)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor cssDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "CssLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("css")};
    d.displayName = QStringLiteral("CSS");
    d.languageId = QStringLiteral("css");
    d.serverId = QStringLiteral("vscode-css-language-server");
    d.settingsId = QStringLiteral("lang-css");
    d.serverProgram = QStringLiteral("vscode-css-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, cssHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("css"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("css"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::cssDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class CssLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-css.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    CssLanguagePlugin() : SimpleLanguage(cssDescriptor()) {}
};

#include "css.moc"
