// TestController — one process at a time, one timeout, one verdict.
//
// The host-side half of test running: it starts the command the adapter
// spells, merges stdout and stderr in arrival order, enforces the timeout,
// and hands the collected output back to the adapter for parsing. It knows
// nothing about gtest, Catch2 or CTest, which is why adding a fifth framework
// is a plugin and not a patch here.
//
// Everything is asynchronous. A test run is exactly the kind of child that
// hangs (a deadlocked mutex, a waiting-for-input prompt), so the UI must stay
// responsive while the timer counts down — a blocking waitForFinished() would
// freeze the window for the whole timeout instead of letting Stop work.

#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>

#include <memory>

#include "LightCpp/Plugin/TestFramework.hpp"

class QProcess;
class QTemporaryDir;
class QTimer;

namespace LightCpp::App {

class TestController : public QObject {
    Q_OBJECT
public:
    /// What the controller is doing right now. Discovering and running are
    /// separate because a discovery that hangs must not look like a run.
    enum class Mode { Idle, Discovering, Running };
    Q_ENUM(Mode)

    explicit TestController(QObject* parent = nullptr);
    ~TestController() override;

    /// The adapter to drive. Not owned; nullptr means "no framework loaded",
    /// and every run then fails with a message instead of guessing.
    void setProvider(const LightCpp::Plugin::TestFrameworkProvider* provider);
    [[nodiscard]] const LightCpp::Plugin::TestFrameworkProvider* provider() const
    {
        return provider_;
    }

    /// The binary to run, or the build directory for a driver like ctest.
    void setExecutable(const QString& path);
    [[nodiscard]] QString executable() const { return executable_; }

    /// The process' working directory. Empty means the executable's directory.
    void setWorkingDirectory(const QString& dir);
    [[nodiscard]] QString workingDirectory() const { return workingDirectory_; }

    /// How long a single discovery or run may take before it is killed.
    void setTimeoutMs(int ms);
    [[nodiscard]] int timeoutMs() const { return timeoutMs_; }

    /// The runner options the request carries: parallelism, per-case timeout,
    /// label selection and extra environment. They are set together because
    /// they arrive together from a CTest preset, and a half-applied preset is
    /// worse than none.
    void setRunOptions(int parallelJobs, int perTestTimeoutSec,
                       const QString& label, const QStringList& environment);
    [[nodiscard]] int parallelJobs() const { return parallelJobs_; }
    [[nodiscard]] int perTestTimeoutSec() const { return perTestTimeoutSec_; }
    [[nodiscard]] QString label() const { return label_; }
    [[nodiscard]] QStringList environment() const { return environment_; }

    /// The seed passed to a framework that randomises (Catch2 `--rng-seed`).
    /// 0 leaves the framework's own choice.
    void setRandomSeed(int seed);
    [[nodiscard]] int randomSeed() const { return randomSeed_; }

    [[nodiscard]] Mode mode() const { return mode_; }
    [[nodiscard]] bool isBusy() const { return mode_ != Mode::Idle; }

    /// The filter the last run used; empty means "everything". Rerun repeats
    /// it, so re-running one failing case is one click after the first time.
    [[nodiscard]] QString lastFilter() const { return lastFilter_; }

public slots:
    void discover();
    void runAll();
    /// `name` is the case name exactly as the adapter's discovery printed it.
    void runCase(const QString& name);
    /// Repeat the last run (or run everything when nothing has run yet).
    void rerun();
    /// Re-run only the cases that failed in the last run. One failure goes
    /// through runCase(); several need the adapter's own multi-case spelling,
    /// and an adapter that has none is reported rather than guessed at.
    void rerunFailed();
    /// The cases that failed (or errored) in the last run, in run order.
    [[nodiscard]] QStringList lastFailed() const { return lastFailed_; }
    /// Kill the child now. The finished() signal still arrives, with whatever
    /// output had been collected, marked as a timeout so the tree does not
    /// show a green run for a cancelled one.
    void stop();

signals:
    /// Every complete line of child output, as it arrives.
    void logLine(const QString& line);
    void discoveryStarted();
    void discovered(const QList<LightCpp::Plugin::TestCase>& cases);
    void runStarted(const QString& filter);
    /// `timedOut` is also true when the user stopped the run: both end a run
    /// without a verdict from the framework.
    void finished(const QList<LightCpp::Plugin::TestOutcome>& outcomes,
                  bool timedOut);
    void error(const QString& message);
    void modeChanged(LightCpp::App::TestController::Mode mode);

private:
    void runCommand(const LightCpp::Plugin::TestCommand& command, Mode mode,
                    const QString& filter);
    /// Give `request` a report path when the adapter can write one, and keep
    /// that path for onFinished(). A no-op for adapters without a structured
    /// format, which is why every call site can make it unconditionally.
    void prepareStructuredOutput(LightCpp::Plugin::TestRequest& request);
    /// Fold a report's outcomes over the text parse. The report knows the
    /// duration and the declared location; the text knows about rows the
    /// report never reached (a crash before the first case finished).
    [[nodiscard]] QList<LightCpp::Plugin::TestOutcome>
    mergeStructured(const QList<LightCpp::Plugin::TestOutcome>& structured,
                    const QList<LightCpp::Plugin::TestOutcome>& fromText) const;
    [[nodiscard]] LightCpp::Plugin::TestRequest
    makeRequest(const QString& filter) const;
    void onFinished();
    void onFailedToStart();
    void appendOutput(const QByteArray& chunk);
    void flushPartialLine();
    void setMode(Mode mode);
    void abortWithError(const QString& message);
    void teardown();

    const LightCpp::Plugin::TestFrameworkProvider* provider_ = nullptr;
    QProcess* process_ = nullptr;
    QTimer* timeout_ = nullptr;
    QString executable_;
    QString workingDirectory_;
    QString lastFilter_;
    /// The failures of the last run: what "Rerun Failed" replays. Cleared by a
    /// discovery, because a discovery produces no verdicts.
    QStringList lastFailed_;
    /// The report the current run was asked to write, and the directory that
    /// holds it. Both are per-run: a stale report from the previous run must
    /// never be read as this one's results.
    QString structuredPath_;
    std::unique_ptr<QTemporaryDir> structuredDir_;
    int timeoutMs_ = 120000;  // two minutes: a hung test, not a slow build
    int parallelJobs_ = 0;
    int perTestTimeoutSec_ = 0;
    QString label_;
    QStringList environment_;
    int randomSeed_ = 0;

    Mode mode_ = Mode::Idle;
    QString pendingFilter_;
    QString text_;         // everything the child printed, in order
    QString partialLine_;  // the tail of a line that has not ended yet
    qint64 totalBytes_ = 0;
    bool truncated_ = false;
    bool timedOut_ = false;
    bool stoppedByUser_ = false;
};

}  // namespace LightCpp::App
