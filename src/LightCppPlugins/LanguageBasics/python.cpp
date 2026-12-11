// Python 语言插件：认领 .py / .pyi / .pyw，主语言 lang-python。

#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {

LanguageDescriptor pythonDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "PythonLanguage";
    d.version = "1.0.0";
    d.languages = {QStringLiteral("lang-python")};
    d.primaryLanguage = QStringLiteral("lang-python");
    d.extensions = {QStringLiteral("py"), QStringLiteral("pyi"),
                    QStringLiteral("pyw")};
    d.displayName = QStringLiteral("Python");
    d.languageId = QStringLiteral("python");
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::pythonDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class PythonLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-python.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)
public:
    PythonLanguagePlugin() : SimpleLanguage(pythonDescriptor()) {}
};

#include "python.moc"
