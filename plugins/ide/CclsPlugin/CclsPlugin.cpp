#include "CclsPlugin.hpp"

#include "CclsIndexConfig.hpp"

#include <QFileInfo>
#include <QJsonObject>

namespace LightCpp::Plugin::Ccls {

CclsPlugin::CclsPlugin(QObject* parent) : QObject(parent) {}

CclsPlugin::~CclsPlugin() = default;

QString CclsPlugin::name() const
{
    return QStringLiteral("ccls");
}

QString CclsPlugin::version() const
{
    return QStringLiteral("0.2.0");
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

QList<MenuBarAction> CclsPlugin::menuBarActions() const
{
    MenuBarAction status;
    status.id = QStringLiteral("index-status");
    status.text = tr("ccls Index");
    status.tooltip = tr("Show the ccls backend and index configuration");
    return {status};
}

void CclsPlugin::triggerMenuBarAction(const QString& id)
{
    if (id == QLatin1String("index-status")) {
        showIndexStatus();
    }
}

void CclsPlugin::showIndexStatus()
{
    if (services_ == nullptr) {
        return;
    }
    const QString root = services_->activeProjectPath();
    const QString database = findCompilationDatabase(root);
    const QJsonObject preferences =
        services_->settingsDocument(QStringLiteral("preferences"));
    const auto valueAt = [&preferences](const QString& key) {
        QJsonValue value = preferences;
        for (const QString& part : key.split(QLatin1Char('.'))) {
            value = value.toObject().value(part);
        }
        return value;
    };
    const auto firstValue = [&valueAt](const QStringList& keys) {
        for (const QString& key : keys) {
            const QJsonValue value = valueAt(key);
            if (!value.isUndefined() && !value.isNull()) {
                return value;
            }
        }
        return QJsonValue();
    };
    CclsIndexSettings settings;
    settings.cacheDirectory =
        firstValue({QStringLiteral("lightcpp.ccls.cacheDirectory"),
                    QStringLiteral("ccls.cacheDirectory")})
            .toString();
    settings.threads =
        firstValue({QStringLiteral("lightcpp.ccls.threads"),
                    QStringLiteral("ccls.threads")})
            .toInt();
    const QString program = CclsLanguageServer::resolveProgram(QString());
    services_->log(backendDescription(
        program, settings,
        database.isEmpty() ? QString() : QFileInfo(database).absolutePath()));
}

}  // namespace LightCpp::Plugin::Ccls
