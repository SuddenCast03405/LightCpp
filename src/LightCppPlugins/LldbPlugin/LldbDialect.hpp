// LldbDialect — LLDB's classic console as an inspection dialect. See
// DebuggerDialect.hpp for the split; this header only declares the commands.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/DebuggerDialect.hpp"

namespace LightCpp::Plugin::Lldb {

class LldbDialect final : public DebuggerDialect {
public:
    [[nodiscard]] QStringList
    inspectionCommands(DebugInspection what, int threadId,
                       int frameLevel) const override;
    [[nodiscard]] QStringList
    evaluateCommands(const QString& expression, int frameLevel) const override;
    [[nodiscard]] QStringList
    memoryCommands(const QString& address, int length) const override;
    [[nodiscard]] QStringList
    disassemblyCommands(const QString& address) const override;
    [[nodiscard]] QString threadSelectionCommands(int threadId) const override;
    [[nodiscard]] QString frameSelectionCommands(int frameLevel) const override;

    /// `process interrupt`. lldb's console is synchronous like gdb's, but
    /// unlike gdb it does accept an interrupt while the target runs, so no
    /// async opt-in is needed first.
    [[nodiscard]] QString interruptCommand() const override;

    /// `process attach --pid`, `--core`, or `--name` for a remote stub's
    /// `gdb-remote host:port`. Symbols come from the session's target, which
    /// the host sets by launching lldb with the executable as its argument.
    [[nodiscard]] AttachPlan
    attachCommands(const AttachRequest& request) const override;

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
};

}  // namespace LightCpp::Plugin::Lldb
