// CdbDialect — cdb.exe's console as an inspection dialect.
//
// cdb is the least grammatical of the three. `dv` (display variables), `r`
// (registers), `k` (backtrace) and `~` (threads) all print fixed-width text
// whose exact alignment is not promised anywhere, so each parser here is
// written to survive the variation that actually exists between WinDbg
// versions: variable whitespace, optional type columns, and frame numbers
// that are printed without leading zeros.
//
// Frame selection is `frame=<n>` followed by re-reading `dv`; cdb's `frame`
// without an argument prints the current one, so the numbered form is the
// only one worth emitting.

#include "CdbDialect.hpp"

#include <QRegularExpression>
#include <QStringList>

namespace LightCpp::Plugin::Cdb {

QStringList CdbDialect::inspectionCommands(DebugInspection what, int threadId,
                                           int frameLevel) const
{
    Q_UNUSED(threadId);
    QStringList commands;
    if (frameLevel > 0) {
        commands << QStringLiteral("frame %1").arg(frameLevel);
    }
    switch (what) {
    case DebugInspection::Locals:
        commands << QStringLiteral("dv /t /v");
        break;
    case DebugInspection::Registers:
        commands << QStringLiteral("r");
        break;
    case DebugInspection::CallStack:
        commands << QStringLiteral("k");
        break;
    case DebugInspection::Threads:
        commands << QStringLiteral("~");
        break;
    case DebugInspection::Evaluate:
        // Not a batch request: evaluateCommands() carries the expression.
        break;
    }
    return commands;
}

QStringList CdbDialect::evaluateCommands(const QString& expression,
                                         int frameLevel) const
{
    QStringList commands;
    if (frameLevel > 0) {
        commands << QStringLiteral("frame %1").arg(frameLevel);
    }
    // `??` prints the value of a C++ expression; the result is echoed as
    // "Evaluate expression: <value> = ..." which parseValues() recognises.
    commands << QStringLiteral("?? %1").arg(expression);
    return commands;
}

QStringList CdbDialect::memoryCommands(const QString& address, int length) const
{
    const int count = length > 0 ? length : 64;
    // `db` prints 16 bytes per row with an ASCII column, which the panel can
    // show as-is.
    return {QStringLiteral("db %1 L?%2").arg(address).arg(count)};
}

QStringList CdbDialect::disassemblyCommands(const QString& address) const
{
    if (address.isEmpty()) {
        return {QStringLiteral(".lines -e"), QStringLiteral("u .")};
    }
    return {QStringLiteral(".lines -e"), QStringLiteral("u %1 L20").arg(address)};
}

QString CdbDialect::threadSelectionCommands(int threadId) const
{
    return {QStringLiteral("~%1s").arg(threadId)};
}

QString CdbDialect::frameSelectionCommands(int frameLevel) const
{
    return {QStringLiteral("frame %1").arg(frameLevel)};
}

QString CdbDialect::interruptCommand() const
{
    // cdb's console keeps reading while the target runs, so Break (or Ctrl+C,
    // which is the same request) is accepted at any point.
    return QStringLiteral("Break");
}

DebuggerDialect::AttachPlan
CdbDialect::attachCommands(const AttachRequest& request) const
{
    AttachPlan plan;
    switch (request.kind) {
    case AttachRequest::Kind::Process: {
        const QString pid = request.target.trimmed();
        bool ok = false;
        const qint64 value = pid.toLongLong(&ok);
        if (!ok || value < 0) {
            plan.reason = QStringLiteral("attach needs a process id");
            return plan;
        }
        // 0 means "the only process of that name" to cdb, which is how you
        // attach by name: .attach 0 names it via .process.
        plan.startCommands << QStringLiteral(".attach %1").arg(value);
        return plan;
    }
    case AttachRequest::Kind::Core:
        if (request.target.trimmed().isEmpty()) {
            plan.reason = QStringLiteral("attach needs a dump file");
            return plan;
        }
        // .opendump loads a user-mode or kernel dump; cdb needs .lines and a
        // symbol path to resolve frames, both set at session start.
        plan.startCommands
            << QStringLiteral(".opendump %1").arg(request.target.trimmed());
        return plan;
    case AttachRequest::Kind::Remote:
        if (request.target.trimmed().isEmpty()) {
            plan.reason = QStringLiteral("attach needs a connection string");
            return plan;
        }
        // `.remote <transport>=<target>` is the debugging-server client;
        // "tcp:server=...,port=..." is what .server writes on the other side.
        plan.startCommands
            << QStringLiteral(".remote %1").arg(request.target.trimmed());
        return plan;
    }
    plan.reason = QStringLiteral("unsupported attach kind");
    return plan;
}

QList<DebugValue> CdbDialect::parseValues(DebugInspection what,
                                          const QStringList& outputLines) const
{
    QList<DebugValue> values;
    if (what == DebugInspection::Locals) {
        // `dv /t /v` prints, per line:
        //   E:\proj\main.cpp @ 8:  int argc = 0n1
        //                          int x = 0n42
        // The "file @ line:" prefix appears on the first line after a frame
        // change; subsequent lines are just the declaration.
        static const QRegularExpression declaration(
            QStringLiteral("^\\s*(?:[A-Za-z]:\\\\[^@]*@\\s*\\d+:\\s*)?"
                           "(?:class|struct|union|enum)?\\s*"
                           "([A-Za-z_][\\w:]*(?:\\s*<[^>]*>)?(?:\\s*[\\*&])*)\\s+"
                           "([A-Za-z_]\\w*)\\s*=\\s*(.*)$"));
        for (const QString& line : outputLines) {
            const auto match = declaration.match(line);
            if (!match.hasMatch()) {
                continue;
            }
            DebugValue value;
            value.type = match.captured(1).trimmed();
            value.name = match.captured(2);
            value.value = match.captured(3).trimmed();
            values.append(value);
        }
        return values;
    }
    if (what == DebugInspection::Registers) {
        // "rax=0000000000000000 rbx=0000000000000074" — 2 or 4 pairs per line.
        static const QRegularExpression pair(
            QStringLiteral("([a-z][a-z0-9]{1,3})=([0-9a-fA-F`]+)"));
        for (const QString& line : outputLines) {
            auto it = pair.globalMatch(line);
            while (it.hasNext()) {
                const auto match = it.next();
                DebugValue value;
                value.name = match.captured(1);
                value.value = QStringLiteral("0x")
                              + QString(match.captured(2)).remove(QLatin1Char('`'));
                values.append(value);
            }
        }
        return values;
    }
    return values;
}

DebugValue CdbDialect::parseEvaluation(const QStringList& outputLines)
{
    // "Evaluate expression: 42 = 00000000`0000002a". The left side is the
    // decimal rendering cdb gives to integers; when it is empty only the hex
    // value is printed, and then that is all there is to report.
    static const QRegularExpression evaluated(
        QStringLiteral("Evaluate expression:\\s*(.*?)\\s*=\\s*([0-9a-fA-F`]+)\\s*$"));
    for (const QString& line : outputLines) {
        const auto match = evaluated.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        DebugValue value;
        const QString decimal = match.captured(1).trimmed();
        value.value = decimal.isEmpty()
                          ? QStringLiteral("0x")
                                + QString(match.captured(2)).remove(QLatin1Char('`'))
                          : decimal;
        return value;
    }
    return {};
}

QList<DebugFrame> CdbDialect::parseFrames(const QStringList& outputLines) const
{
    //  # Child-SP          RetAddr           Call Site
    // 00 000000d0`a9f1f4e8 00007ff6`1a2b1c30 app!main+0x24 [E:\proj\main.cpp @ 8]
    static const QRegularExpression frame(
        QStringLiteral("^\\s*([0-9a-f]{1,2})\\s+([0-9a-fA-F`]+)\\s+"
                       "([0-9a-fA-F`]+)\\s+(\\S+)(.*)$"));
    static const QRegularExpression source(
        QStringLiteral("\\[([A-Za-z]:\\\\[^@\\]]+?)\\s*@\\s*(\\d+)\\]"));
    QList<DebugFrame> frames;
    for (const QString& line : outputLines) {
        const auto match = frame.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        DebugFrame parsed;
        parsed.level = match.captured(1).toInt(nullptr, 16);
        QString callSite = match.captured(4);
        // "app!main+0x24" — keep the module-qualified function name.
        if (callSite.contains(QLatin1Char('!'))) {
            callSite = callSite.section(QLatin1Char('+'), 0, 0);
        }
        parsed.function = callSite;
        if (const auto sourceMatch = source.match(match.captured(5));
            sourceMatch.hasMatch()) {
            parsed.file = sourceMatch.captured(1);
            parsed.line = sourceMatch.captured(2).toInt() - 1;
        }
        frames.append(parsed);
    }
    return frames;
}

QList<DebugThread> CdbDialect::parseThreads(const QStringList& outputLines) const
{
    // "   1  id: 1a2c.3d40 Teb: 000000d0`a9f1f000 Win32Thread: 0000000000000000 RUNNING"
    static const QRegularExpression threadId(
        QStringLiteral("^\\s*(\\d+)\\s+id:\\s*([0-9a-f]+)\\.[0-9a-f]+"));
    static const QRegularExpression state(
        QStringLiteral("\\b(RUNNING|WAIT|READY|STANDBY|TERMINATED)\\b"));
    QList<DebugThread> threads;
    for (const QString& line : outputLines) {
        const auto idMatch = threadId.match(line);
        if (!idMatch.hasMatch()) {
            continue;
        }
        DebugThread parsed;
        parsed.id = idMatch.captured(1).toInt();
        if (const auto stateMatch = state.match(line); stateMatch.hasMatch()) {
            parsed.state = stateMatch.captured(1).toLower();
        }
        threads.append(parsed);
    }
    return threads;
}

QString CdbDialect::formatMemoryDump(const QStringList& outputLines) const
{
    // `db` already prints "address  hex...  ascii"; keep the rows that start
    // with a 16-digit address and drop the command echo.
    static const QRegularExpression row(
        QStringLiteral("^[0-9a-f]{8}`[0-9a-f]{8}\\s"));
    QStringList rows;
    for (const QString& line : outputLines) {
        if (row.match(line).hasMatch()) {
            rows << line;
        }
    }
    return rows.join(QLatin1Char('\n'));
}

QString CdbDialect::formatDisassembly(const QStringList& outputLines) const
{
    static const QRegularExpression row(QStringLiteral("^[0-9a-f]{8}`[0-9a-f]{8}\\s"));
    QStringList rows;
    for (const QString& line : outputLines) {
        const QString trimmed = line.trimmed();
        if (row.match(trimmed).hasMatch() || line.startsWith(QLatin1String("    "))) {
            rows << line;
        }
    }
    return rows.join(QLatin1Char('\n'));
}

}  // namespace LightCpp::Plugin::Cdb
