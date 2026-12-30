// CclsIndexConfig — ccls' index policy and the state it reports.
//
// ccls is configured through one `--init=<json>` argument, and everything the
// IDE wants to say about indexing has to fit in it:
//
//   * where compile_commands.json is (ccls does not walk a CMake build tree
//     the way clangd does),
//   * where the index cache goes,
//   * how many threads the indexer may use,
//   * whether diagnostics update while typing.
//
// This file builds that JSON and, on the other side, turns ccls'
// `$ccls/progress` notification into the text a status bar can show. Keeping
// both halves together matters: the numbers the user sees in the status bar
// are the numbers this file told ccls to use.
//
// The host still owns the process and the LSP connection. The plugin cannot
// send `$ccls/reload` itself; what it can do is make the launch configuration
// correct and make the status parseable for the host.

#pragma once

#include <QJsonObject>
#include <QString>

#include "LightCpp/Plugin/LanguageServer.hpp"

namespace LightCpp::Plugin::Ccls {

struct CclsIndexSettings {
    /// Explicit cache directory. Empty = ccls' default (.ccls-cache).
    QString cacheDirectory;
    /// Indexer threads. 0 = let ccls decide.
    int threads = 0;
    /// Update diagnostics while typing. ccls' default is true.
    bool diagnosticsOnChange = true;
    /// Track dependencies between files. On by default: needed for
    /// "find references" to stay correct after an edit.
    bool trackDependency = true;
};

/// The nearest compile_commands.json, looking in `root` and the conventional
/// build directories below it. Empty when there is none.
[[nodiscard]] QString findCompilationDatabase(const QString& root);

/// The `--init` payload. `settings` are the plugin's own settings (short
/// keys: cacheDirectory, threads, diagnosticsOnChange, trackDependency);
/// `hardwareThreads` is only used to clamp an absurd value.
[[nodiscard]] QJsonObject initObject(const LanguageServerContext& context,
                                     const CclsIndexSettings& settings,
                                     int hardwareThreads);

/// The same object as the single command-line argument ccls expects.
[[nodiscard]] QString initArgument(const LanguageServerContext& context,
                                   const CclsIndexSettings& settings,
                                   int hardwareThreads);

struct IndexProgress {
    bool valid = false;
    QString title;
    QString message;
    int percentage = -1;  ///< 0..100, -1 when ccls did not say
    bool done = false;
};

/// Parse a `$ccls/progress` params object.
[[nodiscard]] IndexProgress parseIndexProgress(const QJsonObject& params);

/// A one-line status string. Empty when there is nothing to show.
[[nodiscard]] QString statusText(const IndexProgress& progress);

/// "ccls 0.2023 / indexing with 8 threads / cache: …". Used by the status
/// action and by the launch notes, so both say the same thing.
[[nodiscard]] QString backendDescription(const QString& program,
                                         const CclsIndexSettings& settings,
                                         const QString& databaseDirectory);

}  // namespace LightCpp::Plugin::Ccls
