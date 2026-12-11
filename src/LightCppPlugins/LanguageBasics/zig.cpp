// Zig 语言插件：认领 .zig，主语言 lang-zig。

#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {

LanguageDescriptor zigDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "ZigLanguage";
    d.version = "1.0.0";
    d.languages = {QStringLiteral("lang-zig")};
    d.primaryLanguage = QStringLiteral("lang-zig");
    d.extensions = {QStringLiteral("zig"), QStringLiteral("zon")};
    d.displayName = QStringLiteral("Zig");
    d.languageId = QStringLiteral("zig");
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::SimpleLanguage;
using LightCpp::Plugins::Basics::zigDescriptor;

class ZigLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-zig.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)
public:
    ZigLanguagePlugin() : SimpleLanguage(zigDescriptor()) {}
};

#include "zig.moc"
