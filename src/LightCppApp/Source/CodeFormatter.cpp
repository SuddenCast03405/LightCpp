#include "LightCpp/App/CodeFormatter.hpp"

#include "LightCpp/App/ToolchainPaths.hpp"

#include <QTimer>

namespace LightCpp::App {
namespace {

/// Formatting a normal file takes milliseconds. This exists only so a
/// pathological input cannot leave a request pending for the rest of the
/// session.
constexpr int kFormatTimeoutMs = 15000;

}  // namespace

bool CodeFormatter::isAvailable() const
{
    return provider_ != nullptr && provider_->isAvailable(options_);
}

QString CodeFormatter::resolvedToolPath() const
{
    if (provider_ == nullptr) {
        return {};
    }
    // The buffer command is the one Format Document uses; its program is what
    // the user sees named in the "could not start" message.
    return provider_->commandForBuffer(QString(), options_).program;
}

void CodeFormatter::setCommandProvider(
    const LightCpp::Plugin::DocumentFormatter* provider)
{
    provider_ = provider;
}

CodeFormatter::CodeFormatter(QObject* parent)
    : QObject(parent)
{
}

CodeFormatter::~CodeFormatter()
{
    discardProcess();
}

void CodeFormatter::discardProcess()
{
    inFlightId_ = 0;
    if (process_ == nullptr) {
        return;
    }
    process_->disconnect(this);
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    // Deleted rather than kept: a fresh QProcess is what lets the next
    // request reconnect, and it cannot report anything about the run we just
    // abandoned. Safe here because nothing in this path runs from inside the
    // process's own signal emission.
    delete process_;
    process_ = nullptr;
}

LightCpp::Plugin::FormatConfigInfo
CodeFormatter::discoverConfig(const QString& filePath) const
{
    if (provider_ == nullptr) {
        return {};
    }
    return provider_->discoverConfig(filePath);
}

int CodeFormatter::formatBeforeSave(const QString& text,
                                    const QString& assumeFileName)
{
    if (provider_ == nullptr || !provider_->supportsFormatOnSave()) {
        return 0;
    }
    return format(text, assumeFileName);
}

int CodeFormatter::format(const QString& text, const QString& assumeFileName)
{
    return formatRange(text, assumeFileName, LightCpp::Plugin::FormatRange{0, 0});
}

int CodeFormatter::formatRange(const QString& text,
                               const QString& assumeFileName,
                               const LightCpp::Plugin::FormatRange& range)
{
    const int id = nextId_++;

    // Supersede whatever is running: its answer describes text that no longer
    // exists, and delivering it would undo the newer request.
    if (process_ != nullptr && process_->state() != QProcess::NotRunning) {
        discardProcess();
    }

    if (provider_ == nullptr) {
        // No formatter plugin loaded. Queued for the same reason as the
        // missing-tool case below: the caller must get its id first.
        QMetaObject::invokeMethod(
            this,
            [this, id] {
                emit failed(id, tr("No formatter plugin is loaded."));
            },
            Qt::QueuedConnection);
        return id;
    }
    const LightCpp::Plugin::FormatCommand command =
        range.isValid()
            ? provider_->commandForRange(assumeFileName, range, options_)
            : provider_->commandForBuffer(assumeFileName, options_);
    if (command.program.isEmpty()) {
        QMetaObject::invokeMethod(
            this,
            [this, id] {
                emit failed(id, tr("The formatter executable was not found."));
            },
            Qt::QueuedConnection);
        return id;
    }

    // Reconnects after every supersede and timeout: discardProcess() deletes
    // the object rather than leaving a disconnected one behind, so this is a
    // normal path, not a one-off construction.
    if (process_ == nullptr) {
        process_ = new QProcess(this);
        process_->setProcessChannelMode(QProcess::SeparateChannels);
        connect(process_,
                QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, &CodeFormatter::onFinished);
        // A signature with no parameters: QProcess hands over the error code,
        // and there is nothing this class can do with it that errorString()
        // does not say better.
        connect(process_, &QProcess::errorOccurred, this, &CodeFormatter::onError);
    }
    if (timeout_ == nullptr) {
        timeout_ = new QTimer(this);
        timeout_->setSingleShot(true);
        connect(timeout_, &QTimer::timeout, this, [this] {
            if (inFlightId_ == 0 || process_ == nullptr) {
                return;
            }
            const int id = inFlightId_;
            // Drop the process, not just its connections, or the next request
            // would run against a silent one and fail the same way again.
            discardProcess();
            emit failed(id, tr("The formatter did not finish within %1 seconds.")
                                .arg(kFormatTimeoutMs / 1000));
        });
    }

    inFlightId_ = id;
    inFlightFileName_ = assumeFileName;
    process_->setProgram(command.program);
    process_->setArguments(command.arguments);
    process_->start();
    // Waited for on purpose: writing to stdin only works once the channel
    // exists, and a start that fails here has a clearer message than the one
    // errorOccurred would produce later.
    if (!process_->waitForStarted(5000)) {
        inFlightId_ = 0;
        emit failed(id,
                    tr("The formatter could not be started (%1).")
                        .arg(command.program));
        return id;
    }
    process_->write(text.toUtf8());
    process_->closeWriteChannel();
    timeout_->start(kFormatTimeoutMs);
    return id;
}

void CodeFormatter::onFinished(int exitCode, QProcess::ExitStatus status)
{
    const int id = inFlightId_;
    inFlightId_ = 0;
    if (timeout_ != nullptr) {
        timeout_->stop();
    }
    if (id == 0 || process_ == nullptr) {
        return;  // a superseded run
    }

    const QByteArray stdoutBytes = process_->readAllStandardOutput();
    const QByteArray stderrBytes = process_->readAllStandardError();
    const QString stderrText = QString::fromUtf8(stderrBytes).trimmed();
    if (provider_ != nullptr && !stderrText.isEmpty()) {
        const auto diagnostics =
            provider_->parseDiagnostics(inFlightFileName_, stderrText);
        if (!diagnostics.isEmpty()) {
            emit diagnosticsReported(id, diagnostics);
        }
    }
    if (status != QProcess::NormalExit || exitCode != 0) {
        const QString detail = QString::fromUtf8(stderrBytes).trimmed();
        emit failed(id, detail.isEmpty()
                            ? tr("The formatter exited with code %1.").arg(exitCode)
                            : detail);
        return;
    }
    emit formatted(id, QString::fromUtf8(stdoutBytes));
}

void CodeFormatter::onError()
{
    if (inFlightId_ == 0) {
        return;  // a superseded run continues to report against itself
    }
    const int id = inFlightId_;
    inFlightId_ = 0;
    if (timeout_ != nullptr) {
        timeout_->stop();
    }
    emit failed(id, tr("The formatter failed: %1")
                        .arg(process_ != nullptr ? process_->errorString()
                                                : QStringLiteral("unknown error")));
}

}  // namespace LightCpp::App
