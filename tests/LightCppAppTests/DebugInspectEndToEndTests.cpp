// DebugInspectEndToEnd — a real gdb, a real controller, a real inspector.
//
// Everything below the assertion is production code: DebuggerController starts
// gdb, DebugInspector sends the marker and the dialect's commands, the dialect
// parses what gdb printed. The only thing the test supplies is the C++ program
// being debugged and the dialect instance itself (compiled from GdbPlugin's
// own source, so a change there cannot pass unnoticed).
//
// What this pins, in order of how easily it would rot:
//   1. the marker/prompt pairing survives MI's asynchronous chatter
//      (=library-loaded, ~"..." console records) that a marker-less scheme
//      would count as part of the answer;
//   2. a std::string and a std::vector come out with their printed values —
//      requiring the second round, since gdb's --simple-values refuses them;
//   3. frames carry the source path the editor can jump to;
//   4. registers, threads and evaluate answer at all through the dialect.
//
// The test skips (rather than fails) when gdb is not installed, because a
// machine without a debugger is a valid place to build this IDE.

#include "LightCpp/App/DebugInspector.hpp"
#include "LightCpp/App/DebuggerController.hpp"
#include "GdbDialect.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTextStream>
#include <QThread>

#include <memory>

namespace {

using LightCpp::App::DebugInspector;
using LightCpp::Plugin::DebugFrame;
using LightCpp::Plugin::DebugValue;

/// Poll until `predicate` holds or 15 s pass. gdb needs to load libstdc++,
/// start the program and print a stop record; a fixed sleep would either be
/// flaky or waste four seconds on every run.
template <typename Predicate>
bool waitFor(Predicate predicate, int timeoutMs = 15000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        if (predicate()) {
            return true;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
    return predicate();
}

static bool g_traceDebugger = qEnvironmentVariableIsSet("LIGHTCPP_TRACE_DEBUGGER");

class GdbInspectTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        gdbPath_ = QStandardPaths::findExecutable(QStringLiteral("gdb"));
        compiler_ = QStandardPaths::findExecutable(QStringLiteral("g++"));
        if (gdbPath_.isEmpty() || compiler_.isEmpty()) {
            GTEST_SKIP() << "gdb / g++ not installed";
        }
        ASSERT_TRUE(dir_.isValid());
        const QString source = QDir(dir_.path()).filePath(QStringLiteral("demo.cpp"));
        QFile file(source);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QTextStream out(&file);
        out << "#include <cstdio>\n"
               "#include <string>\n"
               "#include <vector>\n"
               "\n"
               "struct Point { int x; int y; };\n"
               "\n"
               "int total_of(const std::vector<int>& values) {\n"
               "    int sum = 0;\n"
               "    for (int value : values) {\n"
               "        sum += value;\n"
               "    }\n"
               "    return sum;  // line 12: local 'sum' lives here\n"
               "}\n"
               "\n"
               "int main() {\n"
               "    std::vector<int> data{1, 2, 3, 4};\n"
               "    std::string label = \"lightcpp\";\n"
               "    Point origin{3, 4};\n"
               "    static int counter = 7;\n"
               "    int total = total_of(data);\n"
               "    std::printf(\"%s %d %d %d\\n\", label.c_str(), total, origin.x,\n"
               "                counter);\n"
               "    return 0;\n"
               "}\n";
        file.close();

        exe_ = QDir(dir_.path()).filePath(QStringLiteral("demo"));
        QProcess build;
        build.setWorkingDirectory(dir_.path());
        build.start(compiler_, {QStringLiteral("-g"), QStringLiteral("-O0"),
                                QStringLiteral("-o"), exe_, source});
        ASSERT_TRUE(build.waitForFinished(60000)) << "g++ did not finish";
        QByteArray compilerErrors = build.readAllStandardError();
        qInfo().noquote() << "g++ stderr:" << compilerErrors;
        QFile exeFile(exe_);
        qInfo() << "exe exists:" << exeFile.exists();
        ASSERT_EQ(build.exitCode(), 0)
            << compilerErrors.toStdString();
        ASSERT_TRUE(QFileInfo::exists(exe_));
    }

    QString gdbPath_;
    QString compiler_;
    QString exe_;
    QTemporaryDir dir_;
};

