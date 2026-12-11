// JSON 语言插件：认领 .json / .jsonc，主语言 lang-json，附带基础语法高亮。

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
    d.languages = {QStringLiteral("lang-json")};
    d.primaryLanguage = QStringLiteral("lang-json");
    d.extensions = {QStringLiteral("json"), QStringLiteral("jsonc")};
    d.displayName = QStringLiteral("JSON");
    d.languageId = QStringLiteral("json");
    d.highlighter = [](QTextDocument* document)
        -> LightCpp::Plugin::LanguageHighlighter* {
        return new SimpleHighlighter(document, jsonHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::jsonDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class JsonLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-json.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)
public:
    JsonLanguagePlugin() : SimpleLanguage(jsonDescriptor()) {}
};

#include "json.moc"
