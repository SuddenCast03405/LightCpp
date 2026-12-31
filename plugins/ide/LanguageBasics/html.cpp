// HTML 语言插件：认领 .html / .htm，主语言 lang-html，附带基础语法高亮。
// 标签名全部小写进词表，匹配时忽略大小写，所以 <DIV> 与 <div> 同色。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules htmlHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("HTML");
    rules.blockCommentStart = QStringLiteral("<!--");
    rules.blockCommentEnd = QStringLiteral("-->");
    rules.stringDelimiters = {QStringLiteral("\""), QStringLiteral("'")};
    rules.keywords = {
        QStringLiteral("html"),     QStringLiteral("head"),
        QStringLiteral("body"),     QStringLiteral("div"),
        QStringLiteral("span"),     QStringLiteral("a"),
        QStringLiteral("p"),        QStringLiteral("script"),
        QStringLiteral("style"),    QStringLiteral("link"),
        QStringLiteral("meta"),     QStringLiteral("title"),
        QStringLiteral("header"),   QStringLiteral("footer"),
        QStringLiteral("section"),  QStringLiteral("article"),
        QStringLiteral("nav"),      QStringLiteral("ul"),
        QStringLiteral("li"),       QStringLiteral("table"),
        QStringLiteral("tr"),       QStringLiteral("td"),
        QStringLiteral("th"),       QStringLiteral("form"),
        QStringLiteral("input"),    QStringLiteral("button"),
        QStringLiteral("img"),      QStringLiteral("svg"),
        QStringLiteral("pre"),      QStringLiteral("code"),
        QStringLiteral("h1"),       QStringLiteral("h2"),
        QStringLiteral("h3"),       QStringLiteral("h4"),
        QStringLiteral("h5"),       QStringLiteral("h6"),
    };
    rules.caseInsensitiveKeywords = true;
    rules.numberPattern = QStringLiteral("#[0-9a-fA-F]{3,8}");
    return rules;
}

}  // namespace

LanguageDescriptor htmlDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "HtmlLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("html"), QStringLiteral("htm")};
    d.displayName = QStringLiteral("HTML");
    d.languageId = QStringLiteral("html");
    d.serverId = QStringLiteral("vscode-html-language-server");
    d.settingsId = QStringLiteral("lang-html");
    d.serverProgram = QStringLiteral("vscode-html-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, htmlHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("html"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("html"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::htmlDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class HtmlLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-html.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    HtmlLanguagePlugin() : SimpleLanguage(htmlDescriptor()) {}
};

#include "html.moc"
