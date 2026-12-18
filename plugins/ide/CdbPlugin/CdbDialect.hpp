// CdbDialect — cdb.exe's console as an inspection dialect.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/DebuggerDialect.hpp"

namespace LightCpp::Plugin::Cdb {

class CdbDialect final : public DebuggerDialect {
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

    /// `Break` — cdb's own interrupt, accepted while the target runs.
    [[nodiscard]] QString interruptCommand() const override;

    /// cdb attaches with `.attach <pid>` (0 = the first process it finds),
    /// `.opendump` for a crash dump, `.restart` + `.server`/`.remote` for a
    /// debugging server. `.sympath`/`.lines` are already set at session start.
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

    /// The value from `?? expr`, whose reply is not a value list.
    [[nodiscard]] static DebugValue parseEvaluation(const QStringList& outputLines);
};

}  // namespace LightCpp::Plugin::Cdb
