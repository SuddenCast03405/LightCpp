// LanguageServer — the extension point through which a language plugin names
// the language server it wants, while the IDE keeps the protocol.
//
// The split is deliberate. JSON-RPC framing, the LSP handshake, document
// synchronisation, request bookkeeping and process lifetime are host
// capabilities: they are the same code for clangd, ccls and anything else,
// and a plugin that had to re-implement them would need a socket API far
// wider than this one. What is *not* the same, and therefore belongs to the
// plugin, is everything a server needs to be told: which executable to run,
// with which flags, how to point it at the project's compilation database,
// and what to put in `initializationOptions`.
//
// So a provider answers one question — "how would I launch my server for this
// project?" — and the host's LanguageServerClient runs it. Take `clang-core`
// away and the IDE has no C/C++ server to launch; take the host's client away
// and no plugin can talk LSP at all. Neither half is useful alone, which is
// exactly the coupling lightcpp.1.md §2 describes: the LSP layer is a plugin,
// the transport underneath it is infrastructure.

#pragma once

#include <QJsonObject>
#include <QObject>  // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// What the host knows about the launch, handed to the plugin as data.
///
/// The host fills this in; the plugin decides what any of it means. In
/// particular `toolchainArguments` is already in compiler order (-target,
/// -isystem, extra flags) and `projectDatabaseDirectory` is a directory that
/// actually contains a compile_commands.json — the plugin does not have to
/// rediscover either, and no field is a command line fragment.
struct LanguageServerContext {
    /// Project root. Also the server's working directory and rootUri.
    QString rootPath;
    /// The file whose editor triggered the launch, when there is one. Empty
    /// for a server started from the menu.
    QString filePath;
    /// The user's configured server executable, when the settings name one.
    /// Empty means "use whatever the plugin prefers".
    QString toolPath;
    /// Directory holding the project's compile_commands.json, or empty when
    /// the project does not export one.
    QString projectDatabaseDirectory;
    /// Flags describing the selected toolchain's headers, in compiler order.
    /// Empty when no kit is selected.
    QStringList toolchainArguments;
    /// A directory the host owns and the server may read from. Plugins that
    /// need to hand a server a file (clangd's compile_flags.txt) write it
    /// here — never into the user's source tree.
    QString scratchDirectory;
    /// This engine's section of the settings store, verbatim. Keys are the
    /// plugin's own business, e.g. {"fallbackStyle": "LLVM"}.
    QJsonObject settings;
};

/// The concrete way to start a server. Plain data: the host does the running.
struct LanguageServerLaunch {
    /// Stable engine id, e.g. "clangd" / "ccls". Used in logs and to match
    /// the user's engine preference; empty falls back to the program name.
    QString id;
    /// Executable to launch. Empty means the plugin could not find one.
    QString program;
    QStringList arguments;
    /// LSP languageId used for textDocument/didOpen, e.g. "cpp".
    QString languageId;
    /// Sent as `initializationOptions` in the initialize request. Empty means
    /// the key is omitted, which is what most servers expect.
    QJsonObject initializationOptions;
    /// Sent as `settings` in `workspace/didChangeConfiguration` (once after
    /// initialize and again whenever the launch changes). Servers that read
    /// their configuration over LSP rather than from the command line use it.
    QJsonObject settings;

    /// One line per decision the plugin made that the user might want to
    /// know about: "clang-format: /proj/.clang-format", "clang-tidy: off".
    /// The host writes these to the language-server log. Not protocol data —
    /// nothing here is sent to the server.
    QStringList notes;

    [[nodiscard]] bool isValid() const noexcept { return !program.isEmpty(); }
};

/// Supplies one language server for the files it claims.
///
/// Routing mirrors SyntaxHighlighterProvider: the host asks
/// languageServerFor(path) and gets the highest-priority provider whose
/// patterns match. Two C/C++ engines (clangd, ccls) therefore coexist with
/// the user's engine preference deciding between them, rather than one
/// replacing the other's plugin.
class LanguageServerProvider {
public:
    virtual ~LanguageServerProvider() = default;

    /// Stable engine id, e.g. "clangd". This is what the settings' engine
    /// choice names and what the log channel is filed under.
    [[nodiscard]] virtual QString id() const = 0;

    /// LSP languageId this server is for, e.g. "cpp".
    [[nodiscard]] virtual QString languageId() const = 0;

    /// Glob patterns this provider claims, e.g. {"*.cpp", "*.h"}.
    [[nodiscard]] virtual QStringList filePatterns() const = 0;

    /// Higher wins when several providers claim the same file. Equal ranks
    /// fall back to the engine preference, then to load order.
    [[nodiscard]] virtual int priority() const { return 0; }

    /// False when the server executable cannot be found. The host then
    /// reports "no <engine> available" instead of failing at process start,
    /// which is the difference between a disabled feature and a crash log.
    [[nodiscard]] virtual bool isAvailable() const = 0;

    /// How to launch the server for `context`. Only called when isAvailable()
    /// is true, but must be safe to call at any time.
    [[nodiscard]] virtual LanguageServerLaunch
    launch(const LanguageServerContext& context) const = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::LanguageServerProvider,
                    "org.lightcpp.LanguageServerProvider/1.0")
