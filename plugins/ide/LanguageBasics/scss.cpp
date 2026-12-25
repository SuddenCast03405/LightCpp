// SCSS 语言插件：认领 .scss，主语言 lang-scss，附带基础语法高亮。
// CSS 插件只认 .css；SCSS/LESS 在 manifests/css 里声明为独立语言，这里
// 各给一个独立条目，状态栏的文件类型下拉才有一个可读的“SCSS”项。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules scssHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("SCSS");
    rules.lineComment = QStringLiteral("//");
    rules.blockCommentStart = QStringLiteral("/*");
    rules.blockCommentEnd = QStringLiteral("*/");
    rules.keywords = {QStringLiteral("@use"), QStringLiteral("@forward"),
                      QStringLiteral("@import"), QStringLiteral("@mixin"),
                      QStringLiteral("@include"), QStringLiteral("@extend"),
                      QStringLiteral("@function"), QStringLiteral("@return"),
                      QStringLiteral("@if"), QStringLiteral("@else"),
                      QStringLiteral("@each"), QStringLiteral("@for"),
                      QStringLiteral("@while"), QStringLiteral("@media"),
                      QStringLiteral("@supports"), QStringLiteral("!default"),
                      QStringLiteral("!global")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral(
        "#[0-9a-fA-F]{3,8}|\\b[0-9]+(\\.[0-9]+)?(px|em|rem|%|vh|vw|s|ms)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor scssDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "ScssLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("scss")};
    d.displayName = QStringLiteral("SCSS");
    d.languageId = QStringLiteral("scss");
    d.serverId = QStringLiteral("scss");
    d.serverProgram = QStringLiteral("vscode-css-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, scssHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::scssDescriptor;

class ScssLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-scss.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    ScssLanguagePlugin() : SimpleLanguage(scssDescriptor()) {}
};

#include "scss.moc"
