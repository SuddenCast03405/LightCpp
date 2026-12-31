// DapProtocol — implementation. See the header for the framing contract.

#include "LightCpp/App/Debug/DapProtocol.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace LightCpp::App::Dap {
namespace {

/// A Content-Length that asks for more than this is a corrupt stream, not a
/// packet: allocating it would turn a bad byte into a hang.
constexpr qsizetype kMaxPacketBytes = 64 * 1024 * 1024;

QString normalizedPath(QString path)
{
    path = QDir::fromNativeSeparators(path);
    // fromNativeSeparators() uses the *host's* separator, so a Windows path
    // parsed on Linux (tests, or a remote adapter) would keep backslashes.
    if (path.size() >= 3 && path.at(1) == QLatin1Char(':')
        && path.at(2) == QLatin1Char('\\')) {
        path.replace(QLatin1Char('\\'), QLatin1Char('/'));
    }
    return QDir::cleanPath(path);
}

QString stringOf(const QJsonObject& object, const char* key)
{
    return object.value(QLatin1String(key)).toString();
}

int intOf(const QJsonObject& object, const char* key, int fallback = 0)
{
    const QJsonValue value = object.value(QLatin1String(key));
    return value.isDouble() ? value.toInt(fallback) : fallback;
}

/// DAP positions are 1-based unless initialize negotiated otherwise. The
/// host always asks for the default, so the subtraction lives here.
int zeroBased(int oneBased)
{
    return oneBased > 0 ? oneBased - 1 : 0;
}

}  // namespace

QByteArray encodePacket(const QJsonObject& message)
{
    const QByteArray json = QJsonDocument(message).toJson(QJsonDocument::Compact);
    QByteArray packet;
    packet.reserve(json.size() + 32);
    packet += "Content-Length: ";
    packet += QByteArray::number(json.size());
    packet += "\r\n\r\n";
    packet += json;
    return packet;
}

QByteArray encodeRequest(const QString& command, const QJsonObject& arguments,
                         qint64 sequence)
{
    QJsonObject message;
    message.insert(QStringLiteral("seq"), static_cast<double>(sequence));
    message.insert(QStringLiteral("type"), QStringLiteral("request"));
    message.insert(QStringLiteral("command"), command);
    if (!arguments.isEmpty()) {
        message.insert(QStringLiteral("arguments"), arguments);
    }
    return encodePacket(message);
}

QList<Packet> takePackets(QByteArray& buffer, QString* error)
{
    QList<Packet> packets;
    for (;;) {
        // RFC-style headers end in a blank line. Accept both CRLF and LF:
        // nearly every adapter sends CRLF, but a test fixture (and the odd
        // proxy) may not, and refusing the LF form only breaks the reader.
        qsizetype headerEnd = buffer.indexOf("\r\n\r\n");
        qsizetype separatorSize = 4;
        const qsizetype lfEnd = buffer.indexOf("\n\n");
        if (headerEnd < 0 || (lfEnd >= 0 && lfEnd < headerEnd)) {
            headerEnd = lfEnd;
            separatorSize = 2;
        }
        if (headerEnd < 0) {
            break;  // still waiting for the end of the headers
        }

        const QByteArray header = buffer.left(headerEnd);
        qsizetype contentLength = -1;
        for (const QByteArray& rawLine : header.split('\n')) {
            const QByteArray line = rawLine.trimmed();
            const qsizetype colon = line.indexOf(':');
            if (colon <= 0) {
                continue;
            }
            if (line.left(colon).trimmed().toLower()
                != QByteArrayLiteral("content-length")) {
                continue;
            }
            bool ok = false;
            const qint64 parsed = line.mid(colon + 1).trimmed().toLongLong(&ok);
            contentLength = ok ? static_cast<qsizetype>(parsed) : -1;
        }
        if (contentLength < 0 || contentLength > kMaxPacketBytes) {
            if (error != nullptr) {
                *error = contentLength < 0
                             ? QStringLiteral("DAP packet has no usable Content-Length")
                             : QStringLiteral("DAP packet is larger than the 64 MiB limit");
            }
            // The length cannot be trusted, so the body cannot be skipped
            // safely either. Drop the bad header and resynchronise on the
            // next Content-Length; with none left, the buffer is unusable.
            buffer.remove(0, headerEnd + separatorSize);
            const qsizetype nextHeader = buffer.indexOf("Content-Length:");
            if (nextHeader > 0) {
                buffer.remove(0, nextHeader);
            } else if (nextHeader < 0) {
                buffer.clear();
            }
            continue;
        }

        const qsizetype packetSize = headerEnd + separatorSize + contentLength;
        if (buffer.size() < packetSize) {
            break;  // the body has not fully arrived
        }
        const QByteArray json = buffer.mid(headerEnd + separatorSize,
                                           contentLength);
        buffer.remove(0, packetSize);

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
        if (!document.isObject()) {
            if (error != nullptr) {
                *error = QStringLiteral("DAP packet is not a JSON object: %1")
                             .arg(parseError.errorString());
            }
            continue;
        }
        packets.append({document.object(), json});
    }
    return packets;
}

