// RustTestPlugin — `cargo test` behind the test explorer.

#include <QObject>

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/TestFramework.hpp"
#include "CargoTestProvider.hpp"

namespace LightCpp::Plugins::RustTest {

class RustTestPlugin final : public QObject,
                             public LightCpp::Plugin::Plugin,
                             public LightCpp::Plugin::TestFrameworkProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::TestFrameworkProvider)

public:
    [[nodiscard]] QString name() const override
    {
        return QStringLiteral("RustTest");
    }
    [[nodiscard]] QString version() const override
    {
        return QStringLiteral("1.0.0");
    }
    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        if (services != nullptr) {
            services->log(tr("cargo test adapter ready."));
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

private:
    CargoTestProvider provider_;
};

}  // namespace LightCpp::Plugins::RustTest

#include "RustTestPlugin.moc"
