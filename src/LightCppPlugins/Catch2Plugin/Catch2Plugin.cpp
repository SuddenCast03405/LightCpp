#include "Catch2Plugin.hpp"

namespace LightCpp::Plugin::Catch2 {

Catch2Plugin::Catch2Plugin(QObject* parent) : QObject(parent) {}

QString Catch2Plugin::name() const
{
    return QStringLiteral("Catch2");
}

QString Catch2Plugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString Catch2Plugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool Catch2Plugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "Catch2: --list-tests for discovery, positional test spec for single cases"));
    }
    return true;
}

void Catch2Plugin::shutdown()
{
    services_ = nullptr;
}

}  // namespace LightCpp::Plugin::Catch2
