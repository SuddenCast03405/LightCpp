// GdbDialect — GDB/MI as an inspection dialect. See DebuggerDialect.hpp for
// why the host owns the session and the plugin owns the command spelling.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/DebuggerDialect.hpp"

namespace LightCpp::Plugin::Gdb {

class GdbDialect final : public DebuggerDialect {
public:
    // --- commands ----------------------------------------------------------
    [[nodiscard]] QStringList
    inspectionCommands(DebugInspection what, int threadId,
                       int frameLevel) const override;
    [[nodiscard]] QStringList
    evaluateCommands(const QString& expression, int frameLevel) const override;
    [[nodiscard]] QStringList
    fullValuesCommands(const QList<DebugValue>& inlineValues) const override;
    [[nodiscard]] QStringList
    memoryCommands(const QString& address, int length) const override;
    [[nodiscard]] QStringList
    disassemblyCommands(const QString& address) const override;
    [[nodiscard]] QString threadSelectionCommands(int threadId) const override;
    [[nodiscard]] QString frameSelectionCommands(int frameLevel) const override;

    /// `-exec-interrupt`, which only works once MI is in asynchronous mode.
    /// The host sends the enabling `-gdb-set mi-async on` at session start
    /// (see miAsyncCommand()): measured on gdb 15, with the default
    /// synchronous mode the command is silently dropped while the target
    /// runs, and with mi-async on the target receives SIGINT and stops.
    [[nodiscard]] QString interruptCommand() const override;

    /// The MI command that turns asynchronous mode on. Exposed separately
    /// because the host has to send it before the first run, not with the
    /// interrupt.
    [[nodiscard]] static QString miAsyncCommand();

    /// gdb attaches with console commands: `attach <pid>` for a process,
    /// `file` + `core-file` for a post-mortem image, `target remote` for a
    /// stub. The executable has to be loaded first for the symbol names to
    /// resolve, which is why the core case sends both.
    [[nodiscard]] AttachPlan
    attachCommands(const AttachRequest& request) const override;

    // --- parsing -----------------------------------------------------------
    [[nodiscard]] QList<DebugValue>
    parseValues(DebugInspection what,
                const QStringList& outputLines) const override;
    [[nodiscard]] QList<DebugFrame>
    parseFrames(const QStringList& outputLines) const override;
    [[nodiscard]] QList<DebugThread>
    parseThreads(const QStringList& outputLines) const override;
    [[nodiscard]] QString
    formatMemoryDump(const QStringList& outputLines) const override;
    [[nodiscard]] QString
    formatDisassembly(const QStringList& outputLines) const override;

    /// MI string escaping for a value inside a quoted argument. Public so the
    /// tests can check the escaping on its own.
    [[nodiscard]] static QString miString(const QString& value);

    /// Trim one printed value to what a one-line list can show: a pointer
    /// keeps its symbol, aggregates keep the debugger's abbreviation.
    [[nodiscard]] static QString summarize(const QString& value,
                                           const QString& type);
};

}  // namespace LightCpp::Plugin::Gdb
