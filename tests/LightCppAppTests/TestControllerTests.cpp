// TestControllerTests — the runner, against real child processes.
//
// The adapter is a stub here on purpose: what this suite pins down is the
// host half — one process at a time, merged output, the timeout that actually
// kills, "rerun means the same filter", and the refusal to run without an
// adapter. The framework half is TestFrameworkTests.
//
// The children are /bin/sh running a script written into a temporary
// directory, so the run is a real QProcess with real pipes and real exit
// codes — a fake would not have caught the two bugs this file was written
// against: a run whose output arrives after finished() (the tail was lost),
// and a timeout that called terminate() on a sleeping child (which ignores
// SIGTERM and kept the "timeout" running until it finished on its own).

#include "LightCpp/App/TestController.hpp"

#include "GtestProvider.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

#include <functional>

using LightCpp::App::TestController;
using LightCpp::Plugin::TestCase;
using LightCpp::Plugin::TestCommand;
using LightCpp::Plugin::TestFrameworkProvider;
using LightCpp::Plugin::TestOutcome;
using LightCpp::Plugin::TestRequest;
using LightCpp::Plugin::TestRunOutput;
using LightCpp::Plugin::TestStatus;

namespace {

/// The shell that runs the script below. A native Windows process cannot
/// execute the POSIX path "/bin/sh"; the MSYS2/Git shell is on PATH instead.
QString shellPath()
{
    return QStandardPaths::findExecutable(QStringLiteral("sh"));
}

/// A framework whose output is three words per line. Deliberately not a real
/// framework: the point is that the controller never looks inside the text.
class ScriptedProvider : public TestFrameworkProvider {
public:
    [[nodiscard]] QString id() const override { return QStringLiteral("scripted"); }
    [[nodiscard]] QString label() const override { return QStringLiteral("Scripted"); }

    [[nodiscard]] TestCommand
    discoverCommand(const TestRequest& request) const override
    {
        return {shellPath(), {request.executable, QStringLiteral("--list")}};
    }

    [[nodiscard]] QList<TestCase>
    parseDiscovery(const TestRunOutput& output) const override
    {
        QList<TestCase> cases;
        for (const QString& line : output.text.split(QLatin1Char('\n'))) {
            if (line.startsWith(QLatin1String("case "))) {
                TestCase testCase;
                testCase.name = line.mid(5).trimmed();
                cases.append(testCase);
            }
        }
        return cases;
    }

    [[nodiscard]] TestCommand runCommand(const TestRequest& request) const override
    {
        QStringList arguments{request.executable, QStringLiteral("--run")};
        if (!request.filter.isEmpty()) {
            arguments << request.filter;
        }
        return {shellPath(), arguments};
    }

    [[nodiscard]] QList<TestOutcome>
    parseRun(const TestRunOutput& output) const override
    {
        QList<TestOutcome> outcomes;
        for (const QString& line : output.text.split(QLatin1Char('\n'))) {
            const QString text = line.trimmed();
            if (text.startsWith(QLatin1String("PASS "))) {
                TestOutcome outcome;
                outcome.name = text.mid(5).trimmed();
                outcome.status = TestStatus::Passed;
                outcomes.append(outcome);
            } else if (text.startsWith(QLatin1String("FAIL "))) {
                TestOutcome outcome;
                const QString rest = text.mid(5);
                const int colon = rest.indexOf(QLatin1String(": "));
                outcome.name = colon < 0 ? rest : rest.left(colon);
                outcome.message = colon < 0 ? QString() : rest.mid(colon + 2);
                outcome.status = TestStatus::Failed;
                outcomes.append(outcome);
            }
        }
        return outcomes;
    }
};

/// A provider whose adapter can also write a machine-readable report. The
/// file is written by the stub rather than by a child process on purpose: what
/// this suite pins down is the host's read-parse-merge path, and gtest's own
/// writer is exercised by TestFrameworkTests.
class ReportingProvider : public ScriptedProvider {
public:
    [[nodiscard]] QString structuredOutputFormat() const override
    {
        return QStringLiteral("scripted-xml");
    }

