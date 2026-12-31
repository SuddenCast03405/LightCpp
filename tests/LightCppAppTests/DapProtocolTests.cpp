// DapProtocolTests — the framing and body shapes of the Debug Adapter
// Protocol, without an adapter installed.
//
// The framing is the part that fails silently: a reader that splits on
// newlines loses the JSON when one packet spans two reads, and one that
// trusts Content-Length without a bound turns a corrupt byte into a hang.
// Both cases are pinned here by feeding bytes in fragments.

#include "LightCpp/App/Debug/DapProtocol.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <string>

using namespace LightCpp::App::Dap;
using LightCpp::Plugin::DebugFrame;
using LightCpp::Plugin::DebugProtocolMessageKind;
using LightCpp::Plugin::DebugValue;

namespace {

std::string text(const QString& value)
{
    return value.toStdString();
}

QJsonObject parse(const QByteArray& bytes)
{
    return QJsonDocument::fromJson(bytes).object();
}

}  // namespace

TEST(DapProtocol, EncodesContentLengthFramedRequest)
{
    const QByteArray packet =
        encodeRequest(QStringLiteral("setBreakpoints"),
                      QJsonObject{{QStringLiteral("source"),
                                   QJsonObject{{QStringLiteral("path"),
                                                QStringLiteral("/a.cpp")}}}},
                      7);
    const qsizetype headerEnd = packet.indexOf("\r\n\r\n");
    ASSERT_GT(headerEnd, 0);
    const QByteArray header = packet.left(headerEnd);
    const QByteArray json = packet.mid(headerEnd + 4);
    EXPECT_EQ(header.toStdString(),
              "Content-Length: " + std::to_string(json.size()));
    const QJsonObject message = parse(json);
    EXPECT_EQ(message.value(QStringLiteral("seq")).toInt(), 7);
    EXPECT_EQ(message.value(QStringLiteral("type")).toString(),
              QStringLiteral("request"));
    EXPECT_EQ(message.value(QStringLiteral("command")).toString(),
              QStringLiteral("setBreakpoints"));
}

TEST(DapProtocol, TakesAPacketSplitAcrossReads)
{
    const QByteArray packet = encodePacket(
        QJsonObject{{QStringLiteral("seq"), 1},
                    {QStringLiteral("type"), QStringLiteral("event")},
                    {QStringLiteral("event"), QStringLiteral("stopped")}});
    QByteArray buffer;
    // Two bytes at a time: the header, separator and body all get split.
    QList<Packet> packets;
    for (qsizetype offset = 0; offset < packet.size(); offset += 2) {
        buffer += packet.mid(offset, 2);
        packets += takePackets(buffer);
    }
    ASSERT_EQ(packets.size(), 1);
    EXPECT_EQ(packets.constFirst().message.value(QStringLiteral("event")).toString(),
              QStringLiteral("stopped"));
    EXPECT_TRUE(buffer.isEmpty());
}

TEST(DapProtocol, TakesSeveralPacketsFromOneChunk)
{
    const QByteArray chunk =
        encodePacket(QJsonObject{{QStringLiteral("seq"), 1},
                                 {QStringLiteral("type"), QStringLiteral("event")},
                                 {QStringLiteral("event"), QStringLiteral("initialized")}})
        + encodePacket(QJsonObject{{QStringLiteral("seq"), 2},
                                   {QStringLiteral("type"), QStringLiteral("event")},
                                   {QStringLiteral("event"), QStringLiteral("stopped")}});
    QByteArray buffer = chunk;
    const QList<Packet> packets = takePackets(buffer);
    ASSERT_EQ(packets.size(), 2);
    EXPECT_EQ(packets.at(0).message.value(QStringLiteral("event")).toString(),
              QStringLiteral("initialized"));
    EXPECT_EQ(packets.at(1).message.value(QStringLiteral("event")).toString(),
              QStringLiteral("stopped"));
    EXPECT_TRUE(buffer.isEmpty());
}

TEST(DapProtocol, DropsAFrameWithoutContentLengthAndKeepsGoing)
{
    QByteArray buffer = QByteArrayLiteral("X-Bad: 1\r\n\r\n")
                        + encodePacket(QJsonObject{{QStringLiteral("seq"), 1},
                                                   {QStringLiteral("type"), QStringLiteral("event")},
                                                   {QStringLiteral("event"), QStringLiteral("terminated")}});
    QString error;
    const QList<Packet> packets = takePackets(buffer, &error);
    ASSERT_EQ(packets.size(), 1);
    EXPECT_EQ(packets.constFirst().message.value(QStringLiteral("event")).toString(),
              QStringLiteral("terminated"));
    EXPECT_FALSE(error.isEmpty());
}

