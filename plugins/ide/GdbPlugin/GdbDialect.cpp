// GdbDialect — GDB/MI as an inspection dialect.
//
// DebuggerSupportProvider already names gdb's launch arguments. This file adds
// the part of gdb the host cannot guess: which MI command answers "locals",
// "registers", "backtrace", "threads" and an expression, and how those
// answers are shaped.
//
// Commands are MI (`-stack-list-variables --simple-values`) rather than
// `-interpreter-exec console "info locals"` because MI results are the one
// gdb interface with a stable grammar: `variables=[{name="x",value="1"}]` is
// the same in gdb 8 and gdb 15, while `info locals` output drifts with the
// pretty-printer set and the locale.
//
// Values are requested with --simple-values, so `value` is the pretty-printed
// form the debugger would show interactively (which is what makes std::string
// and std::vector readable without the host knowing C++). The one thing that
// is *not* usable as-is is gdb's raw pointer/aggregate spelling, which is why
// summarize() trims references and flattens "0x... <Symbol>" to the symbol.

#include "GdbDialect.hpp"

#include <QRegularExpression>
#include <QStringList>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <algorithm>

namespace LightCpp::Plugin::Gdb {
namespace {

/// Unescape one MI c-string. gdb escapes `"` and `\` and passes other bytes
/// through; octal escapes are used for non-printable characters.
QString miUnescape(const QString& value)
{
    QString out;
    out.reserve(value.size());
    for (qsizetype i = 0; i < value.size(); ++i) {
        const QChar ch = value.at(i);
        if (ch != QLatin1Char('\\') || i + 1 >= value.size()) {
            out.append(ch);
            continue;
        }
        const QChar next = value.at(++i);
        switch (next.unicode()) {
        case 'n': out.append(QLatin1Char('\n')); break;
        case 't': out.append(QLatin1Char('\t')); break;
        case 'r': out.append(QLatin1Char('\r')); break;
        case '"': out.append(QLatin1Char('"')); break;
        case '\\': out.append(QLatin1Char('\\')); break;
        default:
            if (next.isDigit()) {
                // Octal escape: up to three digits, decodes to one byte.
                QString digits(next);
                while (digits.size() < 3 && i + 1 < value.size()
                       && value.at(i + 1).isDigit()
                       && value.at(i + 1) < QLatin1Char('8')) {
                    digits.append(value.at(++i));
                }
                out.append(QChar(static_cast<char16_t>(
                    digits.toInt(nullptr, 8))));
            } else {
                out.append(next);
            }
            break;
        }
    }
    return out;
}

/// Reads `name="value"` pairs from an MI tuple, skipping nested lists — the
/// values inspection cares about are always scalars.
QList<QPair<QString, QString>> miTupleFields(const QString& tuple)
{
    static const QRegularExpression field(
        QStringLiteral("(\\w+)=\"((?:[^\"\\\\]|\\\\.)*)\""));
    QList<QPair<QString, QString>> fields;
    auto it = field.globalMatch(tuple);
    while (it.hasNext()) {
        const auto match = it.next();
        fields.append({match.captured(1), miUnescape(match.captured(2))});
    }
    return fields;
}

/// The `{...}` tuple that starts at `begin`, counting nested braces so a
/// value like "{1, 2, 3}" inside the tuple does not end it early.
QString enclosingTuple(const QString& line, qsizetype begin)
{
    int depth = 0;
    for (qsizetype i = begin; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (ch == QLatin1Char('{')) {
            ++depth;
        } else if (ch == QLatin1Char('}')) {
            if (--depth == 0) {
                return line.mid(begin, i - begin + 1);
            }
        }
    }
    return line.mid(begin);
}

/// -stack-list-variables omits values for reference parameters (it cannot
/// print through a reference without evaluating). MI does print them in the
/// *stopped frame's args, so an argument with no value reports that printed
/// form when one was seen. Kept deliberately conservative: names are matched
/// exactly and the first occurrence wins.
///
/// A `-simple-values` entry with no `value` is an aggregate (a std::string, a
/// struct): MI will not expand it inline. Its printed form is one
/// -data-evaluate-expression away, which the host issues from
/// `fullValuesCommands()` — the honest first answer here is "not printed
/// inline", not "optimized out".
QString argumentPrintableForm(const QString& line, const QString& name)
{
    const QRegularExpression arg(
        QStringLiteral("\\{name=\"%1\",value=\"((?:[^\"\\\\]|\\\\.)*)\"")
            .arg(QRegularExpression::escape(name)));
    const auto match = arg.match(line);
    return match.hasMatch() ? miUnescape(match.captured(1))
                            : QStringLiteral("<no value>");
}

}  // namespace

QString GdbDialect::miString(const QString& value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return escaped;
}

QString GdbDialect::summarize(const QString& value, const QString& type)
{
    // `var={...}` and `var=0x55.. <Foo>` are what gdb prints for aggregates
    // and pointers; both exceed what a one-line list can show. Keep the
    // symbol of a pointer (that is the useful half) and leave the rest.
    static const QRegularExpression pointer(
        QStringLiteral("^(0x[0-9a-fA-F]+)\\s+<(.*)>$"));
    if (const auto match = pointer.match(value); match.hasMatch()) {
        return match.captured(1) + QStringLiteral(" <") + match.captured(2)
               + QLatin1Char('>');
    }
    Q_UNUSED(type);
    return value;
}

QStringList GdbDialect::inspectionCommands(DebugInspection what, int threadId,
                                           int frameLevel) const
{
    // Thread selection is its own command list (-thread-select), issued by the
    // host before asking; MI's -stack-list-* have no thread argument.
    Q_UNUSED(threadId);
    QStringList commands;
    // Frame selection first: gdb's -stack-list-* act on the selected frame,
    // and the host may be asking about a frame the user clicked.
    if (frameLevel > 0) {
        commands << QStringLiteral("-stack-select-frame %1").arg(frameLevel);
    }
    switch (what) {
    case DebugInspection::Locals:
        // Current frame only: frameLevel is not a gdb argument, the selection
        // above already made it current.
        commands << QStringLiteral("-stack-list-variables --simple-values")
                 << QStringLiteral("-stack-list-arguments --simple-values %1 %1")
                        .arg(qMax(frameLevel, 0));
        break;
    case DebugInspection::Registers:
        commands << QStringLiteral("-data-list-register-names")
                 << QStringLiteral("-data-list-register-values x");
        break;
    case DebugInspection::CallStack:
        // 32 is enough for the panel; deeper stacks are rare and the number is
        // a constant the plugin owns, not a host setting.
        commands << QStringLiteral("-stack-list-frames 0 32");
        break;
    case DebugInspection::Threads:
        commands << QStringLiteral("-thread-info");
        break;
    case DebugInspection::Evaluate:
        // Not a batch request: evaluateCommands() carries the expression.
        break;
    }
    return commands;
}

QStringList GdbDialect::evaluateCommands(const QString& expression,
                                         int frameLevel) const
{
    QStringList commands;
    if (frameLevel > 0) {
        commands << QStringLiteral("-stack-select-frame %1").arg(frameLevel);
    }
    commands << QStringLiteral("-data-evaluate-expression \"%1\"")
                    .arg(miString(expression));
    return commands;
}

QStringList GdbDialect::memoryCommands(const QString& address, int length) const
{
    // `x/<n>xb` walks bytes one at a time, which needs no alignment
    // assumption; the hex dump is assembled by the host from the numbers.
    const int count = length > 0 ? length : 64;
    return {QStringLiteral("-interpreter-exec console \"x/%1xb %2\"")
                .arg(count)
                .arg(miString(address))};
}

QStringList GdbDialect::disassemblyCommands(const QString& address) const
{
    if (address.isEmpty()) {
        return {QStringLiteral("-interpreter-exec console \"disassemble\"")};
    }
    return {QStringLiteral("-interpreter-exec console \"disassemble %1\"")
                .arg(miString(address))};
}

QString GdbDialect::threadSelectionCommands(int threadId) const
{
    return {QStringLiteral("-thread-select %1").arg(threadId)};
}

QString GdbDialect::frameSelectionCommands(int frameLevel) const
{
    return {QStringLiteral("-stack-select-frame %1").arg(frameLevel)};
}

QString GdbDialect::miAsyncCommand()
{
    // Verified against gdb 15.1 on this machine: without this, a
    // `-exec-interrupt` written while the target is running produced no MI
    // record at all (the command sat in the queue behind `-exec-run`); with
    // it, the target received SIGINT and gdb printed
    //   ~"Program received signal SIGINT, Interrupt."
    //   *stopped,...
    // The setting must be in effect *before* the program starts, so the host
    // sends it in the start batch rather than with the interrupt.
    return QStringLiteral("-gdb-set mi-async on");
}

QString GdbDialect::interruptCommand() const
{
    return QStringLiteral("-exec-interrupt");
}

DebuggerDialect::AttachPlan
GdbDialect::attachCommands(const AttachRequest& request) const
{
    AttachPlan plan;
    // Asynchronous mode first, in every branch that actually attaches: an
    // attached process is running, and without it the Pause button would sit
    // unread behind the target (measured: the same silence as an
    // un-interruptible -exec-run). Added per successful branch rather than
    // up front, so a refused plan comes back with no commands at all — a
    // caller that sees commands must be able to treat them as a complete
    // answer.
    switch (request.kind) {
    case AttachRequest::Kind::Process: {
        // A pid is all gdb needs: it reads the executable from /proc.
        const QString pid = request.target.trimmed();
        bool ok = false;
        const qint64 value = pid.toLongLong(&ok);
        if (!ok || value <= 0) {
            plan.reason = QStringLiteral("attach needs a process id");
            return plan;
        }
        plan.startCommands << miAsyncCommand();
        if (!request.executable.isEmpty()) {
            // Loading symbols first gives names in the backtrace the panel
            // will immediately ask for; a pid-only attach often lands in
            // libc with no source for several frames.
            plan.startCommands
                << QStringLiteral("-file-exec-and-symbols %1")
                       .arg(miString(request.executable));
        }
        plan.startCommands << QStringLiteral("-interpreter-exec console "
                                             "\"attach %1\"")
                                  .arg(value);
        return plan;
    }
    case AttachRequest::Kind::Core: {
        if (request.target.trimmed().isEmpty()) {
            plan.reason = QStringLiteral("attach needs a core file");
            return plan;
        }
        plan.startCommands << miAsyncCommand();
        // Order matters: gdb must know the executable before the core, or the
        // core's frames print as raw addresses.
        if (!request.executable.isEmpty()) {
            plan.startCommands
                << QStringLiteral("-file-exec-and-symbols %1")
                       .arg(miString(request.executable));
        }
        plan.startCommands
            << QStringLiteral("-interpreter-exec console \"core-file %1\"")
                   .arg(request.target.trimmed());
        return plan;
    }
    case AttachRequest::Kind::Remote:
        if (request.target.trimmed().isEmpty()) {
            plan.reason = QStringLiteral("attach needs a host:port or device");
            return plan;
        }
        plan.startCommands << miAsyncCommand();
        if (!request.executable.isEmpty()) {
            plan.startCommands
                << QStringLiteral("-file-exec-and-symbols %1")
                       .arg(miString(request.executable));
        }
        plan.startCommands
            << QStringLiteral("-target-select remote %1")
                   .arg(request.target.trimmed());
        return plan;
    }
    plan.reason = QStringLiteral("unsupported attach kind");
    return plan;
}

QStringList GdbDialect::fullValuesCommands(
    const QList<DebugValue>& inlineValues) const
{
    // One -data-evaluate-expression per aggregate, in the order the panel
    // shows them, so the replies line up with the requests without a map.
    QStringList commands;
    for (const DebugValue& value : inlineValues) {
        if (value.value == QLatin1String("<aggregate>")
            || value.value == QLatin1String("{...}")) {
            // gdb's own abbreviation for an aggregate; both spellings reach
            // here depending on whether the panel already annotated the row.
            commands << QStringLiteral("-data-evaluate-expression \"%1\"")
                            .arg(miString(value.name));
        }
    }
    return commands;
}

QList<DebugValue> GdbDialect::parseValues(DebugInspection what,
                                          const QStringList& outputLines) const
{
    QList<DebugValue> values;
    if (what == DebugInspection::Locals) {
        // variables=[{name="x",value="1"},{name="s",value="..."}]
        // and, from -stack-list-arguments:
        // stack-args=[frame={level="0",args=[{name="argc",value="1"}]}]
        // `type` may come before or after `value` (-simple-values omits type,
        // -stack-list-arguments puts it between name and value), so the value
        // is matched as "the rest of the tuple" rather than positionally.
        static const QRegularExpression entry(
            QStringLiteral("\\{name=\"((?:[^\"\\\\]|\\\\.)*)\""));
        QSet<QString> seen;
        for (const QString& raw : outputLines) {
            // Pretty-printed values carry escaped newlines; one variable per
            // physical line keeps "find the closing brace" honest.
            QString line = raw;
            line.replace(QStringLiteral("\\n"), QLatin1String(" "));
            line.remove(QLatin1String("\\r"));
            auto it = entry.globalMatch(line);
            while (it.hasNext()) {
                const auto match = it.next();
                DebugValue value;
                value.name = miUnescape(match.captured(1));
                // Find the tuple this name belongs to and read its value.
                const qsizetype begin = match.capturedStart(0);
                const QString tuple = enclosingTuple(line, begin);
                static const QRegularExpression valueField(
                    QStringLiteral("(?:^|,)value=\"((?:[^\"\\\\]|\\\\.)*)\""));
                static const QRegularExpression typeField(
                    QStringLiteral("(?:^|,)type=\"((?:[^\"\\\\]|\\\\.)*)\""));
                const auto valueMatch = valueField.match(tuple);
                // A reference parameter has no value in this reply (MI cannot
                // print through it here); *stopped's frame args carry the
                // printed form, so an argument falls back to that instead of
                // claiming the variable does not exist.
                if (valueMatch.hasMatch()) {
                    value.value =
                        summarize(miUnescape(valueMatch.captured(1)), QString());
                } else if (tuple.contains(QLatin1String("arg=\"1\""))) {
                    value.value = argumentPrintableForm(line, value.name);
                } else {
                    value.value = QStringLiteral("<aggregate>");
                }
                if (const auto typeMatch = typeField.match(tuple);
                    typeMatch.hasMatch()) {
                    value.type = miUnescape(typeMatch.captured(1));
                }
                if (value.name.isEmpty() || seen.contains(value.name)) {
                    continue;
                }
                seen.insert(value.name);
                values.append(value);
            }
        }
        return values;
    }
    if (what == DebugInspection::Evaluate) {
        // One ^done,value="..." per expression, in request order. The marker
        // line and the echoed command are not values and are skipped by the
        // prefix test.
        static const QRegularExpression done(
            QStringLiteral("^\\^done,value=\"((?:[^\"\\\\]|\\\\.)*)\""));
        for (const QString& line : outputLines) {
            const auto match = done.match(line.trimmed());
            if (!match.hasMatch()) {
                continue;
            }
            DebugValue value;
            value.name = QStringLiteral("#%1").arg(values.size());
            value.value = summarize(miUnescape(match.captured(1)), QString());
            values.append(value);
        }
        return values;
    }
    if (what == DebugInspection::Registers) {
        // host: names=["rax","rbx",...], values with
        // register-values=[{number="0",value="0x1"}]
        QStringList names;
        static const QRegularExpression nameList(
            QStringLiteral("register-names=\\[([^\\]]*)\\]"));
        static const QRegularExpression quoted(
            QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
        static const QRegularExpression regValue(
            QStringLiteral("\\{number=\"(\\d+)\",value=\"((?:[^\"\\\\]|\\\\.)*)\""));
        for (const QString& line : outputLines) {
            if (const auto match = nameList.match(line); match.hasMatch()) {
                auto it = quoted.globalMatch(match.captured(1));
                while (it.hasNext()) {
                    names << miUnescape(it.next().captured(1));
                }
            }
            auto it = regValue.globalMatch(line);
            while (it.hasNext()) {
                const auto match = it.next();
                DebugValue value;
                const int number = match.captured(1).toInt();
                value.name = (number >= 0 && number < names.size())
                                 ? names.at(number)
                                 : QStringLiteral("r%1").arg(number);
                value.value = miUnescape(match.captured(2));
                values.append(value);
            }
        }
        return values;
    }
    return values;
}

QList<DebugFrame> GdbDialect::parseFrames(const QStringList& outputLines) const
{
    // stack=[frame={level="0",addr="0x...",func="main",file="a.cpp",line="3"},
    //              frame={level="1",...}]
    static const QRegularExpression frame(
        QStringLiteral("frame=\\{((?:[^{}]|\\{(?:[^{}]|\\{[^{}]*\\})*\\})*)\\}"));
    QList<DebugFrame> frames;
    for (const QString& line : outputLines) {
        auto it = frame.globalMatch(line);
        while (it.hasNext()) {
            const auto match = it.next();
            DebugFrame parsed;
            // Scalar fields only: a frame's args=[...] is handled by the
            // locals parser, and miTupleFields ignores lists by design.
            for (const auto& [key, value] : miTupleFields(match.captured(1))) {
                if (key == QLatin1String("level")) {
                    parsed.level = value.toInt();
                } else if (key == QLatin1String("func")) {
                    parsed.function = value;
                } else if (key == QLatin1String("file")) {
                    parsed.file = value;
                } else if (key == QLatin1String("fullname")) {
                    // fullname is the absolute path; prefer it when present.
                    parsed.file = value;
                } else if (key == QLatin1String("line")) {
                    parsed.line = value.toInt() - 1;  // MI is 1-based
                } else if (key == QLatin1String("addr")) {
                    parsed.address = value;
                }
            }
            if (parsed.function.isEmpty() && parsed.file.isEmpty()) {
                continue;
            }
            // -stack-list-frames and *stopped can both arrive for one stop;
            // the panel wants one row per frame, not two.
            const auto sameFrame = std::find_if(
                frames.cbegin(), frames.cend(), [&parsed](const DebugFrame& f) {
                    return f.level == parsed.level;
                });
            if (sameFrame == frames.cend()) {
                frames.append(parsed);
            }
        }
    }
    return frames;
}

QList<DebugThread> GdbDialect::parseThreads(const QStringList& outputLines) const
{
    // threads=[{id="1",target-id="Thread 0x... (LWP 1)",frame={...},
    //           state="stopped"},...]
    static const QRegularExpression thread(
        QStringLiteral("\\{id=\"(\\d+)\""));
    static const QRegularExpression state(
        QStringLiteral("state=\"([^\"]*)\""));
    QList<DebugThread> threads;
    for (const QString& line : outputLines) {
        auto it = thread.globalMatch(line);
        while (it.hasNext()) {
            const auto match = it.next();
            DebugThread parsed;
            parsed.id = match.captured(1).toInt();
            // state and frame belong to the same record; take the first state
            // that follows this id.
            const QString tail = line.mid(match.capturedEnd(0));
            if (const auto stateMatch = state.match(tail); stateMatch.hasMatch()) {
                parsed.state = stateMatch.captured(1);
            }
            threads.append(parsed);
        }
    }
    return threads;
}

QString GdbDialect::formatMemoryDump(const QStringList& outputLines) const
{
    // `x/64xb` prints "0x7ffd...:\t0x01\t0x02 ...". Regroup into 16 bytes per
    // line with a printable column, which is the only reason to look at memory
    // byte by byte.
    // Both spellings gdb uses: "0x5555:" and "0x5555 <symbol>:".
    static const QRegularExpression address(
        QStringLiteral("^(0x[0-9a-fA-F]+)(?:\\s*<[^>]*>)?:"));
    // A byte is a standalone two-digit token: the "55" in "0x5555" must not
    // be read as one just because it follows "0x".
    static const QRegularExpression byte(
        QStringLiteral("(?:^|[\\s\\t])0x([0-9a-fA-F]{2})(?=[\\s\\t]|$)"));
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
        // Two shapes reach this function: the MI record (~"0x...:\t0x01 ...")
        // and the already-unwrapped text (0x...:<TAB>0x01 ...). The host now
        // delivers the second, but both are accepted so the dialect does not
        // depend on which one it is handed.
        QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("~\""))) {
            line = line.mid(2);
            if (line.endsWith(QLatin1Char('"'))) {
                line.chop(1);
            }
            line.replace(QStringLiteral("\\n"), QStringLiteral("\n"));
            line.replace(QStringLiteral("\\t"), QLatin1String(" "));
            line.replace(QStringLiteral("\\\""), QStringLiteral("\""));
        }
        // A literal backslash-t (what an MI-escaped record becomes) and a real
        // tab both separate the columns; the regexes below only know spaces.
        line.replace(QStringLiteral("\\t"), QChar(QLatin1Char(' ')));
        line.replace(QChar(QLatin1Char('\t')), QChar(QLatin1Char(' ')));
        line = line.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        // gdb prints the symbol after the address when it has one:
        // "0x5555... <_ZZ4mainE7counter>:\t0x07\t...".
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

QString GdbDialect::formatDisassembly(const QStringList& outputLines) const
{
    // gdb's `disassemble` output is already aligned; pass it through minus
    // the MI console wrapper the caller stripped.
    QStringList cleaned;
    for (const QString& line : outputLines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            cleaned << trimmed;
        }
    }
    return cleaned.join(QLatin1Char('\n'));
}

}  // namespace LightCpp::Plugin::Gdb
