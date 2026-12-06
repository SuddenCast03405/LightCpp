// BoostTestPlugin — the Boost.Test adapter as a loadable plugin.
//
// The provider holds all the parsing; this class only satisfies the two
// interfaces the loader looks for.

#pragma once

#include <QObject>

#include "BoostTestProvider.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::BoostTest {

class BoostTestPlugin : public QObject,
                    public Plugin,
                    public TestFrameworkProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::TestFrameworkProvider)

public:
    explicit BoostTestPlugin(QObject* parent = nullptr);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    [[nodiscard]] QString id() const override { return provider_.id(); }
    [[nodiscard]] QString label() const override { return provider_.label(); }
    [[nodiscard]] TestCommand
    discoverCommand(const TestRequest& request) const override
    {
        return provider_.discoverCommand(request);
    }
    [[nodiscard]] QList<TestCase>
    parseDiscovery(const TestRunOutput& output) const override
    {
        return provider_.parseDiscovery(output);
    }
    [[nodiscard]] TestCommand runCommand(const TestRequest& request) const override
    {
        return provider_.runCommand(request);
    }
    [[nodiscard]] QList<TestOutcome>
    parseRun(const TestRunOutput& output) const override
    {
        return provider_.parseRun(output);
    }

private:
    BoostTestProvider provider_;
    IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugin::BoostTest
