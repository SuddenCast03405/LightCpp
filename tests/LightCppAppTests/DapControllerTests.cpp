// DapControllerTests — a real DAP session against a fake adapter, plus one
// optional run against debugpy when it is installed.
//
// The fake adapter is a small Python script that speaks the framed protocol on
// stdio. What it proves is the handshake order the host implements:
// initialize -> launch -> (initialized) setBreakpoints -> configurationDone
// -> stopped, and that inspection goes through scopes/variables/evaluate
// instead of console commands.

#include "LightCpp/App/DebuggerController.hpp"
#include "LightCpp/App/DebugInspector.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>

#include <functional>
#include <string>

using LightCpp::App::DebugBreakpoint;
using LightCpp::App::DebuggerController;
using LightCpp::App::DebugInspector;

namespace {

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(bytes) == bytes.size();
}

[[maybe_unused]] bool waitUntil(const std::function<bool()>& condition,
                               int timeoutMs = 3000)
{
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return condition();
}

/// The adapter used by every test here. It answers the handshake, reports a
/// stop in `program.py` line 4 (1-based), and exposes one local `x = 42`.
const char* kFakeAdapter = R"PY(
import json
import socket
import sys

sequence = 0
log = []

if len(sys.argv) > 2 and sys.argv[1] == "--tcp":
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", int(sys.argv[2])))
    server.listen(1)
    connection, _ = server.accept()
    input_stream = connection.makefile("rb")
    output_stream = connection.makefile("wb")
else:
    input_stream = sys.stdin.buffer
    output_stream = sys.stdout.buffer

def read_message():
    headers = {}
    line = input_stream.readline()
    while line and line not in (b"\r\n", b"\n"):
        key, _, value = line.decode("utf-8").partition(":")
        headers[key.strip().lower()] = value.strip()
        line = input_stream.readline()
    length = int(headers.get("content-length", "0"))
    return json.loads(input_stream.read(length))

def send(message):
    data = json.dumps(message).encode("utf-8")
    output_stream.write(b"Content-Length: %d\r\n\r\n" % len(data) + data)
    output_stream.flush()

def next_sequence():
    global sequence
    sequence += 1
    return sequence

def respond(request, body=None, success=True):
    message = {"seq": next_sequence(), "type": "response",
               "request_seq": request["seq"], "success": success,
               "command": request["command"]}
    if body is not None:
        message["body"] = body
    send(message)

def event(name, body):
    send({"seq": next_sequence(), "type": "event", "event": name, "body": body})

configured = False
program = ""
while True:
    request = read_message()
    command = request.get("command")
    log.append(command)
    if command == "initialize":
        respond(request, {"supportsConfigurationDoneRequest": True})
        event("initialized", {})
    elif command in ("launch", "attach"):
        program = request.get("arguments", {}).get("program", "")
        respond(request)
    elif command == "setBreakpoints":
        respond(request, {"breakpoints": request.get("arguments", {}).get("breakpoints", [])})
    elif command == "configurationDone":
        respond(request)
        configured = True
        event("stopped", {"reason": "breakpoint", "threadId": 1,
                          "allThreadsStopped": True})
    elif command == "stackTrace":
        respond(request, {"stackFrames": [
            {"id": 7, "name": "main", "line": 4, "column": 1,
             "source": {"path": program}}]})
    elif command == "scopes":
        respond(request, {"scopes": [
            {"name": "Locals", "variablesReference": 100, "expensive": False}]})
    elif command == "variables":
        respond(request, {"variables": [
            {"name": "x", "value": "42", "type": "int", "variablesReference": 0}]})
    elif command == "evaluate":
        respond(request, {"result": "42", "type": "int", "variablesReference": 0})
    elif command == "threads":
        respond(request, {"threads": [{"id": 1, "name": "main"}]})
    elif command == "continue":
        respond(request)
        event("continued", {"threadId": 1, "allThreadsContinued": True})
    elif command in ("next", "stepIn", "stepOut"):
        respond(request)
    elif command == "pause":
        respond(request)
        event("stopped", {"reason": "pause", "threadId": 1,
                          "allThreadsStopped": True})
    elif command == "disconnect":
        respond(request)
        sys.exit(0)
    else:
        respond(request, success=False)
)PY";