LightCpp::Plugin::DebugProtocolEvent toEvent(const QJsonObject& message)
{
    using LightCpp::Plugin::DebugProtocolEvent;
    using LightCpp::Plugin::DebugProtocolMessageKind;

    DebugProtocolEvent event;
    event.sequence = static_cast<qint64>(
        message.value(QStringLiteral("seq")).toDouble(0));
    const QString type = stringOf(message, "type");
    if (type == QLatin1String("response")) {
        event.kind = DebugProtocolMessageKind::Response;
        event.requestSequence = static_cast<qint64>(
            message.value(QStringLiteral("request_seq")).toDouble(0));
        event.command = stringOf(message, "command");
        event.success = message.value(QStringLiteral("success")).toBool(true);
        event.message = stringOf(message, "message");
        event.body = message.value(QStringLiteral("body")).toObject();
        return event;
    }
    if (type == QLatin1String("request")) {
        event.kind = DebugProtocolMessageKind::Request;
        event.command = stringOf(message, "command");
        event.body = message.value(QStringLiteral("arguments")).toObject();
        return event;
    }
    event.kind = DebugProtocolMessageKind::Event;
    event.event = stringOf(message, "event");
    event.body = message.value(QStringLiteral("body")).toObject();
    return event;
}

// ---------------------------------------------------------------------------
// ProtocolAdapter
// ---------------------------------------------------------------------------

LightCpp::Plugin::DebugProtocolKind ProtocolAdapter::protocolKind() const
{
    return LightCpp::Plugin::DebugProtocolKind::Dap;
}

QByteArray ProtocolAdapter::encodeRequest(const QString& command,
                                          const QJsonObject& arguments,
                                          qint64 sequence) const
{
    return Dap::encodeRequest(command, arguments, sequence);
}

QList<LightCpp::Plugin::DebugProtocolEvent>
ProtocolAdapter::decodeStream(const QByteArray& chunk)
{
    using LightCpp::Plugin::DebugProtocolEvent;

    buffer_ += chunk;
    QList<DebugProtocolEvent> events;
    for (const Packet& packet : takePackets(buffer_)) {
        events.append(toEvent(packet.message));
    }
    return events;
}

// ---------------------------------------------------------------------------
// Body shapes
// ---------------------------------------------------------------------------

QList<LightCpp::Plugin::DebugFrame> parseFrames(const QJsonObject& stackTraceBody)
{
    QList<LightCpp::Plugin::DebugFrame> frames;
    const QJsonArray array =
        stackTraceBody.value(QStringLiteral("stackFrames")).toArray();
    frames.reserve(array.size());
    int level = 0;
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        LightCpp::Plugin::DebugFrame frame;
        frame.level = level++;
        frame.function = stringOf(object, "name");
        const QJsonObject source = object.value(QStringLiteral("source")).toObject();
        frame.file = normalizedPath(stringOf(source, "path"));
        frame.line = zeroBased(intOf(object, "line"));
        frame.address = stringOf(object, "instructionPointerReference");
        frames.append(frame);
    }
    return frames;
}

