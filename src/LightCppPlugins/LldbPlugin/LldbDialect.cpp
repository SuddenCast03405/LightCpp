// LldbDialect — LLDB's classic console as an inspection dialect.
//
// LLDB answers in human-readable text, not in a grammar, so this dialect keeps
// the parsing close to the specific command it issued: `frame variable`,
// `register read`, `bt` and `thread list` each produce one documented layout,
// and each parser below expects exactly that layout and nothing else.
//
// One deliberate choice: every command carries `-n False` (no colour). LLDB
// turns on ANSI colour whenever it believes the output reaches a terminal, and
// a colour escape inside a frame line would corrupt the file path the host
// uses to jump to source.

#include "LldbDialect.hpp"

#include <QRegularExpression>
#include <QStringList>

namespace LightCpp::Plugin::Lldb {
namespace {

/// Strip ANSI escapes defensively: `-n False` should make them unnecessary,
/// but a `.lldbinit` the user owns can re-enable them after our flag.
QString stripAnsi(const QString& line)
{
    static const QRegularExpression ansi(
        QStringLiteral("\\x1b\\[[0-9;]*[A-Za-z]"));
    QString out = line;
    out.remove(ansi);
    return out;
}

/// "    x = 42" / "    s = \"hi\"" — LLDB's frame variable layout. A line
/// without the two-space indent is part of the previous value's expansion
/// (a struct's members), which the panel does not need.
bool parseFrameVariable(const QString& line, DebugValue* out)
{
    const QRegularExpression re(QStringLiteral("^\\s{2,4}([A-Za-z_][\\w:.\\->\\[\\]]*) = ?(.*)$"));
    const auto match = re.match(line);
    if (!match.hasMatch()) {
        return false;
    }
    out->name = match.captured(1);
    out->value = match.captured(2).trimmed();
    return true;
}

}  // namespace

QStringList LldbDialect::inspectionCommands(DebugInspection what, int threadId,
                                            int frameLevel) const
{
    Q_UNUSED(threadId);
    QStringList commands;
    if (frameLevel > 0) {
        commands << QStringLiteral("frame select %1 -n False").arg(frameLevel);
    }
    switch (what) {
    case DebugInspection::Locals:
        // -s hides synthetic/std:: internals; -A adds arguments, which is what
        // a user expects to see next to locals.
        commands << QStringLiteral("frame variable -A -s -n False");
        break;
    case DebugInspection::Registers:
        commands << QStringLiteral("register read -n False");
        break;
    case DebugInspection::CallStack:
        commands << QStringLiteral("bt -n False");
        break;
    case DebugInspection::Threads:
        commands << QStringLiteral("thread list -n False");
        break;
    case DebugInspection::Evaluate:
        // Not a batch request: evaluateCommands() carries the expression.
        break;
    }
    return commands;
}

QStringList LldbDialect::evaluateCommands(const QString& expression,
                                          int frameLevel) const
{
    QStringList commands;
    if (frameLevel > 0) {
        commands << QStringLiteral("frame select %1 -n False").arg(frameLevel);
    }
    // `expression` (not `p`) because it prints the result without the
    // "$0 = " pseudo-variable prefix on recent LLDB versions; the parser
    // tolerates the prefix anyway.
    commands << QStringLiteral("expression -n False -- %1").arg(expression);
    return commands;
}

QStringList LldbDialect::memoryCommands(const QString& address, int length) const
{
    const int count = length > 0 ? length : 64;
    return {QStringLiteral("memory read -f x -c %1 -- %2").arg(count).arg(address)};
}

QStringList LldbDialect::disassemblyCommands(const QString& address) const
{
    if (address.isEmpty()) {
        return {QStringLiteral("disassemble -n False -p")};
    }
    return {QStringLiteral("disassemble -n False -s %1").arg(address)};
}

QString LldbDialect::threadSelectionCommands(int threadId) const
{
    return {QStringLiteral("thread select %1").arg(threadId)};
}

QString LldbDialect::frameSelectionCommands(int frameLevel) const
{
    return {QStringLiteral("frame select %1 -n False").arg(frameLevel)};
}

QString LldbDialect::interruptCommand() const
{
    // lldb reads its console command interpreter asynchronously by default, so
    // this reaches the running process without gdb's mi-async opt-in.
    return QStringLiteral("process interrupt");
}

DebuggerDialect::AttachPlan
LldbDialect::attachCommands(const AttachRequest& request) const
{
    AttachPlan plan;
    switch (request.kind) {
    case AttachRequest::Kind::Process: {
        const QString pid = request.target.trimmed();
        bool ok = false;
        const qint64 value = pid.toLongLong(&ok);
        if (!ok || value <= 0) {
            plan.reason = QStringLiteral("attach needs a process id");
            return plan;
        }
        plan.startCommands << QStringLiteral("process attach --pid %1").arg(value);
        return plan;
    }
    case AttachRequest::Kind::Core:
        if (request.target.trimmed().isEmpty()) {
            plan.reason = QStringLiteral("attach needs a core file");
            return plan;
        }
        // lldb takes the executable on its own command line (the host passes
        // it), so `process attach --core` only has to name the image.
        plan.startCommands
            << QStringLiteral("process attach --core %1").arg(request.target.trimmed());
        return plan;
    case AttachRequest::Kind::Remote:
        if (request.target.trimmed().isEmpty()) {
            plan.reason = QStringLiteral("attach needs a host:port or device");
            return plan;
        }
        // `gdb-remote` is the right verb for a gdbserver-style stub; a bare
        // `process connect` also exists but does not accept the same target
        // syntax, and gdbserver is what this path is for.
        plan.startCommands
            << QStringLiteral("gdb-remote %1").arg(request.target.trimmed());
        return plan;
    }
    plan.reason = QStringLiteral("unsupported attach kind");
    return plan;
}

QList<DebugValue> LldbDialect::parseValues(DebugInspection what,
                                           const QStringList& outputLines) const
{
    QList<DebugValue> values;
    if (what == DebugInspection::Locals) {
        for (const QString& raw : outputLines) {
            DebugValue value;
            if (parseFrameVariable(stripAnsi(raw), &value)) {
                values.append(value);
            }
        }
        return values;
    }
    if (what == DebugInspection::Registers) {
        // "     rax = 0x0000000000000001"
        static const QRegularExpression re(
            QStringLiteral("^\\s*([a-z][a-z0-9]*)\\s*=\\s*(.+?)\\s*$"));
        for (const QString& raw : outputLines) {
            const auto match = re.match(stripAnsi(raw));
            if (!match.hasMatch()) {
                continue;
            }
            DebugValue value;
            value.name = match.captured(1);
            value.value = match.captured(2);
            values.append(value);
        }
        return values;
    }
    return values;
}

QList<DebugFrame> LldbDialect::parseFrames(const QStringList& outputLines) const
{
    //   * frame #0: 0x0000000100003f50 app`main at main.cpp:8:5
    //     frame #1: 0x00007fff20125c8e libdyld.dylib`start + 1
    static const QRegularExpression frame(
        QStringLiteral("frame #(\\d+):\\s+(0x[0-9a-fA-F]+)\\s+(.+)$"));
    static const QRegularExpression at(
        QStringLiteral("^(.*?)(?:`(.*))? at (.+):(\\d+)(?::\\d+)?\\s*$"));
    QList<DebugFrame> frames;
    for (const QString& raw : outputLines) {
        const QString line = stripAnsi(raw);
        const auto match = frame.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        DebugFrame parsed;
        parsed.level = match.captured(1).toInt();
        parsed.address = match.captured(2);
        const QString rest = match.captured(3).trimmed();
        const auto atMatch = at.match(rest);
        if (atMatch.hasMatch()) {
            parsed.function = atMatch.captured(2).isEmpty()
                                  ? atMatch.captured(1).trimmed()
                                  : atMatch.captured(2).trimmed();
            parsed.file = atMatch.captured(3);
            parsed.line = atMatch.captured(4).toInt() - 1;  // LLDB is 1-based
        } else {
            // No source (system library): "libdyld.dylib`start + 1".
            const QStringList parts = rest.split(QLatin1Char('`'),
                                                 Qt::KeepEmptyParts);
            parsed.function = (parts.size() > 1 ? parts.at(1) : parts.first())
                                  .trimmed();
        }
        frames.append(parsed);
    }
    return frames;
}

QList<DebugThread> LldbDialect::parseThreads(const QStringList& outputLines) const
{
    // "  thread #1: tid = 0x1a2b, 0x0000000100003f50 app`main ..., stop reason = breakpoint 1.1"
    static const QRegularExpression thread(
        QStringLiteral("^\\s*(?:\\*|\\s) thread #(\\d+):\\s*(.*)$"));
    static const QRegularExpression reason(
        QStringLiteral("stop reason = (.+)$"));
    static const QRegularExpression function(
        QStringLiteral("`([^`\\s]+)"));
    QList<DebugThread> threads;
    for (const QString& raw : outputLines) {
        const QString line = stripAnsi(raw);
        const auto match = thread.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        DebugThread parsed;
        parsed.id = match.captured(1).toInt();
        const QString tail = match.captured(2);
        const auto reasonMatch = reason.match(tail);
        parsed.state = reasonMatch.hasMatch() ? reasonMatch.captured(1).trimmed()
                                              : QStringLiteral("running");
        const auto functionMatch = function.match(tail);
        if (functionMatch.hasMatch()) {
            parsed.name = functionMatch.captured(1);
        }
        threads.append(parsed);
    }
    return threads;
}

QString LldbDialect::formatMemoryDump(const QStringList& outputLines) const
{
    // `memory read -f x -c n` prints one or more "0x...: 0x01 0x02 ..." rows.
    // Bytes are regrouped into 16 per line so both engines read alike, with a
    // printable column on the right — the reason to look at memory at all.
    static const QRegularExpression address(
        QStringLiteral("^(0x[0-9a-fA-F]+):"));
    static const QRegularExpression byte(
        QStringLiteral("0x([0-9a-fA-F]{2})"));
    QString out;
    QString current;
    QStringList bytes;
    const auto flushRow = [&out](const QString& prefix, const QStringList& row) {
        QString hex;
        QString text;
        for (const QString& b : row) {
            hex += b + QLatin1Char(' ');
            bool ok = false;
            const int value = b.toInt(&ok, 16);
            text += (ok && value >= 0x20 && value < 0x7f)
                        ? QLatin1Char(static_cast<char>(value))
                        : QLatin1Char('.');
        }
        out += prefix + QStringLiteral("  ")
               + hex.leftJustified(48, QLatin1Char(' ')) + QLatin1Char(' ')
               + text + QLatin1Char('\n');
    };
    for (const QString& raw : outputLines) {
        const QString line = stripAnsi(raw);
        const auto addressMatch = address.match(line);
        if (!addressMatch.hasMatch()) {
            continue;
        }
        if (!bytes.isEmpty()) {
            flushRow(current, bytes);
            bytes.clear();
        }
        current = addressMatch.captured(1);
        auto it = byte.globalMatch(line);
        while (it.hasNext()) {
            bytes << it.next().captured(1);
        }
    }
    if (!bytes.isEmpty()) {
        flushRow(current, bytes);
    }
    return out;
}

QString LldbDialect::formatDisassembly(const QStringList& outputLines) const
{
    QStringList cleaned;
    for (const QString& raw : outputLines) {
        const QString line = stripAnsi(raw).trimmed();
        if (!line.isEmpty()) {
            cleaned << line;
        }
    }
    return cleaned.join(QLatin1Char('\n'));
}

}  // namespace LightCpp::Plugin::Lldb