struct FakeDap {
    QTemporaryDir dir;
    QString python;
    QString scriptPath;
    QString programPath;
    bool ready = false;

    FakeDap()
    {
        python = QStandardPaths::findExecutable(QStringLiteral("python3"));
        if (python.isEmpty()) {
            return;
        }
        scriptPath = dir.filePath(QStringLiteral("fake_dap.py"));
        programPath = dir.filePath(QStringLiteral("program.py"));
        ready = writeFile(scriptPath, QByteArray(kFakeAdapter))
                && writeFile(programPath, QByteArrayLiteral("print('hello')\n"));
    }
};

[[maybe_unused]] QString findJsDebugServer()
{
    const QString override =
        qEnvironmentVariable("LIGHTCPP_JS_DEBUG_SERVER");
    if (!override.isEmpty() && QFileInfo(override).isFile()) {
        return override;
    }
    const QString home = QStandardPaths::writableLocation(
        QStandardPaths::HomeLocation);
    const QDir root(home + QStringLiteral("/.vscode/extensions"));
    for (const QString& name :
         root.entryList({QStringLiteral("ms-vscode.js-debug-*")},
                        QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString candidate =
            root.filePath(name + QStringLiteral("/src/dapDebugServer.js"));
        if (QFileInfo(candidate).isFile()) {
            return candidate;
        }
    }
    return {};
}

}  // namespace

#if defined(Q_OS_UNIX)
TEST(DapController, HandshakeBreakpointsStopAndInspection)
{
    FakeDap fake;
    if (!fake.ready) {
        GTEST_SKIP() << "python3 is not installed";
    }

    DebuggerController controller;
    controller.setDebuggerPath(fake.python);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapAdapterId(QStringLiteral("fake"));
    controller.setLaunchArguments({fake.scriptPath});

    QStringList logs;
    int startedCount = 0;
    int pausedCount = 0;
    int resumedCount = 0;
    QString pausedFile;
    int pausedLine = -1;
    QObject::connect(&controller, &DebuggerController::logLine,
                     [&](const QString& line) { logs << line; });
    QObject::connect(&controller, &DebuggerController::started,
                     [&] { ++startedCount; });
    QObject::connect(&controller, &DebuggerController::paused,
                     [&](const QString& file, int line) {
                         ++pausedCount;
                         pausedFile = file;
                         pausedLine = line;
                     });
    QObject::connect(&controller, &DebuggerController::resumed,
                     [&] { ++resumedCount; });

    ASSERT_TRUE(controller.start(fake.programPath, fake.dir.path(),
                                 {{fake.programPath, 3}}));
    ASSERT_TRUE(waitUntil([&] { return startedCount > 0 && pausedCount > 0; }))
        << "handshake never reached a stop; logs:\n"
        << logs.join(QStringLiteral("\n")).toStdString();

    EXPECT_EQ(controller.sessionBackend(), DebuggerController::Backend::Dap);
    EXPECT_TRUE(controller.isPaused());
    EXPECT_EQ(controller.dapThreadId(), 1);
    EXPECT_EQ(pausedLine, 3);
    EXPECT_EQ(QFileInfo(pausedFile).absoluteFilePath(),
              QFileInfo(fake.programPath).absoluteFilePath());

    controller.cont();
    EXPECT_TRUE(waitUntil([&] { return resumedCount > 0; }));
    EXPECT_FALSE(controller.isPaused());

    controller.stop();
    EXPECT_FALSE(controller.isRunning());
    EXPECT_EQ(startedCount, 1);
}