    [[nodiscard]] TestCommand runCommand(const TestRequest& request) const override
    {
        if (!request.structuredOutputPath.isEmpty()) {
            QFile file(request.structuredOutputPath);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(reportBody_);
            }
        }
        return ScriptedProvider::runCommand(request);
    }

    [[nodiscard]] QList<TestOutcome>
    parseStructuredOutput(const QString& text) const override
    {
        QList<TestOutcome> outcomes;
        if (!text.contains(QLatin1String("<case "))) {
            return outcomes;
        }
        TestOutcome alpha;
        alpha.name = QStringLiteral("alpha");
        alpha.status = TestStatus::Passed;
        // The text log never prints a duration; the report does.
        alpha.durationMs = 250;
        alpha.file = QStringLiteral("/src/a.cpp");
        alpha.line = 7;
        outcomes.append(alpha);
        return outcomes;
    }

    QByteArray reportBody_ = QByteArrayLiteral(
        "<report><case name=\"alpha\" time=\"0.25\"/></report>");
};

/// A provider whose adapter can select several cases in one run. It records
/// what the host asked for, because "the host passed the failure list through"
/// is the contract and the child process cannot show it.
class MultiFailureProvider : public ScriptedProvider {
public:
    [[nodiscard]] TestCommand
    rerunFailedCommand(const TestRequest& request,
                       const QStringList& failed) const override
    {
        requested_ = failed;
        TestCommand command = runCommand(request);
        command.arguments << failed.join(QLatin1Char(':'));
        return command;
    }

    mutable QStringList requested_;
};

/// A provider that cannot enumerate: the "plain executable" case.
class SilentProvider : public ScriptedProvider {
public:
    [[nodiscard]] TestCommand
    discoverCommand(const TestRequest&) const override
    {
        return {};
    }
};

bool spinUntil(const std::function<bool()>& predicate, int timeoutMs = 8000)
{
    QElapsedTimer timer;
    timer.start();
    while (!predicate()) {
        if (timer.elapsed() > timeoutMs) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

class TestControllerTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        if (shellPath().isEmpty()) {
            GTEST_SKIP() << "sh is not installed";
        }
        ASSERT_TRUE(dir_.isValid());
        script_ = dir_.filePath(QStringLiteral("run.sh"));
        QFile file(script_);
        // No QIODevice::Text: Windows would turn the script's newlines into
        // CRLF, which the shell then reads as part of the command word.
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        QTextStream out(&file);
        out << "#!/bin/sh\n"
               "if [ \"$1\" = \"--list\" ]; then\n"
               "  echo 'case alpha'\n"
               "  echo 'case beta'\n"
               "  exit 0\n"
               "fi\n"
               "if [ \"$2\" = \"slow\" ]; then\n"
               "  sleep 5\n"
               "  exit 0\n"
               "fi\n"
               "if [ \"$2\" = \"beta\" ]; then\n"
               "  echo 'FAIL beta: boom'\n"
               "  exit 1\n"
               "fi\n"
               "echo 'PASS alpha'\n"
               "echo 'PASS beta'\n"
               "exit 0\n";
        out.flush();
        ASSERT_TRUE(file.flush());
        file.close();
        ASSERT_TRUE(QFile::setPermissions(
            script_, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                         QFileDevice::ExeOwner | QFileDevice::ReadGroup |
                         QFileDevice::ReadOther));
    }

    void TearDown() override
    {
        delete controller_;
        controller_ = nullptr;
    }

    TestController* makeController(TestFrameworkProvider* provider)
    {
        // No parent: gtest's fixture is not a QObject, and the controller is
        // owned by TearDown() instead of by a widget tree.
        controller_ = new TestController();
        controller_->setProvider(provider);
        controller_->setExecutable(script_);
        controller_->setTimeoutMs(8000);
        return controller_;
    }

    /// A script where both cases fail, so one run produces two failures —
    /// the case "Rerun Failed" has to hand to the adapter as a list.
    QString twoFailureScript()
    {
        const QString path = dir_.filePath(QStringLiteral("two.sh"));
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            return {};
        }
        file.write("#!/bin/sh\n"
                   "echo 'FAIL alpha: one'\n"
                   "echo 'FAIL beta: two'\n"
                   "exit 1\n");
        file.close();
        QFile::setPermissions(path, QFileDevice::ReadOwner |
                                        QFileDevice::WriteOwner |
                                        QFileDevice::ExeOwner);
        return path;
    }

    QTemporaryDir dir_;
    QString script_;
    TestController* controller_ = nullptr;
    QList<TestCase> discovered_;
    QList<TestOutcome> finished_;
    QStringList log_;
    bool finishedSeen_ = false;
    bool timedOut_ = false;
    QString error_;
};

}  // namespace

