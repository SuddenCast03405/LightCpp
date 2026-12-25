// LESS 语言插件：认领 .less，主语言 lang-less，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules lessHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Less");
    rules.lineComment = QStringLiteral("//");
    rules.blockCommentStart = QStringLiteral("/*");
    rules.blockCommentEnd = QStringLiteral("*/");
    rules.keywords = {QStringLiteral("@import"), QStringLiteral("@media"),
                      QStringLiteral("@supports"), QStringLiteral("@keyframes"),
                      QStringLiteral("@charset"), QStringLiteral("@namespace"),
                      QStringLiteral("!important")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral(
        "#[0-9a-fA-F]{3,8}|\\b[0-9]+(\\.[0-9]+)?(px|em|rem|%|vh|vw|s|ms)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor lessDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "LessLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("less")};
    d.displayName = QStringLiteral("Less");
    d.languageId = QStringLiteral("less");
    d.serverId = QStringLiteral("less");
    d.serverProgram = QStringLiteral("vscode-css-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, lessHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::lessDescriptor;

class LessLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-less.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    LessLanguagePlugin() : SimpleLanguage(lessDescriptor()) {}
};

#include "less.moc"