TEST(DapProtocol, RejectsAnAbsurdContentLength)
{
    QByteArray buffer = QByteArrayLiteral("Content-Length: 999999999999\r\n\r\n{}");
    QString error;
    EXPECT_TRUE(takePackets(buffer, &error).isEmpty());
    EXPECT_FALSE(error.isEmpty());
    // The unreadable header is discarded so the next one can be parsed.
    EXPECT_TRUE(buffer.isEmpty());
}

TEST(DapProtocol, DistinguishesResponsesFromEvents)
{
    const auto response = toEvent(
        QJsonObject{{QStringLiteral("seq"), 4},
                    {QStringLiteral("type"), QStringLiteral("response")},
                    {QStringLiteral("request_seq"), 3},
                    {QStringLiteral("success"), true},
                    {QStringLiteral("command"), QStringLiteral("stackTrace")},
                    {QStringLiteral("body"), QJsonObject{{QStringLiteral("totalFrames"), 2}}}});
    EXPECT_EQ(response.kind, DebugProtocolMessageKind::Response);
    EXPECT_EQ(response.requestSequence, 3);
    EXPECT_EQ(response.command, QStringLiteral("stackTrace"));
    EXPECT_TRUE(response.success);

    const auto event = toEvent(
        QJsonObject{{QStringLiteral("seq"), 5},
                    {QStringLiteral("type"), QStringLiteral("event")},
                    {QStringLiteral("event"), QStringLiteral("stopped")}});
    EXPECT_EQ(event.kind, DebugProtocolMessageKind::Event);
    EXPECT_EQ(event.event, QStringLiteral("stopped"));
    EXPECT_TRUE(event.isValid());
}

TEST(DapProtocol, CarriesReverseRequestsAndTheirArguments)
{
    const auto request = toEvent(
        QJsonObject{{QStringLiteral("seq"), 8},
                    {QStringLiteral("type"), QStringLiteral("request")},
                    {QStringLiteral("command"), QStringLiteral("startDebugging")},
                    {QStringLiteral("arguments"),
                     QJsonObject{{QStringLiteral("request"), QStringLiteral("launch")},
                                 {QStringLiteral("configuration"),
                                  QJsonObject{{QStringLiteral("__pendingTargetId"),
                                               QStringLiteral("target-1")}}}}}});
    EXPECT_EQ(request.kind, DebugProtocolMessageKind::Request);
    EXPECT_EQ(request.command, QStringLiteral("startDebugging"));
    EXPECT_EQ(request.sequence, 8);
    EXPECT_EQ(request.body.value(QStringLiteral("configuration"))
                  .toObject()
                  .value(QStringLiteral("__pendingTargetId"))
                  .toString(),
              QStringLiteral("target-1"));
    EXPECT_TRUE(request.isValid());
}

TEST(DapProtocol, ParsesFramesIntoZeroBasedEditorCoordinates)
{
    const QJsonObject body{
        {QStringLiteral("stackFrames"),
         QJsonArray{
             QJsonObject{{QStringLiteral("id"), 11},
                         {QStringLiteral("name"), QStringLiteral("main")},
                         {QStringLiteral("line"), 8},
                         {QStringLiteral("column"), 3},
                         {QStringLiteral("source"),
                          QJsonObject{{QStringLiteral("path"),
                                       QStringLiteral("C:\\proj\\main.cpp")}}}},
             QJsonObject{{QStringLiteral("id"), 12},
                         {QStringLiteral("name"), QStringLiteral("run")},
                         {QStringLiteral("line"), 2},
                         {QStringLiteral("source"),
                          QJsonObject{{QStringLiteral("path"),
                                       QStringLiteral("/proj/run.cpp")}}}},
         }},
    };
    const QList<DebugFrame> frames = parseFrames(body);
    ASSERT_EQ(frames.size(), 2);
    EXPECT_EQ(frames.at(0).level, 0);
    EXPECT_EQ(text(frames.at(0).function), "main");
    EXPECT_EQ(text(frames.at(0).file), "C:/proj/main.cpp");
    EXPECT_EQ(frames.at(0).line, 7);
    EXPECT_EQ(frames.at(1).line, 1);
    const QList<int> ids = parseFrameIds(body);
    ASSERT_EQ(ids.size(), 2);
    EXPECT_EQ(ids.at(0), 11);
}

