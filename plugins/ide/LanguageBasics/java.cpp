// Java 语言插件：认领 .java，主语言 lang-java，附带基础语法高亮。

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules javaHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Java");
    rules.lineComment = QStringLiteral("//");
    rules.blockCommentStart = QStringLiteral("/*");
    rules.blockCommentEnd = QStringLiteral("*/");
    rules.stringDelimiters = {QStringLiteral("\""), QStringLiteral("'")};
    rules.keywords = {
        QStringLiteral("abstract"),     QStringLiteral("assert"),
        QStringLiteral("boolean"),      QStringLiteral("break"),
        QStringLiteral("byte"),         QStringLiteral("case"),
        QStringLiteral("catch"),        QStringLiteral("char"),
        QStringLiteral("class"),        QStringLiteral("const"),
        QStringLiteral("continue"),     QStringLiteral("default"),
        QStringLiteral("do"),           QStringLiteral("double"),
        QStringLiteral("else"),         QStringLiteral("enum"),
        QStringLiteral("extends"),      QStringLiteral("final"),
        QStringLiteral("finally"),      QStringLiteral("float"),
        QStringLiteral("for"),          QStringLiteral("goto"),
        QStringLiteral("if"),           QStringLiteral("implements"),
        QStringLiteral("import"),       QStringLiteral("instanceof"),
        QStringLiteral("int"),          QStringLiteral("interface"),
        QStringLiteral("long"),         QStringLiteral("native"),
        QStringLiteral("new"),          QStringLiteral("package"),
        QStringLiteral("private"),      QStringLiteral("protected"),
        QStringLiteral("public"),       QStringLiteral("return"),
        QStringLiteral("short"),        QStringLiteral("static"),
        QStringLiteral("strictfp"),     QStringLiteral("super"),
        QStringLiteral("switch"),       QStringLiteral("synchronized"),
        QStringLiteral("this"),         QStringLiteral("throw"),
        QStringLiteral("throws"),       QStringLiteral("transient"),
        QStringLiteral("try"),          QStringLiteral("void"),
        QStringLiteral("volatile"),     QStringLiteral("while"),
        QStringLiteral("var"),          QStringLiteral("record"),
        QStringLiteral("sealed"),       QStringLiteral("permits"),
        QStringLiteral("yield"),        QStringLiteral("true"),
        QStringLiteral("false"),        QStringLiteral("null"),
    };
    rules.types = {QStringLiteral("boolean"), QStringLiteral("byte"),
                   QStringLiteral("char"),    QStringLiteral("double"),
                   QStringLiteral("float"),   QStringLiteral("int"),
                   QStringLiteral("long"),    QStringLiteral("short")};
    rules.numberPattern = QStringLiteral(
        "\\b(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?[fFdDlL]?)\\b");
    return rules;
}

}  // namespace

LanguageDescriptor javaDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "JavaLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("java")};
    d.displayName = QStringLiteral("Java");
    d.languageId = QStringLiteral("java");
    d.serverId = QStringLiteral("jdtls");
    d.settingsId = QStringLiteral("lang-java");
    d.serverProgram = QStringLiteral("jdtls");
    d.highlighter = [](QTextDocument* document)
        -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, javaHighlightRules());
    };
    d.formatters = LightCpp::Plugins::Support::basicsFormatterSpecs(
        QStringLiteral("java"));
    d.diagnostics = LightCpp::Plugins::Support::basicsDiagnosticGrammars(
        QStringLiteral("java"));
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::javaDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class JavaLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-java.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    JavaLanguagePlugin() : SimpleLanguage(javaDescriptor()) {}
};

#include "java.moc"
