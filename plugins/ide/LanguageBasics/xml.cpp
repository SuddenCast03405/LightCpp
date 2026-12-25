// XML 语言插件：认领 .xml，主语言 lang-xml，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules xmlHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("XML");
    rules.blockCommentStart = QStringLiteral("<!--");
    rules.blockCommentEnd = QStringLiteral("-->");
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor xmlDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "XmlLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("xml"), QStringLiteral("xsd"),
                    QStringLiteral("xsl"), QStringLiteral("xslt"),
                    QStringLiteral("svg")};
    d.displayName = QStringLiteral("XML");
    d.languageId = QStringLiteral("xml");
    d.serverId = QStringLiteral("xml");
    d.serverProgram = QStringLiteral("lemminx");
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, xmlHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::xmlDescriptor;

class XmlLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-xml.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    XmlLanguagePlugin() : SimpleLanguage(xmlDescriptor()) {}
};

#include "xml.moc"
