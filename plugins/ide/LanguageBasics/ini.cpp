// INI 语言插件：认领 .ini / .properties / .editorconfig，主语言 lang-ini，附带基础语法高亮。
// 与 manifests/ini 声明的语言对应（ini / properties / editorconfig）。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules iniHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("INI");
    // `;` and `#` start a comment in INI-family formats (.editorconfig uses
    // `#` and `;`); the highlighter takes one line comment marker, so `#`
    // is the marker here and `;` is treated as plain text.
    rules.lineComment = QStringLiteral("#");
    rules.stringDelimiters = {QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor iniDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "IniLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("ini"), QStringLiteral("properties"),
                    QStringLiteral("editorconfig")};
    d.displayName = QStringLiteral("INI");
    d.languageId = QStringLiteral("ini");
    d.serverId = QStringLiteral("ini");
    d.serverProgram = QStringLiteral("ini-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.languageIdForFile = [](const QString& path) {
        if (path.endsWith(QStringLiteral(".properties"), Qt::CaseInsensitive)) {
            return QStringLiteral("properties");
        }
        if (path.endsWith(QStringLiteral(".editorconfig"),
                          Qt::CaseInsensitive)) {
            return QStringLiteral("editorconfig");
        }
        return QStringLiteral("ini");
    };
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, iniHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::iniDescriptor;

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
