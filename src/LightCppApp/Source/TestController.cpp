#include "LightCpp/App/TestController.hpp"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>

#include <algorithm>

namespace LightCpp::App {

namespace {

/// How much child output is kept. A test that prints in a loop would
/// otherwise fill memory before the timeout stops it; the cap is generous
/// (a full ctest run of this repository is a few hundred kilobytes) and the
/// truncation is reported in the log rather than hidden.
constexpr qint64 kMaxOutputBytes = 8 * 1024 * 1024;

}  // namespace

TestController::TestController(QObject* parent) : QObject(parent)
{
    qRegisterMetaType<LightCpp::Plugin::TestCase>("LightCpp::Plugin::TestCase");
    qRegisterMetaType<LightCpp::Plugin::TestOutcome>("LightCpp::Plugin::TestOutcome");
    qRegisterMetaType<QList<LightCpp::Plugin::TestCase>>(
        "QList<LightCpp::Plugin::TestCase>");
    qRegisterMetaType<QList<LightCpp::Plugin::TestOutcome>>(
        "QList<LightCpp::Plugin::TestOutcome>");

    timeout_ = new QTimer(this);
    timeout_->setSingleShot(true);
    connect(timeout_, &QTimer::timeout, this, [this] {
        if (process_ == nullptr || mode_ == Mode::Idle) {
            return;
        }
        timedOut_ = true;
        emit logLine(tr("(timed out after %1 s — killing the test process)")
                         .arg(timeoutMs_ / 1000));
        // kill() rather than terminate(): a test blocked in a syscall ignores
        // SIGTERM, and the whole point of the timeout is that it ends.
        process_->kill();
    });
}

TestController::~TestController()
{
    if (process_ != nullptr) {
        process_->disconnect(this);
        process_->kill();
        process_->waitForFinished(2000);
    }
}

void TestController::setProvider(
    const LightCpp::Plugin::TestFrameworkProvider* provider)
{
    provider_ = provider;
}

void TestController::setExecutable(const QString& path)
{
    executable_ = path;
}

void TestController::setWorkingDirectory(const QString& dir)
{
    workingDirectory_ = dir;
}

void TestController::setTimeoutMs(int ms)
{
    if (ms > 0) {
        timeoutMs_ = ms;
    }
}

void TestController::discover()
{
    if (isBusy()) {
        return;
    }
    if (provider_ == nullptr) {
        abortWithError(tr("No test framework adapter is loaded, so the tests "
                          "cannot be listed."));
        return;
    }
    if (executable_.isEmpty()) {
        abortWithError(tr("No test executable is configured."));
        return;
    }
    LightCpp::Plugin::TestRequest request;
    request.executable = executable_;
    request.workingDirectory = workingDirectory_;
    const LightCpp::Plugin::TestCommand command = provider_->discoverCommand(request);
    if (command.isEmpty()) {
        // A real answer, not an error: a plain executable has no way to list
        // itself. The host then runs it as a whole.
        emit logLine(tr("%1 cannot list its cases; Run All still runs the "
                        "whole binary.")
                         .arg(provider_->label()));
        emit discovered({});
        return;
    }
    runCommand(command, Mode::Discovering, QString());
}

void TestController::runAll()
{
    runCase(QString());
}

void TestController::runCase(const QString& name)
{
    if (isBusy()) {
        return;
    }
    if (provider_ == nullptr) {
        abortWithError(tr("No test framework adapter is loaded, so the tests "
                          "cannot be run."));
        return;
    }
    if (executable_.isEmpty()) {
        abortWithError(tr("No test executable is configured."));
        return;
    }
    LightCpp::Plugin::TestRequest request;
    request.executable = executable_;
    request.workingDirectory = workingDirectory_;
    request.filter = name;
    const LightCpp::Plugin::TestCommand command = provider_->runCommand(request);
    if (command.isEmpty()) {
        abortWithError(tr("%1 does not know how to run a test binary.")
                           .arg(provider_->label()));
        return;
    }
    lastFilter_ = name;
    runCommand(command, Mode::Running, name);
}

void TestController::rerun()
{
    if (!lastFilter_.isEmpty()) {
        runCase(lastFilter_);
        return;
    }
    runAll();
}

void TestController::stop()
{
    if (process_ == nullptr || mode_ == Mode::Idle) {
        return;
    }
    stoppedByUser_ = true;
    emit logLine(tr("(stopped by the user)"));
    process_->kill();
}

void TestController::runCommand(const LightCpp::Plugin::TestCommand& command,
                                Mode mode, const QString& filter)
{
    pendingFilter_ = filter;
    text_.clear();
    partialLine_.clear();
    totalBytes_ = 0;
    truncated_ = false;
    timedOut_ = false;
    stoppedByUser_ = false;

    process_ = new QProcess(this);
    process_->setProgram(command.program);
    process_->setArguments(command.arguments);
    process_->setProcessChannelMode(QProcess::MergedChannels);
    // A run that needs a home directory gets the executable's, not the IDE's
    // current one: a test that writes next to its data expects to find it.
    const QString workDir =
        workingDirectory_.isEmpty()
            ? QFileInfo(executable_).absolutePath()
            : workingDirectory_;
    if (!workDir.isEmpty()) {
        process_->setWorkingDirectory(workDir);
    }

    connect(process_, &QProcess::readyReadStandardOutput, this, [this] {
        appendOutput(process_->readAllStandardOutput());
    });
    connect(process_, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    onFailedToStart();
                }
            });
    connect(process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) { onFinished(); });

    setMode(mode);
    if (mode == Mode::Discovering) {
        emit discoveryStarted();
    } else {
        emit runStarted(filter);
    }

    process_->start();
    timeout_->start(timeoutMs_);
}