TEST_F(TestControllerTest, DiscoveryCollectsTheCasesAndReturnsToIdle)
{
    ScriptedProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::discovered,
                     [this](const QList<TestCase>& cases) { discovered_ = cases; });

    controller_->discover();
    EXPECT_TRUE(controller_->isBusy());
    ASSERT_TRUE(spinUntil([this] { return !discovered_.isEmpty(); }));

    EXPECT_EQ(discovered_.size(), 2);
    EXPECT_EQ(discovered_.at(1).name, QStringLiteral("beta"));
    EXPECT_FALSE(controller_->isBusy());
}

TEST_F(TestControllerTest, RunTurnsTheOutputIntoOutcomes)
{
    ScriptedProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool timedOut) {
                         finished_ = outcomes;
                         timedOut_ = timedOut;
                         finishedSeen_ = true;
                     });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));

    ASSERT_EQ(finished_.size(), 2);
    EXPECT_EQ(finished_.at(0).name, QStringLiteral("alpha"));
    EXPECT_EQ(finished_.at(0).status, TestStatus::Passed);
    EXPECT_FALSE(timedOut_);
    EXPECT_EQ(controller_->lastFilter(), QString());
}

TEST_F(TestControllerTest, ExtraEnvironmentReachesTheChild)
{
    // A CTest preset can set ASAN_OPTIONS, a data directory, a locale. The
    // child has to see them, and it has to keep the environment it inherited:
    // a replacement environment without PATH would not even start sh.
    const QString script = dir_.filePath(QStringLiteral("env.sh"));
    QFile file(script);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("#!/bin/sh\n"
               "echo \"seen=${LIGHTC_OPT:-none}\"\n"
               "echo \"path=${PATH:+set}\"\n"
               "echo 'PASS alpha'\n"
               "exit 0\n");
    file.close();
    ASSERT_TRUE(QFile::setPermissions(
        script, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                    QFileDevice::ExeOwner | QFileDevice::ReadGroup |
                    QFileDevice::ReadOther));

    ScriptedProvider provider;
    makeController(&provider);
    controller_->setExecutable(script);
    controller_->setRunOptions(0, 0, QString(),
                               {QStringLiteral("LIGHTC_OPT=42")});
    QObject::connect(controller_, &TestController::logLine,
                     [this](const QString& line) { log_.append(line); });
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>&, bool) {
                         finishedSeen_ = true;
                     });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    EXPECT_TRUE(log_.contains(QStringLiteral("seen=42")));
    EXPECT_TRUE(log_.contains(QStringLiteral("path=set")));
}

