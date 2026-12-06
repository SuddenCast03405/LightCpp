#include "CclsPlugin.hpp"

namespace LightCpp::Plugin::Ccls {

CclsPlugin::CclsPlugin(QObject* parent) : QObject(parent) {}

CclsPlugin::~CclsPlugin() = default;

QString CclsPlugin::name() const
{
    return QStringLiteral("ccls");
}

QString CclsPlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString CclsPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool CclsPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        // ccls is optional by design: it is the alternative engine, and not
        // having it installed is a perfectly normal state. Saying so once at
        // load keeps the plugin panel honest without making it an error.
        services_->log(server_.isAvailable()
                           ? QStringLiteral("ccls: found; selectable as the "
                                            "C/C++ language server")
                           : QStringLiteral("ccls: not found; the engine "
                                            "choice stays on clangd"));
    }
    return true;
}

void CclsPlugin::shutdown()
{
    services_ = nullptr;
}

QString CclsPlugin::id() const
{
    return server_.id();
}

QString CclsPlugin::languageId() const
{
    return server_.languageId();
}

QStringList CclsPlugin::filePatterns() const
{
    return server_.filePatterns();
}

int CclsPlugin::priority() const
{
    return server_.priority();
}

bool CclsPlugin::isAvailable() const
{
    return server_.isAvailable();
}

LanguageServerLaunch
CclsPlugin::launch(const LanguageServerContext& context) const
{
    return server_.launch(context);
}

}  // namespace LightCpp::Plugin::Ccls
