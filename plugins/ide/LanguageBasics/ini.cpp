// INI 语言插件：认领 .ini / .cfg / .conf / .properties 与 .editorconfig，
// 主语言 lang-ini，附带基础语法高亮与 ini-language-server 启动描述。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

#include <QFileInfo>

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules iniHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("INI");
    // `;` and `#` start a comment in INI-family formats (.editorconfig uses
    // `#` and `;`); SimpleHighlighter takes one line comment marker.
    rules.lineComment = QStringLiteral(";");
    rules.keywords = {QStringLiteral("true"), QStringLiteral("false"),
                      QStringLiteral("yes"), QStringLiteral("no"),
                      QStringLiteral("on"), QStringLiteral("off")};
    rules.stringDelimiters = {QStringLiteral("\""), QStringLiteral("'")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor iniDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "IniLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("ini"), QStringLiteral("cfg"),
                    QStringLiteral("conf"), QStringLiteral("properties")};
    d.extraPatterns = {QStringLiteral(".editorconfig")};
    d.displayName = QStringLiteral("INI");
    d.languageId = QStringLiteral("ini");
    d.serverId = QStringLiteral("ini-language-server");
    d.serverProgram = QStringLiteral("ini-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.languageIdForFile = [](const QString& path) {
        const QString name = QFileInfo(path).fileName();
        if (name.compare(QStringLiteral(".editorconfig"),
                         Qt::CaseInsensitive) == 0) {
            return QStringLiteral("editorconfig");
        }
        if (path.endsWith(QStringLiteral(".properties"), Qt::CaseInsensitive)) {
            return QStringLiteral("properties");
        }
        return QStringLiteral("ini");
    };
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, iniHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::iniDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class IniLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-ini.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::SyntaxHighlighterProvider
                 LightCpp::Plugin::LanguageServerProvider)
public:
    IniLanguagePlugin() : SimpleLanguage(iniDescriptor()) {}
};

#include "ini.moc"
