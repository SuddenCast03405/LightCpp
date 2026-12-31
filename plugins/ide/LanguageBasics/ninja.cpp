// Ninja 语言插件：认领 .ninja 及 build.ninja，主语言 ninja，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules ninjaHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Ninja");
    rules.lineComment = QStringLiteral("#");
    rules.keywords = {
        QStringLiteral("rule"), QStringLiteral("build"),
        QStringLiteral("default"), QStringLiteral("include"),
        QStringLiteral("subninja"), QStringLiteral("pool"),
        QStringLiteral("command"), QStringLiteral("description"),
        QStringLiteral("depfile"), QStringLiteral("deps"),
        QStringLiteral("generator"), QStringLiteral("restat"),
        QStringLiteral("rspfile"), QStringLiteral("rspfile_content"),
        QStringLiteral("pool"), QStringLiteral("depth"),
        QStringLiteral("console"), QStringLiteral("phony"),
        QStringLiteral("order_only"), QStringLiteral("implicit"),
        QStringLiteral("implicit_output")};
    rules.stringDelimiters = {QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor ninjaDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "NinjaLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("ninja")};
    d.displayName = QStringLiteral("Ninja");
    d.languageId = QStringLiteral("ninja");
    d.serverId = QStringLiteral("ninja");
    d.extraPatterns = {QStringLiteral("build.ninja")};
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, ninjaHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::ninjaDescriptor;

class NinjaLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-ninja.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    NinjaLanguagePlugin() : SimpleLanguage(ninjaDescriptor()) {}
};

#include "ninja.moc"
