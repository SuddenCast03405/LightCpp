#include "LightCpp/App/TestController.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSet>
#include <QTemporaryDir>
#include <QTimer>

#include <algorithm>

namespace LightCpp::App {

namespace {

/// How much child output is kept. A test that prints in a loop would
/// otherwise fill memory before the timeout stops it; the cap is generous
/// (a full ctest run of this repository is a few hundred kilobytes) and the
/// truncation is reported in the log rather than hidden.
constexpr qint64 kMaxOutputBytes = 8 * 1024 * 1024;

/// A benchmark mean in the unit a person reads: "1.234 ms" rather than
/// "1234000 ns".
QString durationText(qint64 ns)
{
    if (ns < 0) {
        return QStringLiteral("?");
    }
    if (ns < 1000) {
        return QStringLiteral("%1 ns").arg(ns);
    }
    if (ns < 1000 * 1000) {
        return QStringLiteral("%1 us").arg(ns / 1000.0, 0, 'f', 3);
    }
    return QStringLiteral("%1 ms").arg(ns / (1000.0 * 1000.0), 0, 'f', 3);
}

/// The file name a report is written under, by format. The adapter spells the
/// flag; the name is the host's, because the host is what has to find the file
/// again. An unknown format still gets a name so a future adapter works
/// without a change here.
QString structuredFileName(const QString& format)
{
    if (format == QLatin1String("gtest-xml")) {
        return QStringLiteral("gtest-report.xml");
    }
    if (format == QLatin1String("junit-xml")) {
        return QStringLiteral("junit-report.xml");
    }
    if (format == QLatin1String("catch2-xml")) {
        return QStringLiteral("catch2-report.xml");
    }
    return QStringLiteral("test-report.txt");
}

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

void TestController::setRunOptions(int parallelJobs, int perTestTimeoutSec,
                                   const QString& label,
                                   const QStringList& environment)
{
    parallelJobs_ = parallelJobs > 0 ? parallelJobs : 0;
    perTestTimeoutSec_ = perTestTimeoutSec > 0 ? perTestTimeoutSec : 0;
    label_ = label;
    environment_ = environment;
}

void TestController::setRandomSeed(int seed)
{
    randomSeed_ = seed > 0 ? seed : 0;
}

/// The request every adapter is handed: the setup fields plus the options a
/// preset may have contributed.
LightCpp::Plugin::TestRequest
TestController::makeRequest(const QString& filter) const
{
    LightCpp::Plugin::TestRequest request;
    request.executable = executable_;
    request.workingDirectory = workingDirectory_;
    request.filter = filter;
    request.label = label_;
    request.parallelJobs = parallelJobs_;
    request.perTestTimeoutSec = perTestTimeoutSec_;
    request.environment = environment_;
    request.randomSeed = randomSeed_;
    return request;
}

void TestController::prepareStructuredOutput(
    LightCpp::Plugin::TestRequest& request)
{
    structuredPath_.clear();
    structuredDir_.reset();
    const QString format = provider_->structuredOutputFormat();
    if (format.isEmpty()) {
        return;
    }
    structuredDir_ = std::make_unique<QTemporaryDir>();
    if (!structuredDir_->isValid()) {
        // Falling back to the text log is honest: the run still produces
        // verdicts, it just loses the durations the report would have added.
        emit logLine(tr("(cannot create a directory for the %1 report; "
                        "reading the plain output instead)")
                         .arg(provider_->label()));
        structuredDir_.reset();
        return;
    }
    structuredPath_ = structuredDir_->filePath(structuredFileName(format));
    request.structuredOutputPath = structuredPath_;
}

QList<LightCpp::Plugin::TestOutcome> TestController::mergeStructured(
    const QList<LightCpp::Plugin::TestOutcome>& structured,
    const QList<LightCpp::Plugin::TestOutcome>& fromText) const
{
    if (structured.isEmpty()) {
        return fromText;
    }
    QList<LightCpp::Plugin::TestOutcome> merged = structured;
    QSet<QString> known;
    known.reserve(structured.size());
    for (const LightCpp::Plugin::TestOutcome& outcome : structured) {
        known.insert(outcome.name);
    }
    // A row the report never mentions is the text parser's evidence that
    // something happened outside a case: a crash, a timeout, a binary that
    // exited before the first verdict. Dropping it would turn a red run green.
    for (const LightCpp::Plugin::TestOutcome& outcome : fromText) {
        if (!known.contains(outcome.name)) {
            merged.append(outcome);
        }
    }
    return merged;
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
    const LightCpp::Plugin::TestRequest request = makeRequest(QString());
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
    LightCpp::Plugin::TestRequest request = makeRequest(name);
    prepareStructuredOutput(request);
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

void TestController::rerunFailed()
{
    if (isBusy()) {
        return;
    }
    if (provider_ == nullptr) {
        abortWithError(tr("No test framework adapter is loaded, so the failed "
                          "cases cannot be re-run."));
        return;
    }
    if (executable_.isEmpty()) {
        abortWithError(tr("No test executable is configured."));
        return;
    }
    if (lastFailed_.isEmpty()) {
        emit error(tr("The last run had no failures to re-run."));
        return;
    }
    if (lastFailed_.size() == 1) {
        // One case is expressible in every framework's own filter syntax, so
        // the single-failure path never depends on the adapter knowing how to
        // select several.
        runCase(lastFailed_.first());
        return;
    }
    LightCpp::Plugin::TestRequest request = makeRequest(QString());
    prepareStructuredOutput(request);
    const LightCpp::Plugin::TestCommand command =
        provider_->rerunFailedCommand(request, lastFailed_);
    if (command.isEmpty()) {
        structuredPath_.clear();
        structuredDir_.reset();
        emit error(tr("%1 cannot select several cases in one run; re-run them "
                      "one at a time.")
                       .arg(provider_->label()));
        return;
    }
    runCommand(command, Mode::Running, QString());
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
    // A CTest "executable" is a build directory, and that directory is where
    // the run must start; taking its parent (what absolutePath() of a
    // directory means) would put ctest outside the tree it was asked about.
    const QFileInfo executableInfo(executable_);
    const QString workDir =
        !workingDirectory_.isEmpty()
            ? workingDirectory_
            : (executableInfo.isDir() ? executableInfo.absoluteFilePath()
                                      : executableInfo.absolutePath());
    if (!workDir.isEmpty()) {
        process_->setWorkingDirectory(workDir);
    }
    if (!environment_.isEmpty()) {
        // Added to the IDE's own environment rather than replacing it: a test
        // still needs PATH and HOME to start.
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (const QString& entry : environment_) {
            const int separator = entry.indexOf(QLatin1Char('='));
            if (separator > 0) {
                env.insert(entry.left(separator), entry.mid(separator + 1));
            }
        }
        process_->setProcessEnvironment(env);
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
        lastFailed_.clear();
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
    if (!structuredPath_.isEmpty()) {
        QFile report(structuredPath_);
        if (report.open(QIODevice::ReadOnly)) {
            const QString text = QString::fromUtf8(report.readAll());
            report.close();
            const QList<LightCpp::Plugin::TestOutcome> structured =
                provider_->parseStructuredOutput(text);
            if (structured.isEmpty()) {
                // An empty or unreadable report is worth saying out loud:
                // otherwise the durations simply never appear and the reason
                // is invisible.
                emit logLine(tr("(the %1 report was empty or unreadable; "
                                "using the plain output)")
                                 .arg(provider_->label()));
            } else {
                outcomes = mergeStructured(structured, outcomes);
            }
        }
        structuredPath_.clear();
        structuredDir_.reset();
    }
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
    for (const LightCpp::Plugin::BenchmarkResult& benchmark :
         provider_->parseBenchmarks(output)) {
        QString line = tr("benchmark %1: mean %2")
                           .arg(benchmark.name, durationText(benchmark.meanNs));
        if (benchmark.stdDevNs >= 0) {
            line += tr(" (+/- %1)").arg(durationText(benchmark.stdDevNs));
        }
        emit logLine(line);
    }
    lastFailed_.clear();
    for (const LightCpp::Plugin::TestOutcome& outcome : outcomes) {
        if (outcome.status == LightCpp::Plugin::TestStatus::Failed ||
            outcome.status == LightCpp::Plugin::TestStatus::Error) {
            lastFailed_.append(outcome.name);
        }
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
