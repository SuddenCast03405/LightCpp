// VsDebuggerPlugin — vsdbg (Visual Studio's DAP adapter) as a debugger
// backend.
//
// vsdbg.exe is the Visual Studio debugger engine packaged as a standalone
// adapter: `--interpreter=vscode` makes it speak Content-Length framed DAP on
// stdin/stdout instead of its native console. That is the transport the host
// already drives, so this plugin contributes only the profile — the session,
// breakpoints and inspection requests stay in the host.
//
// vsdbg is not installed by Visual Studio itself; the copies worth finding
// ship with the C++ extension (`debugAdapters/vsdbg/bin`) and the C#
// extension (which downloads it into `~/.vsdbg`). The profile is advertised
// unconditionally because the executable itself is the adapter: when none is
// installed resolveExecutable() answers empty and the host moves on.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::VsDebugger {

class VsDebuggerPlugin : public QObject,
                         public Plugin,
                         public DebuggerSupportProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::DebuggerSupportProvider)

public:
    explicit VsDebuggerPlugin(QObject* parent = nullptr);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    [[nodiscard]] QList<DebuggerProfile> debuggerProfiles() const override;
    [[nodiscard]] QString identify(const QString& program) const override;
    [[nodiscard]] QString
    resolveExecutable(const QString& profileId,
                      const QStringList& searchDirectories) const override;
    [[nodiscard]] DebugProtocolKind
    protocolKind(const QString& profileId) const override;

private:
    /// The vsdbg executable found on this machine, or empty.
    [[nodiscard]] static QString findVsdbg();

    IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugin::VsDebugger
