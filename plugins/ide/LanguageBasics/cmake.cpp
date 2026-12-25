// CMake 语言插件：认领 .cmake（以及 CMakeLists.txt 由命令模式单独认领），
// 主语言 lang-cmake，附带基础语法高亮。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {
namespace {

HighlightRules cmakeHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("CMake");
    rules.lineComment = QStringLiteral("#");
    rules.keywords = {QStringLiteral("cmake_minimum_required"),
                      QStringLiteral("project"), QStringLiteral("add_executable"),
                      QStringLiteral("add_library"), QStringLiteral("target_link_libraries"),
                      QStringLiteral("target_include_directories"),
                      QStringLiteral("target_compile_features"),
                      QStringLiteral("target_compile_definitions"),
                      QStringLiteral("set"), QStringLiteral("unset"),
                      QStringLiteral("option"), QStringLiteral("find_package"),
                      QStringLiteral("find_library"), QStringLiteral("find_program"),
                      QStringLiteral("include"), QStringLiteral("add_subdirectory"),
                      QStringLiteral("message"), QStringLiteral("if"),
                      QStringLiteral("elseif"), QStringLiteral("else"),
                      QStringLiteral("endif"), QStringLiteral("foreach"),
                      QStringLiteral("endforeach"), QStringLiteral("install"),
                      QStringLiteral("enable_testing"), QStringLiteral("add_test"),
                      QStringLiteral("configure_file"),
                      QStringLiteral("target_sources")};
    rules.stringDelimiters = {QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral("\\b[0-9]+(\\.[0-9]+)?\\b");
    return rules;
}

}  // namespace

LanguageDescriptor cmakeDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "CmakeLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("cmake")};
    d.displayName = QStringLiteral("CMake");
    d.languageId = QStringLiteral("cmake");
    d.serverId = QStringLiteral("cmake");
    d.serverProgram = QStringLiteral("cmake-language-server");
    d.serverArguments = {QStringLiteral("serve")};
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        return new SimpleHighlighter(document, cmakeHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::cmakeDescriptor;

class CmakeLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-cmake.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider)
public:
    CmakeLanguagePlugin() : SimpleLanguage(cmakeDescriptor()) {}
};

#include "cmake.moc"