TEST_F(GdbInspectTest, LocalsIncludeStdStringAndVectorValues)
{
    LightCpp::App::DebuggerController controller;
    controller.setDebuggerPath(gdbPath_);
    if (g_traceDebugger) {
        QObject::connect(&controller, &LightCpp::App::DebuggerController::logLine,
                         [](const QString& line) { qInfo().noquote() << "GDB|" << line; });
    }
    DebugInspector inspector;
    inspector.setController(&controller);
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    inspector.setDialect(&dialect);

    QList<DebugValue> locals;
    QList<DebugFrame> frames;
    QString failure;
    QObject::connect(&inspector, &DebugInspector::localsReady,
                     [&locals](const QList<DebugValue>& values) {
                         locals = values;
                     });
    QObject::connect(&inspector, &DebugInspector::callStackReady,
                     [&frames](const QList<DebugFrame>& parsed) {
                         frames = parsed;
                     });
    QObject::connect(&inspector, &DebugInspector::failed,
                     [&failure](const QString&, const QString& message) {
                         failure = message;
                     });

    bool paused = false;
    QObject::connect(&controller, &LightCpp::App::DebuggerController::paused,
                     [&paused](const QString&, int) { paused = true; });
    ASSERT_TRUE(controller.start(exe_, dir_.path(),
                                 {{QDir(dir_.path()).filePath(
                                       QStringLiteral("demo.cpp")),
                                   19}}));  // 0-based 19 = line 20 (printf)
    ASSERT_TRUE(waitFor([&] { return paused; }))
        << "gdb never reported a pause";
    ASSERT_TRUE(waitFor([&] { return controller.isRunning(); }));

    inspector.requestLocals();
    qInfo() << "busy after request:" << inspector.isBusy();
    ASSERT_TRUE(waitFor([&] {
        return !locals.isEmpty() || !failure.isEmpty();
    })) << "no locals and no failure";
    qInfo() << "busy after answer:" << inspector.isBusy();

    EXPECT_TRUE(failure.isEmpty()) << failure.toStdString();
    ASSERT_FALSE(locals.isEmpty());

    QString data;
    QString label;
    QString counter;
    for (const DebugValue& value : locals) {
        if (value.name == QLatin1String("data")) {
            data = value.value;
        } else if (value.name == QLatin1String("label")) {
            label = value.value;
        } else if (value.name == QLatin1String("counter")) {
            counter = value.value;
        }
    }
    // The two aggregates needed the second round; an implementation that only
    // did the first would leave "<aggregate>" here.
    EXPECT_TRUE(data.contains(QLatin1String("1, 2, 3, 4")))
        << data.toStdString();
    EXPECT_TRUE(label.contains(QLatin1String("lightcpp")))
        << label.toStdString();
    EXPECT_EQ(counter, QStringLiteral("7"));

    // The stack came along with the same answer, with a path the editor can
    // open and a 0-based line.
    ASSERT_FALSE(frames.isEmpty());
    EXPECT_EQ(frames.first().function, QStringLiteral("main"));
    EXPECT_TRUE(QFileInfo::exists(frames.first().file))
        << frames.first().file.toStdString();
    // gdb reports 1-based lines; the plugin hands the editor 0-based ones.
    EXPECT_EQ(frames.first().line, 19);

    controller.stop();
}