TEST_F(TestControllerTest, TheReportCorrectsTheTextParse)
{
    // The text says alpha passed and beta failed; the report adds alpha's
    // duration and location. Merging keeps both: the report's alpha, then the
    // text-only beta, which the report never mentions.
    ReportingProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool) {
                         finished_ = outcomes;
                         finishedSeen_ = true;
                     });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));

    ASSERT_EQ(finished_.size(), 2);
    EXPECT_EQ(finished_.at(0).name, QStringLiteral("alpha"));
    EXPECT_EQ(finished_.at(0).status, TestStatus::Passed);
    EXPECT_EQ(finished_.at(0).durationMs, 250);
    EXPECT_EQ(finished_.at(0).file, QStringLiteral("/src/a.cpp"));
    // beta is text-only: the report never named it, so it keeps the text
    // parser's verdict and its "no duration" marker. That is what proves the
    // merge kept both sources instead of replacing one with the other.
    EXPECT_EQ(finished_.at(1).name, QStringLiteral("beta"));
    EXPECT_EQ(finished_.at(1).status, TestStatus::Passed);
    EXPECT_EQ(finished_.at(1).durationMs, -1);
}

TEST_F(TestControllerTest, AnEmptyReportFallsBackToTheTextAndSaysSo)
{
    // A report that parsed to nothing must not erase the run: the text parse
    // still has the verdicts, and the reason the durations are missing is in
    // the log rather than left to be guessed.
    ReportingProvider provider;
    provider.reportBody_ = QByteArrayLiteral("<report/>");
    makeController(&provider);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool) {
                         finished_ = outcomes;
                         finishedSeen_ = true;
                     });
    QObject::connect(controller_, &TestController::logLine,
                     [this](const QString& line) { log_.append(line); });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));

    ASSERT_EQ(finished_.size(), 2);
    EXPECT_EQ(finished_.at(0).durationMs, -1);
    EXPECT_TRUE(std::any_of(log_.cbegin(), log_.cend(), [](const QString& line) {
        return line.contains(QLatin1String("report was empty"));
    }));
}

#ifdef LIGHTCPP_APP_TEST_BINARY
TEST_F(TestControllerTest, ARealGtestBinaryWritesAReportTheHostReads)
{
    // The adapter's report flag and the report parser have to agree with the
    // real tool, not with a transcript of it. The child is this very binary
    // with a filter that selects one pure-parsing case, so the nested run
    // cannot recurse into this test.
    const QString binary = QString::fromUtf8(LIGHTCPP_APP_TEST_BINARY);
    if (!QFileInfo::exists(binary)) {
        GTEST_SKIP() << "the suite's own binary is not where the build said";
    }

    LightCpp::Plugin::Gtest::GtestProvider provider;
    TestController controller;
    controller.setProvider(&provider);
    controller.setExecutable(binary);
    controller.setTimeoutMs(60000);

    QList<TestOutcome> outcomes;
    bool seen = false;
    QObject::connect(&controller, &TestController::finished,
                     [&](const QList<TestOutcome>& result, bool) {
                         outcomes = result;
                         seen = true;
                     });

    const QString caseName =
        QStringLiteral("GtestProviderTest.DiscoveryGroupsCasesUnderTheirSuite");
    controller.runCase(caseName);
    ASSERT_TRUE(spinUntil([&] { return seen; }, 60000));

    ASSERT_EQ(outcomes.size(), 1);
    EXPECT_EQ(outcomes.first().name, caseName);
    EXPECT_EQ(outcomes.first().status, TestStatus::Passed);
    // Neither of these appears in the text log; both come from the report.
    EXPECT_GE(outcomes.first().durationMs, 0);
    EXPECT_TRUE(outcomes.first().file.endsWith(QLatin1String("TestFrameworkTests.cpp")));
    EXPECT_GT(outcomes.first().line, 0);
}
#endif

TEST_F(TestControllerTest, RerunFailedRepeatsTheOnlyFailure)
{
    ScriptedProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool) {
                         finished_ = outcomes;
                         finishedSeen_ = true;
                     });

    controller_->runCase(QStringLiteral("beta"));
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    ASSERT_EQ(controller_->lastFailed(), QStringList{QStringLiteral("beta")});

    finishedSeen_ = false;
    controller_->rerunFailed();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));

    ASSERT_EQ(finished_.size(), 1);
    EXPECT_EQ(finished_.at(0).name, QStringLiteral("beta"));
    EXPECT_EQ(finished_.at(0).status, TestStatus::Failed);
    EXPECT_EQ(controller_->lastFilter(), QStringLiteral("beta"));
}

