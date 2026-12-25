// Markdown 语言插件：认领 .md / .markdown，主语言 lang-markdown，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules markdownHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Markdown");
    // Only a short atom list is worth colouring with the generic highlighter:
    // headings, emphasis and code spans are structural, not words.
    rules.stringDelimiters = {QStringLiteral("`")};
    return rules;
}

}  // namespace

LanguageDescriptor markdownDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "MarkdownLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("md"), QStringLiteral("markdown")};
    d.displayName = QStringLiteral("Markdown");
    d.languageId = QStringLiteral("markdown");
    d.serverId = QStringLiteral("markdown");
    d.serverProgram = QStringLiteral("marksman");
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, markdownHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::markdownDescriptor;

class MarkdownLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-markdown.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    MarkdownLanguagePlugin() : SimpleLanguage(markdownDescriptor()) {}
};

#include "markdown.moc"