TEST_F(GdbInspectTest, EvaluateRegistersAndThreadsAnswerThroughTheDialect)
{
    LightCpp::App::DebuggerController controller;
    controller.setDebuggerPath(gdbPath_);
    if (g_traceDebugger) {
        QObject::connect(&controller, &LightCpp::App::DebuggerController::logLine,
                         [](const QString& line) { qInfo().noquote() << "GDB|" << line; });
    }
    DebugInspector inspector;
    inspector.setController(&controller);
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    inspector.setDialect(&dialect);

    QList<DebugValue> registers;
    QList<DebugValue> evaluated;
    QList<LightCpp::Plugin::DebugThread> threads;
    QObject::connect(&inspector, &DebugInspector::registersReady,
                     [&registers](const QList<DebugValue>& values) {
                         registers = values;
                     });
    QObject::connect(&inspector, &DebugInspector::evaluateReady,
                     [&evaluated](const QString&, const QList<DebugValue>& values) {
                         evaluated = values;
                     });
    QObject::connect(&inspector, &DebugInspector::threadsReady,
                     [&threads](const QList<LightCpp::Plugin::DebugThread>& list) {
                         threads = list;
                     });

    bool paused = false;
    QObject::connect(&controller, &LightCpp::App::DebuggerController::paused,
                     [&paused](const QString&, int) { paused = true; });
    ASSERT_TRUE(controller.start(exe_, dir_.path(),
                                 {{QDir(dir_.path()).filePath(
                                       QStringLiteral("demo.cpp")),
                                   18}}));
    ASSERT_TRUE(waitFor([&] { return paused; }));

    inspector.requestRegisters();
    ASSERT_TRUE(waitFor([&] { return !registers.isEmpty(); }));
    // rax..r15 at least; x86-64 gdb prints them all.
    EXPECT_GE(registers.size(), 16);
    bool hasRip = false;
    for (const DebugValue& value : registers) {
        hasRip = hasRip || value.name == QLatin1String("rip");
    }
    EXPECT_TRUE(hasRip);

    inspector.requestEvaluate(QStringLiteral("counter + 1"));
    ASSERT_TRUE(waitFor([&] { return !evaluated.isEmpty(); }));
    ASSERT_FALSE(evaluated.isEmpty());
    EXPECT_EQ(evaluated.constFirst().value, QStringLiteral("8"));

    inspector.requestThreads();
    ASSERT_TRUE(waitFor([&] { return !threads.isEmpty(); }));
    EXPECT_EQ(threads.constFirst().id, 1);

    controller.stop();
}

TEST_F(GdbInspectTest, ConsecutiveRequestsDoNotAnswerEachOther)
{
    // Two questions in a row with no pause in between: the second one
    // supersedes the first, and each answer must reach its own signal. This is
    // what the marker/prompt pairing buys — without it the locals reply would
    // be parsed as the evaluate reply and vice versa.
    LightCpp::App::DebuggerController controller;
    controller.setDebuggerPath(gdbPath_);
    if (g_traceDebugger) {
        QObject::connect(&controller, &LightCpp::App::DebuggerController::logLine,
                         [](const QString& line) { qInfo().noquote() << "GDB|" << line; });
    }
    DebugInspector inspector;
    inspector.setController(&controller);
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    inspector.setDialect(&dialect);

    QList<DebugValue> evaluated;
    QString evaluatedExpression;
    QObject::connect(&inspector, &DebugInspector::evaluateReady,
                     [&](const QString& expression, const QList<DebugValue>& values) {
                         evaluatedExpression = expression;
                         evaluated = values;
                     });
    QList<DebugValue> locals;
    QObject::connect(&inspector, &DebugInspector::localsReady,
                     [&locals](const QList<DebugValue>& values) {
                         locals = values;
                     });

    bool paused = false;
    QObject::connect(&controller, &LightCpp::App::DebuggerController::paused,
                     [&paused](const QString&, int) { paused = true; });
    ASSERT_TRUE(controller.start(exe_, dir_.path(),
                                 {{QDir(dir_.path()).filePath(
                                       QStringLiteral("demo.cpp")),
                                   19}}));
    ASSERT_TRUE(waitFor([&] { return paused; }));

    // Ask for locals, then immediately for an expression without waiting: the
    // evaluate request replaces the locals one.
    inspector.requestLocals();
    inspector.requestEvaluate(QStringLiteral("counter * 2"));
    ASSERT_TRUE(waitFor([&] { return !evaluated.isEmpty(); }))
        << "the evaluate request never answered";
    EXPECT_EQ(evaluatedExpression, QStringLiteral("counter * 2"));
    EXPECT_EQ(evaluated.constFirst().value, QStringLiteral("14"));
    // The superseded locals request must not have delivered anything, and
    // above all must not have had its reply parsed as this expression's value.
    EXPECT_TRUE(locals.isEmpty());

    // Now a clean locals request still works after that.
    inspector.requestLocals();
    ASSERT_TRUE(waitFor([&] { return !locals.isEmpty(); }))
        << "locals did not recover after a superseded request";
    EXPECT_FALSE(locals.isEmpty());

    controller.stop();
}


