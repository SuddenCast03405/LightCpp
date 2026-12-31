#include "JsDebugPlugin.hpp"

#include "DebuggerProfileSupport.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QStandardPaths>

#include <algorithm>

namespace LightCpp::Plugin::JsDebug {

namespace {

constexpr const char* kProfileId = "js-debug";

/// Where VS Code and its forks unpack extensions.
QStringList extensionRoots()
{
    QStringList roots;
    const QString home = QStandardPaths::writableLocation(
        QStandardPaths::HomeLocation);
    if (!home.isEmpty()) {
        roots << home + QStringLiteral("/.vscode/extensions")
              << home + QStringLiteral("/.vscode-server/extensions")
              << home + QStringLiteral("/.vscode-insiders/extensions")
              << home + QStringLiteral("/.cursor/extensions")
              << home + QStringLiteral("/.local/share/js-debug-dap");
    }
    roots << QStringLiteral("/usr/share/code/resources/app/extensions")
          << QStringLiteral("/usr/lib/code/resources/app/extensions")
          << QStringLiteral("/opt/visual-studio-code/resources/app/extensions")
          << QStringLiteral("/opt/js-debug-dap");
    return roots;
}

/// The standalone package keeps the server at js-debug/src/dapDebugServer.js;
/// a VS Code extension puts it under src/. Both are checked, then one bounded
/// recursive scan covers archives unpacked under a versioned directory.
QString serverIn(const QString& directory)
{
    for (const QString& relative :
         {QStringLiteral("/src/dapDebugServer.js"),
          QStringLiteral("/js-debug/src/dapDebugServer.js")}) {
        const QFileInfo candidate(directory + relative);
        if (candidate.isFile()) {
            return candidate.absoluteFilePath();
        }
    }
    QDirIterator it(directory, {QStringLiteral("dapDebugServer.js")},
                    QDir::Files, QDirIterator::Subdirectories);
    return it.hasNext() ? it.next() : QString();
}

/// Highest version first, so an upgraded js-debug wins without the user
/// removing the old directory.
QStringList jsDebugDirectories(const QString& root)
{
    const QDir dir(root);
    if (!dir.exists()) {
        return {};
    }
    QStringList names = dir.entryList({QStringLiteral("ms-vscode.js-debug-*")},
                                      QDir::Dirs | QDir::NoDotAndDotDot,
                                      QDir::Name);
    std::reverse(names.begin(), names.end());
    QStringList paths;
    paths.reserve(names.size());
    for (const QString& name : names) {
        paths.append(dir.absoluteFilePath(name));
    }
    return paths;
}

}  // namespace

JsDebugPlugin::JsDebugPlugin(QObject* parent) : QObject(parent) {}

QString JsDebugPlugin::name() const
{
    return QStringLiteral("JsDebug");
}

QString JsDebugPlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString JsDebugPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool JsDebugPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        const QString server = findDapDebugServer();
        services_->log(server.isEmpty()
                           ? tr("js-debug DAP: dapDebugServer.js not found "
                                "(install the standalone js-debug DAP build "
                                "or set LIGHTCPP_JS_DEBUG_SERVER)")
                           : tr("js-debug DAP ready: %1")
                                 .arg(QDir::toNativeSeparators(server)));
    }
    return true;
}

void JsDebugPlugin::shutdown()
{
    services_ = nullptr;
}

QString JsDebugPlugin::findDapDebugServer()
{
    const QString override =
        qEnvironmentVariable("LIGHTCPP_JS_DEBUG_SERVER");
    if (!override.isEmpty() && QFileInfo(override).isFile()) {
        return QFileInfo(override).absoluteFilePath();
    }
    for (const QString& root : extensionRoots()) {
        if (const QString direct = serverIn(root); !direct.isEmpty()) {
            return direct;
        }
        for (const QString& directory : jsDebugDirectories(root)) {
            const QString candidate = serverIn(directory);
            if (!candidate.isEmpty()) {
                return candidate;
            }
        }
    }
    return {};
}

QList<DebuggerProfile> JsDebugPlugin::debuggerProfiles() const
{
    const QString server = findDapDebugServer();
    if (server.isEmpty()) {
        return {};
    }
    DebuggerProfile profile;
    profile.id = QString::fromLatin1(kProfileId);
    profile.displayName = QStringLiteral("JavaScript / TypeScript "
                                         "(js-debug)");
    profile.executableNames = {QStringLiteral("node"),
                               QStringLiteral("node.exe")};
    profile.launchArguments = {server, QStringLiteral("{dapPort}")};
    profile.priority = 40;
    profile.transport = DebugAdapterTransport::Tcp;
    profile.launchRequestDefaults =
        QJsonObject{{QStringLiteral("type"), QStringLiteral("pwa-node")},
                    {QStringLiteral("request"), QStringLiteral("launch")},
                    {QStringLiteral("sourceMaps"), true}};
    return {profile};
}

QString JsDebugPlugin::identify(const QString& program) const
{
    return Support::identifyDebugger(program, debuggerProfiles());
}

QString JsDebugPlugin::resolveExecutable(
    const QString& profileId, const QStringList& searchDirectories) const
{
    if (profileId.compare(QString::fromLatin1(kProfileId),
                          Qt::CaseInsensitive)
        != 0) {
        return {};
    }
    for (const QString& directory : searchDirectories) {
        if (directory.isEmpty()) {
            continue;
        }
        for (const QString& name :
             {QStringLiteral("node"), QStringLiteral("node.exe")}) {
            const QFileInfo candidate(QDir(directory).absoluteFilePath(name));
            if (candidate.isFile() && candidate.isExecutable()) {
                return candidate.absoluteFilePath();
            }
        }
    }
    return QStandardPaths::findExecutable(QStringLiteral("node"));
}

DebugProtocolKind JsDebugPlugin::protocolKind(const QString& profileId) const
{
    return profileId.compare(QString::fromLatin1(kProfileId),
                             Qt::CaseInsensitive)
                   == 0
               ? DebugProtocolKind::Dap
               : DebugProtocolKind::GdbMi;
}

}  // namespace LightCpp::Plugin::JsDebug
