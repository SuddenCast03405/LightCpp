// JsDebugPlugin — the JavaScript/TypeScript DAP backend.
//
// js-debug (the adapter VS Code uses) is a Node script, not an executable:
// `dapDebugServer.js` listens on a TCP port and speaks DAP there. The host
// allocates the port and substitutes `{dapPort}`, so this plugin only has to
// find the script and the `node` that runs it.
//
// The script lives in the VS Code extension directory, which is where a user
// who wants js-debug already has it. No VS Code install means no profile:
// advertising a debugger that cannot start would turn "not installed" into a
// confusing failed session.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::JsDebug {

class JsDebugPlugin : public QObject,
                      public Plugin,
                      public DebuggerSupportProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::DebuggerSupportProvider)

public:
    explicit JsDebugPlugin(QObject* parent = nullptr);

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

    /// The newest `dapDebugServer.js` found in a VS Code extension directory,
    /// or empty. Public so the test suite can exercise the lookup.
    [[nodiscard]] static QString findDapDebugServer();

private:
    IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugin::JsDebug
