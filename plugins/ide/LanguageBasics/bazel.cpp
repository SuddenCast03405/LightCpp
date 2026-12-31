// Bazel/Starlark 语言插件：认领 BUILD / BUILD.bazel / WORKSPACE / *.bzl
// 等文件，主语言 starlark，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules bazelHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Bazel");
    rules.lineComment = QStringLiteral("#");
    rules.keywords = {
        QStringLiteral("load"), QStringLiteral("package"),
        QStringLiteral("default_visibility"), QStringLiteral("licenses"),
        QStringLiteral("exports_files"), QStringLiteral("glob"),
        QStringLiteral("select"), QStringLiteral("cc_library"),
        QStringLiteral("cc_binary"), QStringLiteral("cc_test"),
        QStringLiteral("cc_import"), QStringLiteral("cc_proto_library"),
        QStringLiteral("java_library"), QStringLiteral("java_binary"),
        QStringLiteral("py_library"), QStringLiteral("py_binary"),
        QStringLiteral("py_test"), QStringLiteral("genrule"),
        QStringLiteral("filegroup"), QStringLiteral("config_setting"),
        QStringLiteral("alias"), QStringLiteral("workspace"),
        QStringLiteral("local_repository"), QStringLiteral("http_archive"),
        QStringLiteral("git_repository"), QStringLiteral("def"),
        QStringLiteral("return"), QStringLiteral("if"), QStringLiteral("elif"),
        QStringLiteral("else"), QStringLiteral("for"), QStringLiteral("in"),
        QStringLiteral("and"), QStringLiteral("or"), QStringLiteral("not"),
        QStringLiteral("True"), QStringLiteral("False"), QStringLiteral("None")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor bazelDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "BazelLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("bzl"), QStringLiteral("star")};
    d.displayName = QStringLiteral("Bazel");
    d.languageId = QStringLiteral("starlark");
    d.serverId = QStringLiteral("bazel");
    d.extraPatterns = {QStringLiteral("BUILD"), QStringLiteral("BUILD.bazel"),
                       QStringLiteral("WORKSPACE"),
                       QStringLiteral("WORKSPACE.bazel"),
                       QStringLiteral("MODULE.bazel")};
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, bazelHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::bazelDescriptor;

class BazelLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-bazel.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    BazelLanguagePlugin() : SimpleLanguage(bazelDescriptor()) {}
};

#include "bazel.moc"