TEST_F(GdbInspectTest, AttachedProcessCanBeInterruptedAndInspected)
{
#ifdef Q_OS_LINUX
    // Attaching gdb to a sibling process needs ptrace permission. A container
    // that drops CAP_SYS_PTRACE while yama's ptrace_scope is 1 cannot do it,
    // and no debugger code can change that; skip instead of reporting a
    // product regression that is really a host restriction.
    {
        QFile scopeFile(QStringLiteral("/proc/sys/kernel/yama/ptrace_scope"));
        QByteArray scope;
        if (scopeFile.open(QIODevice::ReadOnly)) {
            scope = scopeFile.readAll().trimmed();
        }
        if (!scope.isEmpty() && scope != "0") {
            QFile statusFile(QStringLiteral("/proc/self/status"));
            bool canPtrace = false;
            if (statusFile.open(QIODevice::ReadOnly)) {
                const QByteArray status = statusFile.readAll();
                const int pos = status.indexOf("CapEff:");
                if (pos >= 0) {
                    const QByteArray hex =
                        status.mid(pos + 7).trimmed().split('\t').value(0).trimmed();
                    const quint64 capabilities =
                        hex.toULongLong(nullptr, 16);
                    canPtrace = (capabilities & (quint64{1} << 19)) != 0;
                }
            }
            if (!canPtrace) {
                GTEST_SKIP() << "ptrace attach is disabled in this container "
                                "(yama ptrace_scope=" << scope.toStdString()
                             << ", no CAP_SYS_PTRACE)";
            }
        }
    }
#endif

    // The attach path end to end: a program that is already running, no
    // breakpoints, no `run`. What has to be true afterwards is that the stack
    // is readable (symbols came from the executable) and that Pause works —
    // the latter is the reason the plugin sends `-gdb-set mi-async on` before
    // attaching.
    LightCpp::App::DebuggerController controller;
    controller.setDebuggerPath(gdbPath_);
    if (g_traceDebugger) {
        QObject::connect(&controller, &LightCpp::App::DebuggerController::logLine,
                         [](const QString& line) { qInfo().noquote() << "GDB|" << line; });
    }
    DebugInspector inspector;
    inspector.setController(&controller);
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    inspector.setDialect(&dialect);

    // A program that loops forever: nothing to break on, so it must be
    // interrupted to be inspected.
    const QString loopSource = QDir(dir_.path()).filePath(QStringLiteral("loop.cpp"));
    {
        QFile file(loopSource);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QTextStream out(&file);
        out << "#include <unistd.h>\n"
               "long spin() {\n"
               "    volatile long n = 0;\n"
               "    for (;;) { ++n; usleep(20000); }\n"
               "    return n;\n"
               "}\n"
               "int main() { return static_cast<int>(spin()); }\n";
    }
    const QString loopExe = QDir(dir_.path()).filePath(QStringLiteral("loopbin"));
    QProcess build;
    build.start(compiler_, {QStringLiteral("-g"), QStringLiteral("-O0"),
                            QStringLiteral("-o"), loopExe, loopSource});
    ASSERT_TRUE(build.waitForFinished(60000));
    ASSERT_EQ(build.exitCode(), 0) << build.readAllStandardError().toStdString();

    QProcess target;
    target.start(loopExe, {});
    ASSERT_TRUE(target.waitForStarted(5000));
    // Let it get past the loader, so the frames are the program's own.
    QThread::msleep(300);

    QList<LightCpp::Plugin::DebugFrame> frames;
    QObject::connect(&inspector, &DebugInspector::callStackReady,
                     [&frames](const QList<LightCpp::Plugin::DebugFrame>& parsed) {
                         frames = parsed;
                     });
    bool paused = false;
    QObject::connect(&controller, &LightCpp::App::DebuggerController::paused,
                     [&paused](const QString&, int) { paused = true; });

    const auto plan = dialect.attachCommands(
        [&] {
            LightCpp::Plugin::DebuggerDialect::AttachRequest value;
            value.kind = LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Process;
            value.target = QString::number(target.processId());
            value.executable = loopExe;
            return value;
        }());
    ASSERT_FALSE(plan.startCommands.isEmpty()) << plan.reason.toStdString();

    // Attach does not resume here: the test wants the paused state, and
    // asking for it with resumeAfterAttach=false is the same code path a
    // core file uses.
    ASSERT_TRUE(controller.startAttached(loopExe, dir_.path(),
                                         plan.startCommands, false));
    ASSERT_TRUE(waitFor([&] { return paused || controller.isPaused(); }))
        << "gdb never reported the attached process as stopped";

    inspector.requestCallStack();
    ASSERT_TRUE(waitFor([&] { return !frames.isEmpty(); }));
    // Symbols came from the executable: at least one frame names a function
    // from loop.cpp rather than printing a bare address.
    bool named = false;
    for (const auto& frame : frames) {
        named = named || frame.function.contains(QLatin1String("spin"))
                || frame.function.contains(QLatin1String("main"));
    }
    EXPECT_TRUE(named) << "no frame from the attached program";

    // Now the part mi-async exists for: resume, then interrupt.
    paused = false;
    controller.cont();
    ASSERT_TRUE(waitFor([&] { return !controller.isPaused(); }))
        << "the target did not resume";
    controller.interrupt(dialect.interruptCommand());
    ASSERT_TRUE(waitFor([&] { return paused || controller.isPaused(); }, 8000))
        << "the interrupt never stopped the running target";

    controller.stop();
    target.kill();
    target.waitForFinished(3000);
}

