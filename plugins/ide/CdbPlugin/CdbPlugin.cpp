#include "CdbPlugin.hpp"

#include "DebuggerProfileSupport.hpp"

namespace LightCpp::Plugin::Cdb {

namespace {

/// Priority 80: below gdb and lldb. The host asks for cdb explicitly on MSVC
/// kits (where the others cannot read the symbols), so the rank only decides
/// the cross-toolchain fallback.
DebuggerProfile cdbProfile()
{
    DebuggerProfile profile;
    profile.id = QStringLiteral("cdb");
    profile.displayName = QStringLiteral("cdb");
    profile.executableNames = {QStringLiteral("cdb.exe"), QStringLiteral("cdb")};
    profile.launchArguments = {QStringLiteral("-lines")};
    profile.priority = 80;
    return profile;
}

}  // namespace

CdbPlugin::CdbPlugin(QObject* parent) : QObject(parent) {}

QString CdbPlugin::name() const
{
    // Matches plugins/cdb/plugin.json so the plugin management panel and the
    // manifest talk about the same plugin.
    return QStringLiteral("Windows Debugger (CDB / WinDbg)");
}

QString CdbPlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString CdbPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool CdbPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "cdb: Windows debugger backend (-lines), inspection dialect for "
            "dv / r / k / ~ / db"));
    }
    return true;
}

void CdbPlugin::shutdown()
{
    services_ = nullptr;
}

QList<DebuggerProfile> CdbPlugin::debuggerProfiles() const
{
    return {cdbProfile()};
}

QString CdbPlugin::identify(const QString& program) const
{
    return Support::identifyDebugger(program, debuggerProfiles());
}

QString CdbPlugin::resolveExecutable(
    const QString& profileId, const QStringList& searchDirectories) const
{
    if (profileId.compare(QStringLiteral("cdb"), Qt::CaseInsensitive) != 0) {
        return {};
    }
    return Support::resolveDebugger(cdbProfile(), searchDirectories);
}

DebugSessionCapabilities
CdbPlugin::sessionCapabilities(const QString& profileId) const
{
    DebugSessionCapabilities capabilities;
    if (debuggerDialect(profileId) == nullptr) {
        return {};
    }
    capabilities.supportsConditionalBreakpoints = true;
    capabilities.supportsFunctionBreakpoints = true;
    capabilities.supportsWatchpoints = true;
    capabilities.supportsEvaluateHover = true;
    capabilities.supportsDisassembly = true;
    capabilities.supportsMemoryRead = true;
    // cdb reads NatVis declarations; .pdb symbol resolution is its job.
    capabilities.supportsPrettyPrinters = true;
    return capabilities;
}

QList<DataVisualizerRule>
CdbPlugin::dataVisualizers(const QString& profileId) const
{
    if (debuggerDialect(profileId) == nullptr) {
        return {};
    }
    return {
        {QStringLiteral("^std::basic_string<.*>$"), QStringLiteral("$_s.c_str()"),
         QStringLiteral("$_s.size()")},
        {QStringLiteral("^std::vector<.*>$"), QStringLiteral("$_s.size()"),
         QStringLiteral("$_s")},
    };
}

const DebuggerDialect*
CdbPlugin::debuggerDialect(const QString& profileId) const
{
    if (profileId.compare(QStringLiteral("cdb"), Qt::CaseInsensitive) != 0) {
        return nullptr;
    }
    return &dialect_;
}

}  // namespace LightCpp::Plugin::Cdb