TEST_F(TestControllerTest, RerunFailedWithNoFailuresSaysSo)
{
    ScriptedProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>&, bool) { finishedSeen_ = true; });
    QObject::connect(controller_, &TestController::error,
                     [this](const QString& message) { error_ = message; });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    ASSERT_TRUE(controller_->lastFailed().isEmpty());

    controller_->rerunFailed();
    EXPECT_FALSE(controller_->isBusy());
    EXPECT_TRUE(error_.contains(QLatin1String("no failures")));
}

TEST_F(TestControllerTest, RerunFailedHandsEveryFailureToTheAdapter)
{
    MultiFailureProvider provider;
    makeController(&provider);
    const QString failing = twoFailureScript();
    ASSERT_FALSE(failing.isEmpty());
    controller_->setExecutable(failing);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool) {
                         finished_ = outcomes;
                         finishedSeen_ = true;
                     });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    ASSERT_EQ(controller_->lastFailed(),
              (QStringList{QStringLiteral("alpha"), QStringLiteral("beta")}));

    finishedSeen_ = false;
    controller_->rerunFailed();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));

    EXPECT_EQ(provider.requested_,
              (QStringList{QStringLiteral("alpha"), QStringLiteral("beta")}));
    ASSERT_EQ(finished_.size(), 2);
}

TEST_F(TestControllerTest, AnAdapterWithoutMultiCaseRerunSaysSo)
{
    // The default hook means "I cannot select several cases". Running
    // everything instead would look like it worked and re-run the whole suite.
    ScriptedProvider provider;
    makeController(&provider);
    const QString failing = twoFailureScript();
    ASSERT_FALSE(failing.isEmpty());
    controller_->setExecutable(failing);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>&, bool) { finishedSeen_ = true; });
    QObject::connect(controller_, &TestController::error,
                     [this](const QString& message) { error_ = message; });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));

    controller_->rerunFailed();
    EXPECT_FALSE(controller_->isBusy());
    EXPECT_TRUE(error_.contains(QLatin1String("cannot select several cases")));
}

TEST_F(TestControllerTest, UnsetRunOptionsStayUnset)
{
    // A negative job count is not "-j -3"; it is "no preference", which is
    // what the panel passes when its spin box says serial.
    ScriptedProvider provider;
    makeController(&provider);
    controller_->setRunOptions(-3, -5, QString(), QStringList());
    EXPECT_EQ(controller_->parallelJobs(), 0);
    EXPECT_EQ(controller_->perTestTimeoutSec(), 0);
    EXPECT_TRUE(controller_->label().isEmpty());
}

TEST_F(TestControllerTest, RunOneCasePassesTheFilterAndKeepsItForRerun)
{
    ScriptedProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool) {
                         finished_ = outcomes;
                         finishedSeen_ = true;
                     });
    QObject::connect(controller_, &TestController::logLine,
                     [this](const QString& line) { log_.append(line); });

    controller_->runCase(QStringLiteral("beta"));
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    ASSERT_EQ(finished_.size(), 1);
    EXPECT_EQ(finished_.first().name, QStringLiteral("beta"));
    EXPECT_EQ(finished_.first().status, TestStatus::Failed);
    EXPECT_EQ(finished_.first().message, QStringLiteral("boom"));
    // The failing line reached the log while it was still running.
    EXPECT_TRUE(log_.contains(QStringLiteral("FAIL beta: boom")));

    finishedSeen_ = false;
    finished_.clear();
    controller_->rerun();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    EXPECT_EQ(controller_->lastFilter(), QStringLiteral("beta"));
    ASSERT_EQ(finished_.size(), 1);
    EXPECT_EQ(finished_.first().name, QStringLiteral("beta"));
}

