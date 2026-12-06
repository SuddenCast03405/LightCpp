#include "TestCorePlugin.hpp"

namespace LightCpp::Plugin::TestCore {

TestCorePlugin::TestCorePlugin(QObject* parent) : QObject(parent) {}

QString TestCorePlugin::name() const
{
    return QStringLiteral("Test Explorer Core");
}

QString TestCorePlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString TestCorePlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool TestCorePlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "Test core: coverage reader for lcov .info and gcov .gcov text"));
    }
    return true;
}

void TestCorePlugin::shutdown()
{
    services_ = nullptr;
}

}  // namespace LightCpp::Plugin::TestCore
