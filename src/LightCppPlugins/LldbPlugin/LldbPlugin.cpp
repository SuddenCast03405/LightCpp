#include "LldbPlugin.hpp"

#include "DebuggerProfileSupport.hpp"

namespace LightCpp::Plugin::Lldb {

namespace {

/// Priority 90: below gdb by default, above cdb. A macOS kit resolves lldb
/// from its own bin directory before this ranking matters.
DebuggerProfile lldbProfile()
{
    DebuggerProfile profile;
    profile.id = QStringLiteral("lldb");
    profile.displayName = QStringLiteral("LLDB");
    profile.executableNames = {QStringLiteral("lldb"), QStringLiteral("lldb.exe"),
                               QStringLiteral("lldb-mi")};
    // No prefix arguments: lldb takes the target as its last argument, and
    // its prompt-delimited console is what the host parses. Adding --batch
    // would make it exit instead of staying interactive.
    profile.priority = 90;
    return profile;
}

}  // namespace

LldbPlugin::LldbPlugin(QObject* parent) : QObject(parent) {}

QString LldbPlugin::name() const
{
    return QStringLiteral("LLDB");
}

QString LldbPlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString LldbPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool LldbPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "LLDB: classic-console debugger backend, inspection dialect for "
            "locals / registers / bt / threads / expression"));
    }
    return true;
}

void LldbPlugin::shutdown()
{
    services_ = nullptr;
}

QList<DebuggerProfile> LldbPlugin::debuggerProfiles() const
{
    return {lldbProfile()};
}

QString LldbPlugin::identify(const QString& program) const
{
    return Support::identifyDebugger(program, debuggerProfiles());
}

QString LldbPlugin::resolveExecutable(
    const QString& profileId, const QStringList& searchDirectories) const
{
    if (profileId.compare(QStringLiteral("lldb"), Qt::CaseInsensitive) != 0) {
        return {};
    }
    const QString configured =
        services_ != nullptr
            ? services_->pluginSetting(QStringLiteral("lightcpp.lldb.path"))
                  .toString()
                  .trimmed()
            : QString();
    if (!configured.isEmpty()) {
        return configured;
    }
    return Support::resolveDebugger(lldbProfile(), searchDirectories);
}

const DebuggerDialect*
LldbPlugin::debuggerDialect(const QString& profileId) const
{
    if (profileId.compare(QStringLiteral("lldb"), Qt::CaseInsensitive) != 0) {
        return nullptr;
    }
    return &dialect_;
}

}  // namespace LightCpp::Plugin::Lldb
