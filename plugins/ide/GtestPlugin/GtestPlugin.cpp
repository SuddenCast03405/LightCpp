#include "GtestPlugin.hpp"

namespace LightCpp::Plugin::Gtest {

GtestPlugin::GtestPlugin(QObject* parent) : QObject(parent) {}

QString GtestPlugin::name() const
{
    return QStringLiteral("GoogleTest");
}

QString GtestPlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString GtestPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool GtestPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "GoogleTest: --gtest_list_tests for discovery, --gtest_filter for "
            "single cases"));
    }
    return true;
}

void GtestPlugin::shutdown()
{
    services_ = nullptr;
}

}  // namespace LightCpp::Plugin::Gtest