TEST(DapProtocol, ParsesScopesVariablesThreadsAndEvaluate)
{
    const QList<Scope> scopes = parseScopes(
        QJsonObject{{QStringLiteral("scopes"),
                     QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("Locals")},
                                            {QStringLiteral("variablesReference"), 4}}}}});
    ASSERT_EQ(scopes.size(), 1);
    EXPECT_EQ(text(scopes.first().name), "Locals");
    EXPECT_EQ(scopes.first().variablesReference, 4);

    const QList<Variable> variables = parseVariables(
        QJsonObject{{QStringLiteral("variables"),
                     QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("x")},
                                            {QStringLiteral("value"), QStringLiteral("42")},
                                            {QStringLiteral("type"), QStringLiteral("int")},
                                            {QStringLiteral("variablesReference"), 0}}}}});
    ASSERT_EQ(variables.size(), 1);
    EXPECT_EQ(text(variables.first().value.name), "x");
    EXPECT_EQ(text(variables.first().value.value), "42");
    EXPECT_EQ(text(variables.first().value.type), "int");

    const QList<LightCpp::Plugin::DebugThread> threads = parseThreads(
        QJsonObject{{QStringLiteral("threads"),
                     QJsonArray{QJsonObject{{QStringLiteral("id"), 2},
                                            {QStringLiteral("name"), QStringLiteral("main")}}}}});
    ASSERT_EQ(threads.size(), 1);
    EXPECT_EQ(threads.first().id, 2);

    const DebugValue evaluated = parseEvaluate(
        QJsonObject{{QStringLiteral("result"), QStringLiteral("7")},
                    {QStringLiteral("type"), QStringLiteral("int")}});
    EXPECT_EQ(text(evaluated.value), "7");
    EXPECT_EQ(text(evaluated.type), "int");
}

TEST(DapProtocol, ParsesStoppedAndOutput)
{
    const Stopped stopped = parseStopped(
        QJsonObject{{QStringLiteral("reason"), QStringLiteral("breakpoint")},
                    {QStringLiteral("threadId"), 3},
                    {QStringLiteral("allThreadsStopped"), false}});
    EXPECT_EQ(stopped.threadId, 3);
    EXPECT_EQ(text(stopped.reason), "breakpoint");
    EXPECT_FALSE(stopped.allThreadsStopped);

    const Output output = parseOutput(
        QJsonObject{{QStringLiteral("category"), QStringLiteral("stdout")},
                    {QStringLiteral("output"), QStringLiteral("hello\n")}});
    EXPECT_EQ(text(output.text), "hello\n");
    EXPECT_TRUE(output.isTargetOutput());

    const Output telemetry = parseOutput(
        QJsonObject{{QStringLiteral("category"), QStringLiteral("telemetry")},
                    {QStringLiteral("output"), QStringLiteral("x")}});
    EXPECT_FALSE(telemetry.isTargetOutput());
}

TEST(DapProtocol, BuildsOneBasedSetBreakpointsArguments)
{
    const QJsonObject arguments = setBreakpointsArguments(
        QStringLiteral("C:/proj/main.cpp"), {0, 4, 9});
    const QJsonArray breakpoints =
        arguments.value(QStringLiteral("breakpoints")).toArray();
    ASSERT_EQ(breakpoints.size(), 3);
    EXPECT_EQ(breakpoints.at(0).toObject().value(QStringLiteral("line")).toInt(), 1);
    EXPECT_EQ(breakpoints.at(2).toObject().value(QStringLiteral("line")).toInt(), 10);
    EXPECT_EQ(arguments.value(QStringLiteral("source"))
                  .toObject()
                  .value(QStringLiteral("path"))
                  .toString(),
              QDir::toNativeSeparators(QStringLiteral("C:/proj/main.cpp")));
}

TEST(DapProtocol, MatchesSourcePathsBySuffixNotOnlyExactly)
{
    EXPECT_TRUE(sameSource(QStringLiteral("C:/proj/src/main.cpp"),
                           QStringLiteral("src/main.cpp")));
    EXPECT_TRUE(sameSource(QStringLiteral("/proj/src/main.cpp"),
                           QStringLiteral("/proj/src/main.cpp")));
    EXPECT_FALSE(sameSource(QStringLiteral("/proj/src/main.cpp"),
                            QStringLiteral("/proj/src/util.cpp")));
    EXPECT_FALSE(sameSource(QString(), QStringLiteral("/proj/src/main.cpp")));
}

TEST(DapProtocol, ProtocolAdapterBuffersAcrossChunks)
{
    ProtocolAdapter adapter;
    EXPECT_EQ(adapter.protocolKind(), LightCpp::Plugin::DebugProtocolKind::Dap);
    const QByteArray packet =
        encodePacket(QJsonObject{{QStringLiteral("seq"), 1},
                                 {QStringLiteral("type"), QStringLiteral("event")},
                                 {QStringLiteral("event"), QStringLiteral("initialized")}});
    EXPECT_TRUE(adapter.decodeStream(packet.left(5)).isEmpty());
    const auto events = adapter.decodeStream(packet.mid(5));
    ASSERT_EQ(events.size(), 1);
    EXPECT_EQ(events.first().event, QStringLiteral("initialized"));
}
