// Meson 语言插件：认领 meson.build / meson_options.txt / meson.options，
// 主语言 meson，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules mesonHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Meson");
    rules.lineComment = QStringLiteral("#");
    rules.keywords = {
        QStringLiteral("project"), QStringLiteral("executable"),
        QStringLiteral("library"), QStringLiteral("shared_library"),
        QStringLiteral("static_library"), QStringLiteral("both_libraries"),
        QStringLiteral("test"), QStringLiteral("benchmark"),
        QStringLiteral("dependency"), QStringLiteral("find_program"),
        QStringLiteral("import"), QStringLiteral("subdir"),
        QStringLiteral("subproject"), QStringLiteral("install_headers"),
        QStringLiteral("install_data"), QStringLiteral("install_subdir"),
        QStringLiteral("configure_file"), QStringLiteral("custom_target"),
        QStringLiteral("run_target"), QStringLiteral("alias_target"),
        QStringLiteral("declare_dependency"), QStringLiteral("files"),
        QStringLiteral("include_directories"), QStringLiteral("join_paths"),
        QStringLiteral("get_option"), QStringLiteral("if"),
        QStringLiteral("elif"), QStringLiteral("else"), QStringLiteral("endif"),
        QStringLiteral("foreach"), QStringLiteral("endforeach"),
        QStringLiteral("true"), QStringLiteral("false"), QStringLiteral("not"),
        QStringLiteral("and"), QStringLiteral("or"), QStringLiteral("in"),
        QStringLiteral("foreach")};
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor mesonDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "MesonLanguage";
    d.version = "1.0.0";
    d.extensions = {};
    d.displayName = QStringLiteral("Meson");
    d.languageId = QStringLiteral("meson");
    d.serverId = QStringLiteral("meson");
    d.extraPatterns = {QStringLiteral("meson.build"),
                       QStringLiteral("meson_options.txt"),
                       QStringLiteral("meson.options")};
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, mesonHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::mesonDescriptor;

class MesonLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-meson.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    MesonLanguagePlugin() : SimpleLanguage(mesonDescriptor()) {}
};

#include "meson.moc"
