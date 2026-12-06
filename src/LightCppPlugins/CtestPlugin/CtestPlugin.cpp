#include "CtestPlugin.hpp"

namespace LightCpp::Plugin::Ctest {

CtestPlugin::CtestPlugin(QObject* parent) : QObject(parent) {}

QString CtestPlugin::name() const
{
    return QStringLiteral("CTest");
}

QString CtestPlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString CtestPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool CtestPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "CTest: ctest -N for discovery, ctest -R for single cases"));
    }
    return true;
}

void CtestPlugin::shutdown()
{
    services_ = nullptr;
}

}  // namespace LightCpp::Plugin::Ctest
