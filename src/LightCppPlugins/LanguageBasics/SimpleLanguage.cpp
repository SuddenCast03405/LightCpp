#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {

SimpleLanguage::SimpleLanguage(LanguageDescriptor descriptor)
    : descriptor_(std::move(descriptor))
{
}

bool SimpleLanguage::initialize(LightCpp::Plugin::IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral("%1 ready (%2).")
                           .arg(descriptor_.displayName,
                                descriptor_.extensions.join(QLatin1Char(' '))));
    }
    return true;
}

}  // namespace LightCpp::Plugins::Basics
