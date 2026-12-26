#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageSupport.hpp"

class QTimer;

namespace LightCpp::App {

/// Runs clang-format over a buffer in the background.
///
/// The text is piped through stdin with `--assume-filename` naming the file it
/// belongs to. That single flag does two jobs: an unsaved buffer formats
/// correctly, and clang-format still discovers a `.clang-format` beside the
/// source. A project that ships one therefore gets its own style, which is the
/// behaviour anyone working in someone else's tree expects.
///
/// One run is in flight at a time and every request carries an id, so a slow
/// answer cannot overwrite a buffer the user has since changed.
class CodeFormatter : public QObject {
    Q_OBJECT
public:
    explicit CodeFormatter(QObject* parent = nullptr);
    ~CodeFormatter() override;

    // --- what to run, supplied by the formatter plugin ----------------------
    //
    // This class used to answer "what is clang-format's command line" itself.
    // That made the IDE know a specific tool, which meant `clang-core` could
    // promise formatting in its manifest while contributing nothing. The
    // provider now owns the command line; without one, formatting reports
    // "not available" instead of falling back to a built-in invocation.

    /// The formatter plugin (clang-core). Null disables formatting.
    void setCommandProvider(const LightCpp::Plugin::DocumentFormatter* provider);
    [[nodiscard]] const LightCpp::Plugin::DocumentFormatter*
    commandProvider() const
    {
        return provider_;
    }

    /// Settings-derived overrides: the kit's formatter path and the global
    /// fallback style. Passed to the provider on every request.
    void setFormatOptions(const LightCpp::Plugin::FormatOptions& options)
    {
        options_ = options;
    }
    [[nodiscard]] const LightCpp::Plugin::FormatOptions& formatOptions() const
    {
        return options_;
    }

    /// Whether the current provider has a working tool. False when no
    /// provider is set, which is the honest answer for an IDE that no longer
    /// ships a formatter of its own.
    [[nodiscard]] bool isAvailable() const;

    /// The executable this instance would run, for messages and diagnostics.
    [[nodiscard]] QString resolvedToolPath() const;

    /// Format `text`. The answer arrives as formatted() or failed(), carrying
    /// the returned id. A second call supersedes the first.
    int format(const QString& text, const QString& assumeFileName);
    /// Format only `range` (1-based inclusive line numbers) of `text`.
    int formatRange(const QString& text, const QString& assumeFileName,
                    const LightCpp::Plugin::FormatRange& range);
    /// Format before saving if the provider supports format-on-save.
    /// Returns 0 when skipped.
    int formatBeforeSave(const QString& text, const QString& assumeFileName);
    /// Discover project-local formatter config for `filePath`.
    [[nodiscard]] LightCpp::Plugin::FormatConfigInfo
    discoverConfig(const QString& filePath) const;

signals:
    /// `text` is the whole file as clang-format would write it.
    void formatted(int requestId, const QString& text);
    void failed(int requestId, const QString& message);
    void diagnosticsReported(
        int requestId,
        const QList<LightCpp::Plugin::FormatDiagnostic>& diagnostics);

private:
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void onError();

    /// Stop the run in progress and throw the process object away.
    ///
    /// Killing and disconnecting is not enough. format() only (re)connects
    /// when `process_` is null, so a process left alive but disconnected can
    /// never answer again: from then on every request runs, says nothing, and
    /// dies on the 15 s timeout with a message blaming clang-format. Dropping
    /// the object restores the invariant the next format() call relies on, and
    /// a deleted QProcess cannot deliver a stale signal from the abandoned run
    /// either. Sets inFlightId_ to 0 before the process goes.
    void discardProcess();

    QProcess* process_ = nullptr;
    QTimer* timeout_ = nullptr;
    /// The formatter plugin; borrowed, not owned (PluginManager owns it).
    const LightCpp::Plugin::DocumentFormatter* provider_ = nullptr;
    /// Settings-provided overrides, forwarded to the provider per request.
    LightCpp::Plugin::FormatOptions options_;
    /// Id of the run currently in progress, or 0 when the process is idle.
    int inFlightId_ = 0;
    QString inFlightFileName_;
    int nextId_ = 1;
};

}  // namespace LightCpp::App