TEST_F(TestControllerTest, TimeoutKillsASleepingChild)
{
    ScriptedProvider provider;
    makeController(&provider);
    controller_->setTimeoutMs(200);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>& outcomes, bool timedOut) {
                         finished_ = outcomes;
                         timedOut_ = timedOut;
                         finishedSeen_ = true;
                     });

    QElapsedTimer timer;
    timer.start();
    controller_->runCase(QStringLiteral("slow"));
    // 5 s of sleep, a 200 ms timeout: anything near five seconds means the
    // timeout did not actually kill the child.
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    EXPECT_LT(timer.elapsed(), 4000);
    EXPECT_TRUE(timedOut_);
    EXPECT_FALSE(controller_->isBusy());
}

TEST_F(TestControllerTest, StopEndsTheRunItStarted)
{
    ScriptedProvider provider;
    makeController(&provider);
    controller_->setTimeoutMs(30000);
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>&, bool timedOut) {
                         timedOut_ = timedOut;
                         finishedSeen_ = true;
                     });

    controller_->runCase(QStringLiteral("slow"));
    // Give the child time to be spawned and reach its sleep, so stop() has a
    // live process to kill rather than racing the start.
    QElapsedTimer warmUp;
    warmUp.start();
    while (warmUp.elapsed() < 300) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    ASSERT_TRUE(controller_->isBusy());
    controller_->stop();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    // A cancelled run must not be reported as a success.
    EXPECT_TRUE(timedOut_);
}

TEST_F(TestControllerTest, WithoutAnAdapterNothingRunsButTheErrorIsReported)
{
    TestController controller;
    controller.setExecutable(script_);
    QObject::connect(&controller, &TestController::error,
                     [this](const QString& message) { error_ = message; });

    controller.runAll();
    EXPECT_FALSE(controller.isBusy());
    EXPECT_FALSE(error_.isEmpty());
    EXPECT_NE(error_.indexOf(QStringLiteral("adapter")), -1)
        << error_.toStdString();
}

TEST_F(TestControllerTest, AProviderThatCannotEnumerateSaysSoAndDoesNotFail)
{
    SilentProvider provider;
    makeController(&provider);
    QObject::connect(controller_, &TestController::discovered,
                     [this](const QList<TestCase>& cases) { discovered_ = cases; });
    QObject::connect(controller_, &TestController::logLine,
                     [this](const QString& line) { log_.append(line); });

    controller_->discover();
    // "It says so and does not fail": a log line, no cases, no process, no
    // error. The panel then shows nothing and Run All still works.
    ASSERT_TRUE(spinUntil([this] { return !log_.isEmpty(); }, 2000));
    EXPECT_TRUE(discovered_.isEmpty());
    EXPECT_FALSE(controller_->isBusy());
    EXPECT_NE(log_.join(QLatin1Char('\n'))
                  .indexOf(QStringLiteral("cannot list")),
              -1);
}

TEST_F(TestControllerTest, AMissingBinaryIsAnErrorNotACrash)
{
    ScriptedProvider provider;
    controller_ = new TestController();
    controller_->setProvider(&provider);
    controller_->setExecutable(dir_.filePath(QStringLiteral("does-not-exist")));
    QObject::connect(controller_, &TestController::finished,
                     [this](const QList<TestOutcome>&, bool timedOut) {
                         timedOut_ = timedOut;
                         finishedSeen_ = true;
                     });
    QObject::connect(controller_, &TestController::logLine,
                     [this](const QString& line) { log_.append(line); });

    controller_->runAll();
    ASSERT_TRUE(spinUntil([this] { return finishedSeen_; }));
    EXPECT_FALSE(timedOut_);
    EXPECT_FALSE(controller_->isBusy());
    EXPECT_FALSE(log_.isEmpty());
}