TEST(DapController, PauseSendsTheDapPauseRequest)
{
    FakeDap fake;
    if (!fake.ready) {
        GTEST_SKIP() << "python3 is not installed";
    }

    DebuggerController controller;
    controller.setDebuggerPath(fake.python);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapAdapterId(QStringLiteral("fake"));
    controller.setLaunchArguments({fake.scriptPath});

    QStringList logs;
    int pausedCount = 0;
    int resumedCount = 0;
    QObject::connect(&controller, &DebuggerController::logLine,
                     [&](const QString& line) { logs << line; });
    QObject::connect(&controller, &DebuggerController::paused,
                     [&](const QString&, int) { ++pausedCount; });
    QObject::connect(&controller, &DebuggerController::resumed,
                     [&] { ++resumedCount; });

    ASSERT_TRUE(controller.start(fake.programPath, fake.dir.path(),
                                 {{fake.programPath, 3}}));
    ASSERT_TRUE(waitUntil([&] { return pausedCount > 0; }))
        << "handshake never reached a stop; logs:\n"
        << logs.join(QStringLiteral("\n")).toStdString();

    controller.cont();
    ASSERT_TRUE(waitUntil([&] { return resumedCount > 0; }));
    EXPECT_FALSE(controller.isPaused());

    // A DAP session has no console spelling for "break": the controller must
    // send the protocol's `pause` request even when the plugin supplies none.
    controller.interrupt(QString());
    EXPECT_TRUE(waitUntil([&] { return pausedCount >= 2; }))
        << "pause never stopped the target; logs:\n"
        << logs.join(QStringLiteral("\n")).toStdString();
    EXPECT_TRUE(controller.isPaused());
    EXPECT_TRUE(logs.contains(QStringLiteral("DAP pause")));

    controller.stop();
}
TEST(DapController, InspectionUsesDapRequestsNotConsoleCommands)
{
    FakeDap fake;
    if (!fake.ready) {
        GTEST_SKIP() << "python3 is not installed";
    }

    DebuggerController controller;
    controller.setDebuggerPath(fake.python);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapAdapterId(QStringLiteral("fake"));
    controller.setLaunchArguments({fake.scriptPath});

    DebugInspector inspector;
    inspector.setController(&controller);
    // hasDialect() has to answer before start(): that is when the Debug
    // panel decides whether to show the panes or the "no dialect" notice.
    EXPECT_TRUE(inspector.hasDialect());

    QList<LightCpp::Plugin::DebugFrame> frames;
    QList<LightCpp::Plugin::DebugValue> locals;
    QList<LightCpp::Plugin::DebugThread> threads;
    QString evaluated;
    QList<LightCpp::Plugin::DebugValue> evaluateValues;
    QStringList failures;
    QObject::connect(&inspector, &DebugInspector::callStackReady,
                     [&](const QList<LightCpp::Plugin::DebugFrame>& value) {
                         frames = value;
                     });
    QObject::connect(&inspector, &DebugInspector::localsReady,
                     [&](const QList<LightCpp::Plugin::DebugValue>& value) {
                         locals = value;
                     });
    QObject::connect(&inspector, &DebugInspector::threadsReady,
                     [&](const QList<LightCpp::Plugin::DebugThread>& value) {
                         threads = value;
                     });
    QObject::connect(&inspector, &DebugInspector::evaluateReady,
                     [&](const QString& expression,
                         const QList<LightCpp::Plugin::DebugValue>& value) {
                         evaluated = expression;
                         evaluateValues = value;
                     });
    QObject::connect(&inspector, &DebugInspector::failed,
                     [&](const QString&, const QString& message) {
                         failures << message;
                     });

    int pausedCount = 0;
    QObject::connect(&controller, &DebuggerController::paused,
                     [&] { ++pausedCount; });
    ASSERT_TRUE(controller.start(fake.programPath, fake.dir.path(), {}));
    ASSERT_TRUE(waitUntil([&] { return pausedCount > 0; }));

    inspector.requestLocals();
    EXPECT_TRUE(waitUntil([&] { return !locals.isEmpty(); }))
        << failures.join(QStringLiteral("; ")).toStdString();
    ASSERT_FALSE(frames.isEmpty());
    EXPECT_EQ(frames.constFirst().line, 3);
    ASSERT_EQ(locals.size(), 1);
    EXPECT_EQ(locals.constFirst().name, QStringLiteral("x"));
    EXPECT_EQ(locals.constFirst().value, QStringLiteral("42"));

    inspector.requestThreads();
    EXPECT_TRUE(waitUntil([&] { return !threads.isEmpty(); }));
    ASSERT_EQ(threads.size(), 1);
    EXPECT_EQ(threads.constFirst().id, 1);

    inspector.requestEvaluate(QStringLiteral("x"));
    EXPECT_TRUE(waitUntil([&] { return !evaluateValues.isEmpty(); }));
    EXPECT_EQ(evaluated, QStringLiteral("x"));
    ASSERT_EQ(evaluateValues.size(), 1);
    EXPECT_EQ(evaluateValues.constFirst().value, QStringLiteral("42"));
    EXPECT_TRUE(failures.isEmpty()) << failures.join(QStringLiteral("; ")).toStdString();

    controller.stop();
}

