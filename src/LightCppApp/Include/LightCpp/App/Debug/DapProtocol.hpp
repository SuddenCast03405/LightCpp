// DapProtocol — the wire half of the Debug Adapter Protocol.
//
// DebuggerController owns one QProcess per session and already speaks the
// console protocols GDB/MI, LLDB and cdb. DAP is different in one crucial
// way: it is machine-readable from end to end, so nothing has to be guessed
// out of a prompt. What *is* easy to get wrong is the framing — a packet is
//
//   Content-Length: <bytes>\r\n
//   \r\n
//   <exactly bytes of JSON>
//
// and a reader that splits on newlines (which is what the console path does)
// either loses half a packet or hands JSON fragments to the parser. The two
// decoding functions here are pure so the framing rules can be pinned by
// tests without an adapter installed.
//
// The rest of the file maps DAP's own shapes (stackFrames, scopes, variables,
// threads) onto the host's DebugFrame / DebugValue / DebugThread. Line
// numbers are the one convention worth spelling out: DAP is 1-based by
// default, every editor coordinate in this repository is 0-based, so every
// line that crosses this boundary is shifted here and nowhere else.

#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>

#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/DebuggerDialect.hpp"

namespace LightCpp::App::Dap {

/// One complete packet taken out of the transport buffer.
struct Packet {
    QJsonObject message;
    /// The exact bytes of the packet, for the raw console window.
    QByteArray raw;
};

/// Encode one DAP message with its Content-Length header.
[[nodiscard]] QByteArray encodePacket(const QJsonObject& message);

/// Encode a request. `sequence` is the sender-side sequence number the
/// matching response will name in `request_seq`.
[[nodiscard]] QByteArray encodeRequest(const QString& command,
                                       const QJsonObject& arguments,
                                       qint64 sequence);

/// Take every complete packet out of `buffer`, leaving a partial frame in
/// place for the next chunk. A frame with no usable Content-Length or invalid
/// JSON is dropped and described in `error`; the function keeps going so one
/// bad packet does not end an otherwise live session.
[[nodiscard]] QList<Packet> takePackets(QByteArray& buffer, QString* error = nullptr);

/// Translate a parsed message into the plugin-facing event shape. Responses
/// carry `kind = Response` plus the command/request_seq/success fields; events
/// carry their own name in `event`; adapter-to-client requests carry
/// `kind = Request`, their command and the arguments in `body`.
[[nodiscard]] LightCpp::Plugin::DebugProtocolEvent toEvent(const QJsonObject& message);

/// The host's built-in DAP framing. A plugin may return a different adapter
/// whose adapter speaks a vendor dialect of DAP; this one is what the host
/// uses when the plugin has none.
class ProtocolAdapter final : public LightCpp::Plugin::DebugProtocolAdapter {
public:
    [[nodiscard]] LightCpp::Plugin::DebugProtocolKind protocolKind() const override;
    [[nodiscard]] QByteArray encodeRequest(const QString& command,
                                           const QJsonObject& arguments,
                                           qint64 sequence) const override;
    [[nodiscard]] QList<LightCpp::Plugin::DebugProtocolEvent>
    decodeStream(const QByteArray& chunk) override;

private:
    QByteArray buffer_;
};

/// One frame from a `stackTrace` response, already in editor coordinates.
[[nodiscard]] QList<LightCpp::Plugin::DebugFrame>
parseFrames(const QJsonObject& stackTraceBody);

/// The DAP frame ids of a `stackTrace` response, in the same order as
/// parseFrames(). DAP addresses frames by these ids, so a `scopes` or
/// `evaluate` request needs the id of the frame the user selected.
[[nodiscard]] QList<int> parseFrameIds(const QJsonObject& stackTraceBody);

/// One scope from a `scopes` response.
struct Scope {
    QString name;
    int variablesReference = 0;
    bool expensive = false;
};

[[nodiscard]] QList<Scope> parseScopes(const QJsonObject& scopesBody);

/// One variable from a `variables` response, flattened to the host's shape.
/// `variablesReference` is kept because it says whether the value can be
/// expanded further.
struct Variable {
    LightCpp::Plugin::DebugValue value;
    int variablesReference = 0;
};

[[nodiscard]] QList<Variable> parseVariables(const QJsonObject& variablesBody);

/// One thread from a `threads` response.
[[nodiscard]] QList<LightCpp::Plugin::DebugThread>
parseThreads(const QJsonObject& threadsBody);

/// The single value an `evaluate` response carries.
[[nodiscard]] LightCpp::Plugin::DebugValue
parseEvaluate(const QJsonObject& evaluateBody);

/// Decoded `stopped` event body.
struct Stopped {
    int threadId = 0;
    QString reason;
    QString description;
    bool allThreadsStopped = true;
};

[[nodiscard]] Stopped parseStopped(const QJsonObject& stoppedBody);

/// The text a `output` event carries, when it belongs to the debuggee.
struct Output {
    QString category;  ///< "stdout" / "stderr" / "console" / "telemetry"
    QString text;

    /// True for the categories that are the program's own output rather than
    /// adapter chatter. The Debug console shows both, but only the former is
    /// also the "program output" stream.
    [[nodiscard]] bool isTargetOutput() const
    {
        return category == QLatin1String("stdout")
               || category == QLatin1String("stderr");
    }
};

[[nodiscard]] Output parseOutput(const QJsonObject& outputBody);

/// `setBreakpoints` arguments for one source file. `lines` are 0-based and
/// leave here as the 1-based integers DAP expects.
[[nodiscard]] QJsonObject setBreakpointsArguments(const QString& filePath,
                                                  const QList<int>& lines);

/// True when `path` names the same source the adapter reported. Adapters may
/// answer with a relative path or with the path they were given, so the
/// comparison is by path suffix rather than by strict equality.
[[nodiscard]] bool sameSource(const QString& left, const QString& right);

}  // namespace LightCpp::App::Dap
