#include "GdbPlugin.hpp"

#include "DebuggerProfileSupport.hpp"
#include "LightCpp/Plugin/DebuggerDialect.hpp"

namespace LightCpp::Plugin::Gdb {

namespace {

/// Priority 100: on the platforms where gdb exists it is the debugger the
/// selected toolchain ships, so it outranks lldb and cdb. The host still
/// honours an explicit kit path above this table.
DebuggerProfile gdbProfile()
{
    DebuggerProfile profile;
    profile.id = QStringLiteral("gdb");
    profile.displayName = QStringLiteral("GDB (MI)");
    profile.executableNames = {QStringLiteral("gdb"), QStringLiteral("gdb.exe")};
    profile.launchArguments = {QStringLiteral("--interpreter=mi2"),
                               QStringLiteral("--quiet")};
    profile.priority = 100;
    return profile;
}

}  // namespace

GdbPlugin::GdbPlugin(QObject* parent) : QObject(parent) {}

QString GdbPlugin::name() const
{
    return QStringLiteral("GDB");
}

QString GdbPlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString GdbPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool GdbPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "GDB: MI debugger backend (--interpreter=mi2), inspection dialect "
            "for locals / registers / stack / threads / evaluate"));
    }
    return true;
}

void GdbPlugin::shutdown()
{
    services_ = nullptr;
}

QList<DebuggerProfile> GdbPlugin::debuggerProfiles() const
{
    return {gdbProfile()};
}

QString GdbPlugin::identify(const QString& program) const
{
    return Support::identifyDebugger(program, debuggerProfiles());
}

QString GdbPlugin::resolveExecutable(
    const QString& profileId, const QStringList& searchDirectories) const
{
    if (profileId.compare(QStringLiteral("gdb"), Qt::CaseInsensitive) != 0) {
        return {};
    }
    // An explicit path from the plugin settings wins over discovery: the
    // user who typed one wants that binary, even if PATH has another gdb.
    const QString configured =
        services_ != nullptr
            ? services_->pluginSetting(QStringLiteral("lightcpp.gdb.path"))
                  .toString()
                  .trimmed()
            : QString();
    if (!configured.isEmpty()) {
        return configured;
    }
    return Support::resolveDebugger(gdbProfile(), searchDirectories);
}

const DebuggerDialect* GdbPlugin::debuggerDialect(const QString& profileId) const
{
    if (profileId.compare(QStringLiteral("gdb"), Qt::CaseInsensitive) != 0) {
        return nullptr;
    }
    return &dialect_;
}

bool GdbPlugin::supportsInspection(const QString& profileId) const
{
    // Everything the Debug panel asks for is an MI command gdb has carried
    // for two decades; there is no partial support to report.
    return debuggerDialect(profileId) != nullptr;
}

}  // namespace LightCpp::Plugin::Gdb