TEST(DapController, TcpTransportConnectsToAdapterPort)
{
    FakeDap fake;
    if (!fake.ready) {
        GTEST_SKIP() << "python3 is not installed";
    }

    DebuggerController controller;
    controller.setDebuggerPath(fake.python);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapTransport(DebuggerController::DapTransport::Tcp);
    controller.setDapAdapterId(QStringLiteral("fake"));
    controller.setLaunchArguments({fake.scriptPath, QStringLiteral("--tcp"),
                                   QStringLiteral("{dapPort}")});

    int pausedCount = 0;
    QObject::connect(&controller, &DebuggerController::paused,
                     [&] { ++pausedCount; });
    ASSERT_TRUE(controller.start(fake.programPath, fake.dir.path(), {}));
    EXPECT_GT(controller.dapPort(), 0);
    ASSERT_TRUE(waitUntil([&] { return pausedCount > 0; }, 5000));
    EXPECT_TRUE(controller.isPaused());
    EXPECT_EQ(controller.dapThreadId(), 1);
    controller.stop();
}
TEST(DapController, RealDebugpyAdapterWhenInstalled)
{
    const QString python =
        QStandardPaths::findExecutable(QStringLiteral("python3"));
    if (python.isEmpty()) {
        GTEST_SKIP() << "python3 is not installed";
    }
    QProcess probe;
    probe.start(python, {QStringLiteral("-c"), QStringLiteral("import debugpy")});
    if (!probe.waitForFinished(10000) || probe.exitCode() != 0) {
        GTEST_SKIP() << "debugpy is not installed";
    }

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString programPath = dir.filePath(QStringLiteral("debuggee.py"));
    QFile program(programPath);
    ASSERT_TRUE(program.open(QIODevice::WriteOnly));
    program.write("x = 42\nprint(x)\n");
    program.close();

    DebuggerController controller;
    controller.setDebuggerPath(python);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapTransport(DebuggerController::DapTransport::Tcp);
    controller.setDapAdapterId(QStringLiteral("debugpy"));
    controller.setLaunchArguments(
        {QStringLiteral("-m"), QStringLiteral("debugpy.adapter"),
         QStringLiteral("--host"), QStringLiteral("127.0.0.1"),
         QStringLiteral("--port"), QStringLiteral("{dapPort}")});
    controller.setDapLaunchDefaults(
        QJsonObject{{QStringLiteral("type"), QStringLiteral("python")},
                    {QStringLiteral("justMyCode"), true}});

    int pausedCount = 0;
    QObject::connect(&controller, &DebuggerController::paused,
                     [&] { ++pausedCount; });
    ASSERT_TRUE(controller.start(programPath, dir.path(),
                                 {{programPath, 0}}));
    ASSERT_TRUE(waitUntil([&] { return pausedCount > 0; }, 15000))
        << "debugpy never reported a stop";
    EXPECT_TRUE(controller.isPaused());
    controller.stop();
}

