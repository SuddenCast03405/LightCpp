// LldbPlugin — LLDB as a debugger contribution.
//
// LLDB's classic console is already line-oriented enough for the host to
// parse (the (lldb) prompt delimits each answer), so no launch flag is needed
// to make it usable — the target path is simply its last argument. macOS
// ships lldb with the developer tools, which is why this plugin is the
// default there even though gdb has the higher general rank: the host tries
// the kit's own directory first and only then the table's order.
//
// lldb-mi is accepted as another spelling of the same engine: it is an MI
// front end over the same debugger, and a machine that has only that binary
// should still be able to debug.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "LldbDialect.hpp"
#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/DebuggerDialect.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::Lldb {

class LldbPlugin : public QObject,
                   public Plugin,
                   public DebuggerSupportProvider,
                   public DebuggerInspectorProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::DebuggerSupportProvider
                     LightCpp::Plugin::DebuggerInspectorProvider)

public:
    explicit LldbPlugin(QObject* parent = nullptr);

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    // --- DebuggerSupportProvider -------------------------------------------
    [[nodiscard]] QList<DebuggerProfile> debuggerProfiles() const override;
    [[nodiscard]] QString identify(const QString& program) const override;
    [[nodiscard]] QString
    resolveExecutable(const QString& profileId,
                      const QStringList& searchDirectories) const override;

    // --- DebuggerInspectorProvider -----------------------------------------
    [[nodiscard]] DebugSessionCapabilities
    sessionCapabilities(const QString& profileId) const override;
    [[nodiscard]] QList<DataVisualizerRule>
    dataVisualizers(const QString& profileId) const override;
    [[nodiscard]] const DebuggerDialect*
    debuggerDialect(const QString& profileId) const override;

private:
    IdeServices* services_ = nullptr;
    LldbDialect dialect_;
};

}  // namespace LightCpp::Plugin::Lldb
