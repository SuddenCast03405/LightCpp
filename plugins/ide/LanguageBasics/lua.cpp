// Lua 语言插件：认领 .lua，主语言 lang-lua，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules luaHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Lua");
    rules.lineComment = QStringLiteral("--");
    rules.blockCommentStart = QStringLiteral("--[[");
    rules.blockCommentEnd = QStringLiteral("]]");
    rules.keywords = {QStringLiteral("and"), QStringLiteral("break"),
                      QStringLiteral("do"), QStringLiteral("else"),
                      QStringLiteral("elseif"), QStringLiteral("end"),
                      QStringLiteral("false"), QStringLiteral("for"),
                      QStringLiteral("function"), QStringLiteral("goto"),
                      QStringLiteral("if"), QStringLiteral("in"),
                      QStringLiteral("local"), QStringLiteral("nil"),
                      QStringLiteral("not"), QStringLiteral("or"),
                      QStringLiteral("repeat"), QStringLiteral("return"),
                      QStringLiteral("then"), QStringLiteral("true"),
                      QStringLiteral("until"), QStringLiteral("while")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor luaDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "LuaLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("lua")};
    d.displayName = QStringLiteral("Lua");
    d.languageId = QStringLiteral("lua");
    d.serverId = QStringLiteral("lua");
    d.serverProgram = QStringLiteral("lua-language-server");
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, luaHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::luaDescriptor;

class LuaLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-lua.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    LuaLanguagePlugin() : SimpleLanguage(luaDescriptor()) {}
};

#include "lua.moc"
