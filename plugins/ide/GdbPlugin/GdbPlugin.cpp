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
    // -iex runs these before the first prompt, so the very first
    // -stack-list-variables already prints pretty values: std::string as
    // "text" instead of {_M_dataplus=...}, vectors element by element. The
    // element limit is bounded on purpose; unlimited printing can hang gdb
    // on a large container.
    profile.launchArguments = {QStringLiteral("--interpreter=mi2"),
                               QStringLiteral("--quiet"),
                               QStringLiteral("-iex"),
                               QStringLiteral("set print pretty on"),
                               QStringLiteral("-iex"),
                               QStringLiteral("set print elements 1000"),
                               QStringLiteral("-iex"),
                               QStringLiteral("set print object on")};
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
    return Support::resolveDebugger(gdbProfile(), searchDirectories);
}

const DebuggerDialect* GdbPlugin::debuggerDialect(const QString& profileId) const
{
    if (profileId.compare(QStringLiteral("gdb"), Qt::CaseInsensitive) != 0) {
        return nullptr;
    }
    return &dialect_;
}

DebugSessionCapabilities
GdbPlugin::sessionCapabilities(const QString& profileId) const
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
    capabilities.supportsPrettyPrinters = true;
    return capabilities;
}

QList<DataVisualizerRule>
GdbPlugin::dataVisualizers(const QString& profileId) const
{
    if (debuggerDialect(profileId) == nullptr) {
        return {};
    }
    // Declarative hints for the common standard types. The real printing is
    // done by gdb's own Python pretty printers when libstdc++ ships them;
    // these rules let the Debug panel show a useful summary even when it
    // does not.
    return {
        {QStringLiteral("^std::basic_string<.*>$"),
         QStringLiteral("$_s.c_str()"),
         QStringLiteral("$_s.size()")},
        {QStringLiteral("^std::vector<.*>$"), QStringLiteral("$_s.size()"),
         QStringLiteral("$_s")},
        {QStringLiteral("^std::map<.*>$"), QStringLiteral("$_s.size()"),
         QStringLiteral("$_s")},
        {QStringLiteral("^std::unique_ptr<.*>$"),
         QStringLiteral("$_s.get()"), QStringLiteral("*$_s")},
        {QStringLiteral("^QString$"), QStringLiteral("$_s.toStdString()"),
         QStringLiteral("$_s.size()")},
        {QStringLiteral("^QVector<.*>$"), QStringLiteral("$_s.size()"),
         QStringLiteral("$_s")},
    };
}

bool GdbPlugin::supportsInspection(const QString& profileId) const
{
    // Everything the Debug panel asks for is an MI command gdb has carried
    // for two decades; there is no partial support to report.
    return debuggerDialect(profileId) != nullptr;
}

}  // namespace LightCpp::Plugin::Gdb
