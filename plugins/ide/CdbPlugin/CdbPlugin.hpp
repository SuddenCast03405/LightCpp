// CdbPlugin — cdb.exe as a debugger contribution.
//
// cdb is the console front end of the Windows debugger engine and the only
// one that understands MSVC build output without a Visual Studio installation
// behind it. Its console is line-oriented (`0:000>` prompt), which is what the
// host parses.
//
// `-lines` matters: without it cdb resolves breakpoints only by symbol, and a
// source-line breakpoint the user clicked in the editor would never be hit.
// `-y` (symbol path) is deliberately not passed — a local debug build has its
// PDB next to the binary, and pointing at a symbol server would slow every
// session down for nothing.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "CdbDialect.hpp"
#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/DebuggerDialect.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::Cdb {

class CdbPlugin : public QObject,
                  public Plugin,
                  public DebuggerSupportProvider,
                  public DebuggerInspectorProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::DebuggerSupportProvider
                     LightCpp::Plugin::DebuggerInspectorProvider)

public:
    explicit CdbPlugin(QObject* parent = nullptr);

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
    CdbDialect dialect_;
};

}  // namespace LightCpp::Plugin::Cdb
