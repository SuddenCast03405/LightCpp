// Makefile 语言插件：认领 .mk / .make，主语言 lang-makefile，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules makefileHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Makefile");
    rules.lineComment = QStringLiteral("#");
    rules.keywords = {QStringLiteral("include"), QStringLiteral("ifdef"),
                      QStringLiteral("ifndef"), QStringLiteral("ifeq"),
                      QStringLiteral("ifneq"), QStringLiteral("else"),
                      QStringLiteral("endif"), QStringLiteral(".PHONY"),
                      QStringLiteral(".SUFFIXES")};
    rules.stringDelimiters = {QStringLiteral("\"")};
    return rules;
}

}  // namespace

LanguageDescriptor makefileDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "MakefileLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("mk"), QStringLiteral("make")};
    d.displayName = QStringLiteral("Makefile");
    d.languageId = QStringLiteral("makefile");
    d.serverId = QStringLiteral("makefile");
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, makefileHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::makefileDescriptor;

class MakefileLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-makefile.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    MakefileLanguagePlugin() : SimpleLanguage(makefileDescriptor()) {}
};

#include "makefile.moc"
