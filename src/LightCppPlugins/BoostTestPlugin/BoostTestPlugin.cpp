#include "BoostTestPlugin.hpp"

namespace LightCpp::Plugin::BoostTest {

BoostTestPlugin::BoostTestPlugin(QObject* parent) : QObject(parent) {}

QString BoostTestPlugin::name() const
{
    return QStringLiteral("Boost.Test");
}

QString BoostTestPlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString BoostTestPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool BoostTestPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "Boost.Test: --list_content for discovery, --run_test for single cases"));
    }
    return true;
}

void BoostTestPlugin::shutdown()
{
    services_ = nullptr;
}

}  // namespace LightCpp::Plugin::BoostTest
