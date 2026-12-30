// LldbSupport — lldb-dap, symbol files and the launch configurations.
//
// The dialect drives lldb's own command interpreter. lldb-dap speaks DAP
// instead, and an IDE needs the same information in both worlds: which
// adapter binary to run, where the debug symbols for a stripped executable
// live, and what a launch/attach request looks like as JSON.
//
// Symbol discovery is filesystem-only: macOS keeps them in a .dSYM bundle
// next to the image, Linux distributions put them under /usr/lib/debug or a
// `<binary>.debug` file. A missing symbol file is not an error — the image
// may carry its own symbols — so the caller gets the candidates it can show
// and pick from.

#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::Lldb {

/// `lldb-dap` (new name) or `lldb-vscode` (old name), empty when absent.
[[nodiscard]] QString findLldbDap();

struct LldbLaunchRequest {
    QString program;
    QStringList arguments;
    QString workingDirectory;
    QStringList sourceMap;      ///< ["/build=/src", ...]
    QStringList initCommands;   ///< run before the target starts
    bool stopOnEntry = false;
    /// Empty for a local launch; "host:port" for a remote stub.
    QString remoteHostPort;
    /// Process id for attach; 0 means "launch, do not attach".
    int attachPid = 0;
};

/// The `arguments` object of a DAP launch/attach request.
[[nodiscard]] QJsonObject toDapArguments(const LldbLaunchRequest& request);

/// Symbol-file candidates for `binary`, most specific first.
[[nodiscard]] QStringList symbolFilesFor(const QString& binary);

/// Commands that load a Python pretty-printer script before the run.
[[nodiscard]] QStringList pythonFormatterCommands(const QString& scriptPath);

}  // namespace LightCpp::Plugin::Lldb