QList<int> parseFrameIds(const QJsonObject& stackTraceBody)
{
    QList<int> ids;
    const QJsonArray array =
        stackTraceBody.value(QStringLiteral("stackFrames")).toArray();
    ids.reserve(array.size());
    for (const QJsonValue& value : array) {
        ids.append(intOf(value.toObject(), "id"));
    }
    return ids;
}

QList<Scope> parseScopes(const QJsonObject& scopesBody)
{
    QList<Scope> scopes;
    const QJsonArray array = scopesBody.value(QStringLiteral("scopes")).toArray();
    scopes.reserve(array.size());
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        Scope scope;
        scope.name = stringOf(object, "name");
        scope.variablesReference = intOf(object, "variablesReference");
        scope.expensive = object.value(QStringLiteral("expensive")).toBool();
        scopes.append(scope);
    }
    return scopes;
}

QList<Variable> parseVariables(const QJsonObject& variablesBody)
{
    QList<Variable> variables;
    const QJsonArray array =
        variablesBody.value(QStringLiteral("variables")).toArray();
    variables.reserve(array.size());
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        Variable variable;
        variable.value.name = stringOf(object, "name");
        variable.value.value = stringOf(object, "value");
        variable.value.type = stringOf(object, "type");
        variable.variablesReference = intOf(object, "variablesReference");
        variables.append(variable);
    }
    return variables;
}

QList<LightCpp::Plugin::DebugThread> parseThreads(const QJsonObject& threadsBody)
{
    QList<LightCpp::Plugin::DebugThread> threads;
    const QJsonArray array = threadsBody.value(QStringLiteral("threads")).toArray();
    threads.reserve(array.size());
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        LightCpp::Plugin::DebugThread thread;
        thread.id = intOf(object, "id");
        thread.name = stringOf(object, "name");
        threads.append(thread);
    }
    return threads;
}

LightCpp::Plugin::DebugValue parseEvaluate(const QJsonObject& evaluateBody)
{
    LightCpp::Plugin::DebugValue value;
    // DAP names the result differently from a variable: `result`, not
    // `value`. The expression itself is supplied by the caller.
    value.value = stringOf(evaluateBody, "result");
    value.type = stringOf(evaluateBody, "type");
    return value;
}

Stopped parseStopped(const QJsonObject& stoppedBody)
{
    Stopped stopped;
    stopped.threadId = intOf(stoppedBody, "threadId");
    stopped.reason = stringOf(stoppedBody, "reason");
    stopped.description = stringOf(stoppedBody, "description");
    stopped.allThreadsStopped =
        stoppedBody.value(QStringLiteral("allThreadsStopped")).toBool(true);
    return stopped;
}

Output parseOutput(const QJsonObject& outputBody)
{
    Output output;
    output.category = stringOf(outputBody, "category");
    output.text = stringOf(outputBody, "output");
    return output;
}

QJsonObject setBreakpointsArguments(const QString& filePath,
                                    const QList<int>& lines)
{
    QJsonArray breakpoints;
    QJsonArray lineNumbers;
    for (const int line : lines) {
        breakpoints.append(QJsonObject{{QStringLiteral("line"), line + 1}});
        lineNumbers.append(line + 1);
    }
    const QJsonObject source{
        {QStringLiteral("path"), QDir::toNativeSeparators(filePath)},
        {QStringLiteral("name"), QFileInfo(filePath).fileName()},
    };
    // `lines` is the pre-1.0 spelling; adapters still accept it and some old
    // ones only look at it. Sending both is legal and costs one array.
    return {
        {QStringLiteral("source"), source},
        {QStringLiteral("breakpoints"), breakpoints},
        {QStringLiteral("lines"), lineNumbers},
        {QStringLiteral("sourceModified"), false},
    };
}

bool sameSource(const QString& left, const QString& right)
{
    if (left.isEmpty() || right.isEmpty()) {
        return false;
    }
    const QString a = normalizedPath(left);
    const QString b = normalizedPath(right);
    if (a.compare(b, Qt::CaseInsensitive) == 0) {
        return true;
    }
    const QString suffix = QStringLiteral("/") + b;
    const QString prefix = QStringLiteral("/") + a;
    return a.endsWith(suffix, Qt::CaseInsensitive)
           || b.endsWith(prefix, Qt::CaseInsensitive);
}

}  // namespace LightCpp::App::Dap
