// CdbSupport — symbol paths, dump files and the MSVC environment.
//
// cdb resolves frames through a symbol path: local .pdb directories plus,
// usually, Microsoft's public symbol server. Dumps are opened with `-z` and
// inspected with `!analyze -v`; the same binary that produced the dump is
// needed for named frames.
//
// This module answers the questions the plugin needs before it starts cdb:
// which symbol paths to pass, which .pdb files sit next to the image, what a
// dump-analysis command line looks like, and where vcvars is so the process
// inherits the MSVC include/lib environment.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::Cdb {

struct SymbolConfig {
    QStringList localPaths;
    QString symbolServer =
        QStringLiteral("srv*%1*https://msdl.microsoft.com/download/symbols");
    QString cacheDirectory;
    bool useMicrosoftServer = true;
};

/// `_NT_SYMBOL_PATH` split into entries, plus the image's own directory.
[[nodiscard]] SymbolConfig symbolConfigFor(const QString& binary);

/// `.pdb` files that sit next to `binary` (or in its parent directory).
[[nodiscard]] QStringList pdbFilesFor(const QString& binary);

/// cdb commands that install the symbol path and reload modules.
[[nodiscard]] QStringList symbolCommands(const SymbolConfig& config);

/// The command line for post-mortem analysis of a `.dmp`.
[[nodiscard]] QStringList dumpAnalysisCommand(const QString& dumpPath,
                                              const QString& binary = {});

/// vcvars64.bat / vcvarsall.bat found through the environment or the usual
/// Visual Studio roots. Empty on machines without MSVC.
[[nodiscard]] QString findVcvars();

}  // namespace LightCpp::Plugin::Cdb