TEST(DapController, RealJsDebugAdapterWhenInstalled)
{
    const QString node =
        QStandardPaths::findExecutable(QStringLiteral("node"));
    const QString server = findJsDebugServer();
    if (node.isEmpty() || server.isEmpty()) {
        GTEST_SKIP() << "node or the js-debug extension is not installed";
    }

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString programPath = dir.filePath(QStringLiteral("main.js"));
    QFile program(programPath);
    ASSERT_TRUE(program.open(QIODevice::WriteOnly));
    program.write("const x = 42;\nconsole.log(x);\n");
    program.close();

    DebuggerController controller;
    controller.setDebuggerPath(node);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapTransport(DebuggerController::DapTransport::Tcp);
    controller.setDapAdapterId(QStringLiteral("js-debug"));
    controller.setLaunchArguments({server, QStringLiteral("{dapPort}")});
    controller.setDapLaunchDefaults(
        QJsonObject{{QStringLiteral("type"), QStringLiteral("pwa-node")},
                    {QStringLiteral("sourceMaps"), true},
                    {QStringLiteral("console"),
                     QStringLiteral("internalConsole")}});

    int pausedCount = 0;
    QObject::connect(&controller, &DebuggerController::paused,
                     [&] { ++pausedCount; });
    ASSERT_TRUE(controller.start(programPath, dir.path(),
                                 {{programPath, 0}}));
    ASSERT_TRUE(waitUntil([&] { return pausedCount > 0; }, 15000))
        << "js-debug never reported a stop";
    EXPECT_TRUE(controller.isPaused());

    // The real target lives on js-debug's child connection; an inspection
    // request must follow it there, not stay on the parent handshake socket.
    bool threadsAnswered = false;
    QJsonObject threadsBody;
    QObject::connect(&controller, &DebuggerController::dapResponse,
                     [&](qint64, const QString& command, bool success,
                         const QJsonObject& body, const QString&) {
                         if (command == QLatin1String("threads")) {
                             threadsAnswered = true;
                             EXPECT_TRUE(success);
                             threadsBody = body;
                         }
                     });
    controller.sendDapRequest(QStringLiteral("threads"));
    ASSERT_TRUE(waitUntil([&] { return threadsAnswered; }, 5000))
        << "js-debug child session did not answer threads";
    EXPECT_FALSE(threadsBody.value(QStringLiteral("threads"))
                     .toArray()
                     .isEmpty());
    controller.stop();
}

TEST(DapController, RealDelveAdapterWhenInstalled)
{
    const QString go = QStandardPaths::findExecutable(QStringLiteral("go"));
    const QString dlv = QStandardPaths::findExecutable(QStringLiteral("dlv"));
    if (go.isEmpty() || dlv.isEmpty()) {
        GTEST_SKIP() << "go or dlv is not installed";
    }

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString sourcePath = dir.filePath(QStringLiteral("main.go"));
    QFile source(sourcePath);
    ASSERT_TRUE(source.open(QIODevice::WriteOnly));
    source.write("package main\n\nfunc main() {\n\tx := 42\n\t_ = x\n}\n");
    source.close();
    const QString binaryPath = dir.filePath(QStringLiteral("debuggee"));
    QProcess build;
    build.setWorkingDirectory(dir.path());
    build.start(go, {QStringLiteral("build"), QStringLiteral("-gcflags"),
                     QStringLiteral("all=-N -l"), QStringLiteral("-o"),
                     binaryPath, sourcePath});
    ASSERT_TRUE(build.waitForFinished(60000));
    ASSERT_EQ(build.exitCode(), 0)
        << build.readAllStandardError().toStdString();

    DebuggerController controller;
    controller.setDebuggerPath(dlv);
    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    controller.setDapTransport(DebuggerController::DapTransport::Tcp);
    controller.setDapAdapterId(QStringLiteral("delve"));
    controller.setLaunchArguments(
        {QStringLiteral("dap"),
         QStringLiteral("--listen=127.0.0.1:{dapPort}")});
    controller.setDapLaunchDefaults(
        QJsonObject{{QStringLiteral("type"), QStringLiteral("go")},
                    {QStringLiteral("mode"), QStringLiteral("exec")}});

    int pausedCount = 0;
    QObject::connect(&controller, &DebuggerController::paused,
                     [&] { ++pausedCount; });
    ASSERT_TRUE(controller.start(binaryPath, dir.path(),
                                 {{sourcePath, 3}}));
    ASSERT_TRUE(waitUntil([&] { return pausedCount > 0; }, 20000))
        << "delve never reported a stop";
    EXPECT_TRUE(controller.isPaused());
    controller.stop();
}
#endif
