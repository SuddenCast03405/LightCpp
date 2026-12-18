// Go 语言插件：认领 .go，主语言 lang-go。

#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {

LanguageDescriptor goDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "GoLanguage";
    d.version = "1.0.0";
    d.languages = {QStringLiteral("lang-go")};
    d.primaryLanguage = QStringLiteral("lang-go");
    d.extensions = {QStringLiteral("go")};
    d.displayName = QStringLiteral("Go");
    d.languageId = QStringLiteral("go");
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::goDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class GoLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-go.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)
public:
    GoLanguagePlugin() : SimpleLanguage(goDescriptor()) {}
};

#include "go.moc"
