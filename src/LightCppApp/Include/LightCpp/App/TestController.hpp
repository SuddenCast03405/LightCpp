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

#include "LightCpp/Plugin/TestFramework.hpp"

class QProcess;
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
    int timeoutMs_ = 120000;  // two minutes: a hung test, not a slow build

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
