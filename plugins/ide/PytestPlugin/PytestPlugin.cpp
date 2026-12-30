// PytestPlugin — pytest and unittest runs in the test explorer.

#include <QObject>

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/TestFramework.hpp"
#include "PytestProvider.hpp"

namespace LightCpp::Plugins::Pytest {

class PytestPlugin final : public QObject,
                           public LightCpp::Plugin::Plugin,
                           public LightCpp::Plugin::TestFrameworkProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::TestFrameworkProvider)

public:
    [[nodiscard]] QString name() const override { return QStringLiteral("Pytest"); }
    [[nodiscard]] QString version() const override { return QStringLiteral("1.0.0"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        if (services != nullptr) {
            services->log(tr("pytest adapter ready (python -m pytest)."));
        }
        return true;
    }
    void shutdown() override {}

    [[nodiscard]] QString id() const override { return provider_.id(); }
    [[nodiscard]] QString label() const override { return provider_.label(); }
    [[nodiscard]] LightCpp::Plugin::TestCommand discoverCommand(
        const LightCpp::Plugin::TestRequest& request) const override
    {
        return provider_.discoverCommand(request);
    }
    [[nodiscard]] QList<LightCpp::Plugin::TestCase> parseDiscovery(
        const LightCpp::Plugin::TestRunOutput& output) const override
    {
        return provider_.parseDiscovery(output);
    }
    [[nodiscard]] LightCpp::Plugin::TestCommand runCommand(
        const LightCpp::Plugin::TestRequest& request) const override
    {
        return provider_.runCommand(request);
    }
    [[nodiscard]] QList<LightCpp::Plugin::TestOutcome> parseRun(
        const LightCpp::Plugin::TestRunOutput& output) const override
    {
        return provider_.parseRun(output);
    }
    [[nodiscard]] QString structuredOutputFormat() const override
    {
        return provider_.structuredOutputFormat();
    }

private:
    PytestProvider provider_;
};

}  // namespace LightCpp::Plugins::Pytest

#include "PytestPlugin.moc"
