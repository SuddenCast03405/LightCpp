// GdbPlugin — GDB as a debugger contribution.
//
// The manifest has said "Linux / MinGW debugger backend" since the catalogue
// was written; the binary contained nothing. What a debugger plugin can own
// without re-implementing the session is its launch policy — which executable
// names mean "this is gdb", which arguments make it answer in a form the host
// can parse — plus its inspection dialect (GdbDialect.cpp): the MI commands
// behind locals, registers, backtrace, threads and expression evaluation.
//
// MI is that form. Plain gdb prints a human console; `--interpreter=mi2` makes
// it emit `^done`, `*stopped` and `=breakpoint-modified` records, which is what
// DebuggerController reads. `--quiet` drops the banner that would otherwise
// fill the debug pane with version text on every session.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "GdbDialect.hpp"
#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/DebuggerDialect.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::Gdb {

class GdbPlugin : public QObject,
                  public Plugin,
                  public DebuggerSupportProvider,
                  public DebuggerInspectorProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::DebuggerSupportProvider
                     LightCpp::Plugin::DebuggerInspectorProvider)

public:
    explicit GdbPlugin(QObject* parent = nullptr);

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
    [[nodiscard]] const DebuggerDialect*
    debuggerDialect(const QString& profileId) const override;
    [[nodiscard]] DebugSessionCapabilities
    sessionCapabilities(const QString& profileId) const override;
    [[nodiscard]] QList<DataVisualizerRule>
    dataVisualizers(const QString& profileId) const override;
    [[nodiscard]] bool supportsInspection(const QString& profileId) const override;

private:
    IdeServices* services_ = nullptr;
    GdbDialect dialect_;
};

}  // namespace LightCpp::Plugin::Gdb
