#include "VsDebuggerPlugin.hpp"

#include "DebuggerProfileSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <algorithm>

namespace LightCpp::Plugin::VsDebugger {

namespace {

constexpr const char* kProfileId = "vs";

DebuggerProfile vsProfile()
{
    DebuggerProfile profile;
    profile.id = QString::fromLatin1(kProfileId);
    profile.displayName = QStringLiteral("Visual Studio Debugger (vsdbg)");
    profile.executableNames = {QStringLiteral("vsdbg.exe"),
                               QStringLiteral("vsdbg")};
    // Without --interpreter=vscode vsdbg starts its own console; with it the
    // process is a DAP server and the host owns the conversation.
    profile.launchArguments = {QStringLiteral("--interpreter=vscode")};
    profile.priority = 70;
    profile.transport = DebugAdapterTransport::Stdio;
    // The adapter requires a launch `type`; cppvsdbg is the native C++ one.
    // The host cannot honour runInTerminal, so the debuggee's console is the
    // adapter's own output rather than an external terminal.
    profile.launchRequestDefaults =
        QJsonObject{{QStringLiteral("type"), QStringLiteral("cppvsdbg")},
                    {QStringLiteral("console"),
                     QStringLiteral("internalConsole")}};
    return profile;
}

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
              << home + QStringLiteral("/.cursor/extensions");
    }
    return roots;
}

/// The adapter inside one extension or download directory.
QString adapterIn(const QString& directory)
{
    for (const QString& relative :
         {QStringLiteral("/debugAdapters/vsdbg/bin/vsdbg.exe"),
          QStringLiteral("/debugAdapters/vsdbg/bin/vsdbg"),
          QStringLiteral("/vsdbg.exe"), QStringLiteral("/vsdbg")}) {
        const QFileInfo candidate(directory + relative);
        if (candidate.isFile()) {
            return candidate.absoluteFilePath();
        }
    }
    return {};
}

/// An explicit path is the user's decision, so it outranks discovery.
QString envOverride()
{
    const QString path = qEnvironmentVariable("LIGHTCPP_VSDBG_PATH");
    if (path.isEmpty() || !QFileInfo(path).isFile()) {
        return {};
    }
    return QFileInfo(path).absoluteFilePath();
}

/// Newest directory name first: an upgraded extension wins without the user
/// removing the old one.
QStringList newestFirst(const QDir& parent, const QString& pattern)
{
    QStringList names = parent.entryList({pattern},
                                         QDir::Dirs | QDir::NoDotAndDotDot,
                                         QDir::Name);
    std::reverse(names.begin(), names.end());
    QStringList paths;
    paths.reserve(names.size());
    for (const QString& name : names) {
        paths.append(parent.absoluteFilePath(name));
    }
    return paths;
}

}  // namespace

VsDebuggerPlugin::VsDebuggerPlugin(QObject* parent) : QObject(parent) {}

QString VsDebuggerPlugin::name() const
{
    // Matches manifests/vs-debugger/plugin.json so the plugin management
    // panel and the manifest talk about the same plugin.
    return QStringLiteral("Visual Studio Debugger");
}

QString VsDebuggerPlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString VsDebuggerPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool VsDebuggerPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        const QString adapter = findVsdbg();
        services_->log(adapter.isEmpty()
                           ? tr("Visual Studio Debugger: vsdbg not found "
                                "(install the C++ extension's vsdbg or set "
                                "LIGHTCPP_VSDBG_PATH)")
                           : tr("Visual Studio Debugger ready: %1")
                                 .arg(QDir::toNativeSeparators(adapter)));
    }
    return true;
}

void VsDebuggerPlugin::shutdown()
{
    services_ = nullptr;
}

QString VsDebuggerPlugin::findVsdbg()
{
    if (const QString override = envOverride(); !override.isEmpty()) {
        return override;
    }

    // The C# extension downloads the adapter into ~/.vsdbg/<version>; the
    // C++ extension ships one per extension directory.
    const QString home = QStandardPaths::writableLocation(
        QStandardPaths::HomeLocation);
    if (!home.isEmpty()) {
        const QDir downloadRoot(home + QStringLiteral("/.vsdbg"));
        for (const QString& directory : newestFirst(downloadRoot,
                                                    QStringLiteral("vs*"))) {
            if (const QString adapter = adapterIn(directory);
                !adapter.isEmpty()) {
                return adapter;
            }
        }
    }
    for (const QString& root : extensionRoots()) {
        const QDir extensions(root);
        for (const QString& directory :
             newestFirst(extensions, QStringLiteral("ms-vscode.cpptools-*"))) {
            if (const QString adapter = adapterIn(directory);
                !adapter.isEmpty()) {
                return adapter;
            }
        }
    }

    // PATH last: a system-wide copy or one the user placed themselves.
    for (const QString& name :
         {QStringLiteral("vsdbg.exe"), QStringLiteral("vsdbg")}) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

QList<DebuggerProfile> VsDebuggerPlugin::debuggerProfiles() const
{
    return {vsProfile()};
}

QString VsDebuggerPlugin::identify(const QString& program) const
{
    return Support::identifyDebugger(program, debuggerProfiles());
}

QString VsDebuggerPlugin::resolveExecutable(
    const QString& profileId, const QStringList& searchDirectories) const
{
    if (profileId.compare(QString::fromLatin1(kProfileId),
                          Qt::CaseInsensitive)
        != 0) {
        return {};
    }
    if (const QString override = envOverride(); !override.isEmpty()) {
        return override;
    }
    const QString resolved =
        Support::resolveDebugger(vsProfile(), searchDirectories);
    return resolved.isEmpty() ? findVsdbg() : resolved;
}

DebugProtocolKind VsDebuggerPlugin::protocolKind(const QString& profileId) const
{
    return profileId.compare(QString::fromLatin1(kProfileId),
                             Qt::CaseInsensitive)
                   == 0
               ? DebugProtocolKind::Dap
               : DebugProtocolKind::GdbMi;
}

}  // namespace LightCpp::Plugin::VsDebugger
