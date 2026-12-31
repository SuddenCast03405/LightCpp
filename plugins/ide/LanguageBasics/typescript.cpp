// TypeScript 语言插件：认领 .ts / .mts / .cts，主语言 lang-typescript，
// 附带基础语法高亮。词表 = JavaScript 关键字/类型 + TypeScript 自己的。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules typeScriptHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("TypeScript");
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
        // TypeScript 专有
        QStringLiteral("interface"),  QStringLiteral("type"),
        QStringLiteral("enum"),       QStringLiteral("namespace"),
        QStringLiteral("declare"),    QStringLiteral("readonly"),
        QStringLiteral("implements"), QStringLiteral("private"),
        QStringLiteral("protected"),  QStringLiteral("public"),
        QStringLiteral("abstract"),   QStringLiteral("as"),
        QStringLiteral("is"),         QStringLiteral("keyof"),
        QStringLiteral("infer"),      QStringLiteral("module"),
        QStringLiteral("override"),   QStringLiteral("satisfies"),
    };
    rules.types = {QStringLiteral("number"),  QStringLiteral("string"),
                   QStringLiteral("boolean"), QStringLiteral("object"),
                   QStringLiteral("symbol"),  QStringLiteral("bigint"),
                   QStringLiteral("any"),     QStringLiteral("unknown"),
                   QStringLiteral("never"),   QStringLiteral("void")};
    rules.numberPattern = QStringLiteral(
        "\\b(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?([eE][+-]?[0-9]+)?)\\b");
    return rules;
}

}  // namespace

LanguageDescriptor typeScriptDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "TypeScriptLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("ts"), QStringLiteral("mts"),
                    QStringLiteral("cts"), QStringLiteral("tsx")};
    d.displayName = QStringLiteral("TypeScript");
    d.languageId = QStringLiteral("typescript");
    d.serverId = QStringLiteral("typescript-language-server-ts");
    d.settingsId = QStringLiteral("lang-typescript");
    d.serverProgram = QStringLiteral("typescript-language-server");
    d.serverArguments = {QStringLiteral("--stdio")};
    d.languageIdForFile = [](const QString& path) {
        return path.endsWith(QStringLiteral(".tsx"), Qt::CaseInsensitive)
                   ? QStringLiteral("typescriptreact")
                   : QStringLiteral("typescript");
    };
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, typeScriptHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("typescript"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("typescript"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::typeScriptDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class TypeScriptLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-typescript.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    TypeScriptLanguagePlugin() : SimpleLanguage(typeScriptDescriptor()) {}
};

#include "typescript.moc"