TEST_F(GdbInspectTest, CoreFileYieldsAFrameWithSources)
{
    LightCpp::App::DebuggerController controller;
    controller.setDebuggerPath(gdbPath_);
    if (g_traceDebugger) {
        QObject::connect(&controller, &LightCpp::App::DebuggerController::logLine,
                         [](const QString& line) { qInfo().noquote() << "GDB|" << line; });
    }
    DebugInspector inspector;
    inspector.setController(&controller);
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    inspector.setDialect(&dialect);

    // A program that segfaults, run once to produce a core.
    const QString crashSource = QDir(dir_.path()).filePath(QStringLiteral("crash.cpp"));
    {
        QFile file(crashSource);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QTextStream out(&file);
        out << "int boom(int* p) { *p = 1; return 0; }\n"
               "int main() { return boom(nullptr); }\n";
    }
    const QString crashExe = QDir(dir_.path()).filePath(QStringLiteral("crashbin"));
    QProcess build;
    build.start(compiler_, {QStringLiteral("-g"), QStringLiteral("-O0"),
                            QStringLiteral("-o"), crashExe, crashSource});
    ASSERT_TRUE(build.waitForFinished(60000));
    ASSERT_EQ(build.exitCode(), 0) << build.readAllStandardError().toStdString();

    QProcess crash;
    crash.setWorkingDirectory(dir_.path());
    crash.start(QStringLiteral("/bin/sh"),
                {QStringLiteral("-c"),
                 QStringLiteral("ulimit -c unlimited; exec \"%1\"").arg(crashExe)});
    ASSERT_TRUE(crash.waitForFinished(15000));
    // The kernel writes `core` into the working directory on this platform;
    // a system with a piped core_pattern writes nowhere, which is not this
    // test's failure to report.
    const QString corePath = QDir(dir_.path()).filePath(QStringLiteral("core"));
    if (!QFileInfo::exists(corePath)) {
        GTEST_SKIP() << "no core file produced (core_pattern is not a file)";
    }

    QList<LightCpp::Plugin::DebugFrame> frames;
    QObject::connect(&inspector, &DebugInspector::callStackReady,
                     [&frames](const QList<LightCpp::Plugin::DebugFrame>& parsed) {
                         frames = parsed;
                     });

    LightCpp::Plugin::DebuggerDialect::AttachRequest request;
    request.kind = LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind::Core;
    request.target = corePath;
    request.executable = crashExe;
    const auto plan = dialect.attachCommands(request);
    ASSERT_FALSE(plan.startCommands.isEmpty()) << plan.reason.toStdString();

    // A core has nothing to resume: the process is already dead.
    ASSERT_TRUE(controller.startAttached(crashExe, dir_.path(),
                                         plan.startCommands, false));
    ASSERT_TRUE(waitFor([&] { return controller.isPaused(); }))
        << "gdb did not treat the core as stopped";

    inspector.requestCallStack();
    ASSERT_TRUE(waitFor([&] { return !frames.isEmpty(); }));
    // The interesting claim: frames from a dead process resolve to source.
    EXPECT_EQ(frames.constFirst().function, QStringLiteral("boom"));
    EXPECT_TRUE(frames.constFirst().file.endsWith(QLatin1String("crash.cpp")))
        << frames.constFirst().file.toStdString();
    // `int boom(int* p) { *p = 1; ... }` is line 1, 0-based 0.
    EXPECT_EQ(frames.constFirst().line, 0);

    controller.stop();
}

}  // namespace