void TestController::onFailedToStart()
{
    const QString reason = process_ != nullptr ? process_->errorString() : QString();
    const Mode mode = mode_;
    teardown();
    setMode(Mode::Idle);
    emit logLine(tr("(could not start the test process: %1)").arg(reason));
    if (mode == Mode::Discovering) {
        emit discovered({});
    } else {
        emit finished({}, false);
    }
}

void TestController::appendOutput(const QByteArray& chunk)
{
    if (chunk.isEmpty()) {
        return;
    }
    if (totalBytes_ >= kMaxOutputBytes) {
        if (!truncated_) {
            truncated_ = true;
            emit logLine(tr("(output truncated at %1 MB)")
                             .arg(kMaxOutputBytes / (1024 * 1024)));
        }
        return;
    }
    totalBytes_ += chunk.size();
    const QString text = QString::fromLocal8Bit(chunk);
    text_ += text;
    partialLine_ += text;

    int newline = partialLine_.indexOf(QLatin1Char('\n'));
    while (newline >= 0) {
        QString line = partialLine_.left(newline);
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }
        emit logLine(line);
        partialLine_.remove(0, newline + 1);
        newline = partialLine_.indexOf(QLatin1Char('\n'));
    }
}

void TestController::flushPartialLine()
{
    if (!partialLine_.isEmpty()) {
        emit logLine(partialLine_);
        partialLine_.clear();
    }
}

void TestController::onFinished()
{
    if (process_ == nullptr) {
        return;
    }
    appendOutput(process_->readAllStandardOutput());
    flushPartialLine();

    LightCpp::Plugin::TestRunOutput output;
    output.text = text_;
    output.exitCode = process_->exitCode();
    output.timedOut = timedOut_ || stoppedByUser_;
    output.crashed = process_->exitStatus() == QProcess::CrashExit && !output.timedOut;

    const Mode mode = mode_;
    teardown();
    setMode(Mode::Idle);

    if (provider_ == nullptr) {
        emit finished({}, output.timedOut);
        return;
    }
    if (mode == Mode::Discovering) {
        const QList<LightCpp::Plugin::TestCase> cases =
            provider_->parseDiscovery(output);
        if (cases.isEmpty() && !output.text.trimmed().isEmpty() &&
            output.exitCode != 0) {
            emit error(tr("%1 could not list the cases (exit code %2).")
                           .arg(provider_->label())
                           .arg(output.exitCode));
        }
        emit discovered(cases);
        return;
    }

    QList<LightCpp::Plugin::TestOutcome> outcomes = provider_->parseRun(output);
    if (outcomes.isEmpty()) {
        // The adapter recognised nothing at all. Saying "passed" here would be
        // a lie; one Error row with the last line of output is the most
        // useful thing left to show.
        LightCpp::Plugin::TestOutcome outcome;
        outcome.name = tr("(no results)");
        outcome.status = output.timedOut ? LightCpp::Plugin::TestStatus::Failed
                                         : LightCpp::Plugin::TestStatus::Error;
        outcome.message = output.timedOut ? tr("timed out")
                                          : tr("the adapter recognised no output");
        outcomes.append(outcome);
    }
    emit finished(outcomes, output.timedOut);
}

void TestController::setMode(Mode mode)
{
    if (mode_ == mode) {
        return;
    }
    mode_ = mode;
    emit modeChanged(mode);
}

void TestController::abortWithError(const QString& message)
{
    emit logLine(QStringLiteral("(%1)").arg(message));
    emit error(message);
}

void TestController::teardown()
{
    timeout_->stop();
    if (process_ == nullptr) {
        return;
    }
    process_->disconnect(this);
    process_->deleteLater();
    process_ = nullptr;
}

}  // namespace LightCpp::App
