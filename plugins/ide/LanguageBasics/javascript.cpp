// JavaScript 语言插件：认领 .js / .mjs / .cjs，主语言 lang-javascript，
// 附带基础语法高亮。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules javaScriptHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("JavaScript");
    rules.lineComment = QStringLiteral("//");
    rules.blockCommentStart = QStringLiteral("/*");
    rules.blockCommentEnd = QStringLiteral("*/");
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\""),
                              QStringLiteral("`")};
    rules.keywords = {
        QStringLiteral("const"),   QStringLiteral("let"),
        QStringLiteral("var"),     QStringLiteral("function"),
        QStringLiteral("return"),  QStringLiteral("if"),
        QStringLiteral("else"),    QStringLiteral("for"),
        QStringLiteral("while"),   QStringLiteral("do"),
        QStringLiteral("switch"),  QStringLiteral("case"),
        QStringLiteral("break"),   QStringLiteral("continue"),
        QStringLiteral("new"),     QStringLiteral("class"),
        QStringLiteral("extends"), QStringLiteral("super"),
        QStringLiteral("this"),    QStringLiteral("try"),
        QStringLiteral("catch"),   QStringLiteral("finally"),
        QStringLiteral("throw"),   QStringLiteral("typeof"),
        QStringLiteral("instanceof"), QStringLiteral("in"),
        QStringLiteral("of"),         QStringLiteral("async"),
        QStringLiteral("await"),      QStringLiteral("yield"),
        QStringLiteral("import"),     QStringLiteral("export"),
        QStringLiteral("from"),       QStringLiteral("default"),
        QStringLiteral("delete"),     QStringLiteral("void"),
        QStringLiteral("null"),       QStringLiteral("undefined"),
        QStringLiteral("true"),       QStringLiteral("false"),
    };
    rules.types = {QStringLiteral("number"),  QStringLiteral("string"),
                   QStringLiteral("boolean"), QStringLiteral("object"),
                   QStringLiteral("symbol"),  QStringLiteral("bigint"),
                   QStringLiteral("any"),     QStringLiteral("unknown"),
                   QStringLiteral("never")};
    rules.numberPattern = QStringLiteral(
        "\\b(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?([eE][+-]?[0-9]+)?)\\b");
    return rules;
}

}  // namespace

LanguageDescriptor javaScriptDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "JavaScriptLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("js"), QStringLiteral("mjs"),
                    QStringLiteral("cjs"), QStringLiteral("jsx")};
    d.displayName = QStringLiteral("JavaScript");
    d.languageId = QStringLiteral("javascript");
    d.serverId = QStringLiteral("typescript-language-server-js");
    d.settingsId = QStringLiteral("lang-javascript");
    d.serverProgram = QStringLiteral("typescript-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.languageIdForFile = [](const QString& path) {
        return path.endsWith(QStringLiteral(".jsx"), Qt::CaseInsensitive)
                   ? QStringLiteral("javascriptreact")
                   : QStringLiteral("javascript");
    };
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, javaScriptHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("javascript"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("javascript"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::javaScriptDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class JavaScriptLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-javascript.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    JavaScriptLanguagePlugin() : SimpleLanguage(javaScriptDescriptor()) {}
};

#include "javascript.moc"
