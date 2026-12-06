// TestCorePlugin — the coverage half of the test domain.
//
// The explorer, the runner, the timeout and the failure jump are host code:
// they are identical whichever framework produced the numbers, and the
// manifest's test.core set is the host-side framework (the same split as
// build-core and docs-core, which also have no library of their own).
//
// What is a real dialect and therefore lives here is the coverage format:
// lcov's .info records and gcov's .gcov text, with their "not code" and
// "never executed" columns.

#pragma once

#include <QObject>

#include "GcovLcovProvider.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::TestCore {

class TestCorePlugin : public QObject, public Plugin, public CoverageProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::CoverageProvider)

public:
    explicit TestCorePlugin(QObject* parent = nullptr);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    [[nodiscard]] QString id() const override { return provider_.id(); }
    [[nodiscard]] QStringList formats() const override { return provider_.formats(); }
    [[nodiscard]] bool canParse(const QString& text) const override
    {
        return provider_.canParse(text);
    }
    [[nodiscard]] CoverageReport parse(const QString& text) const override
    {
        return provider_.parse(text);
    }

private:
    GcovLcovProvider provider_;
    IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugin::TestCore
