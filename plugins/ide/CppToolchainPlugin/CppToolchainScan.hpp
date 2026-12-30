// CppToolchainScan — find the compilers that are actually installed.
//
// `ToolchainLocator::hostBin()` answers "which compiler is first on PATH",
// which is the right answer for a default kit and the wrong answer for a
// machine with several: MinGW next to MSYS2, LLVM 17 next to LLVM 19, a
// cross `aarch64-linux-gnu-g++` next to the host `g++`. This module walks the
// directories those installations live in, asks each compiler what it is, and
// reports what it found — including the ones that are broken, because "found
// but unusable" is exactly what a health check should say.
//
// Everything is read-only: no compiler is asked to compile anything, and the
// only commands run are `--version`, `--dumpmachine`, `--print-sysroot`,
// `-print-file-name` and `-print-prog-name`, all with a short timeout.

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace LightCpp::Plugins::CppToolchain {

struct DiscoveredToolchain {
    QString id;
    QString name;
    QString binDir;
    QString compilerPath;
    QString family;  ///< "gcc" / "llvm" / "msvc" / "unknown"
    QString version;
    QString targetTriple;
    bool usable = false;
    QStringList problems;
};

struct HealthReport {
    bool ok = false;
    QStringList problems;
    QStringList notes;
};

/// Directories worth scanning on this platform, including MSYS2/LLVM
/// versioned trees and the PATH itself.
[[nodiscard]] QStringList defaultSearchRoots();

/// Scan `roots` (and their immediate subdirectories) for C++ compilers.
/// Results are deduplicated by canonical compiler path and sorted by name.
[[nodiscard]] QVector<DiscoveredToolchain>
scanRoots(const QStringList& roots, int maxEntries = 64);

/// Ask one compiler who it is. Never throws; a compiler that cannot be run
/// comes back with `usable == false` and a problem saying why.
[[nodiscard]] DiscoveredToolchain inspectCompiler(const QString& compilerPath);

/// sysroot / standard-library / linker checks for a compiler that already
/// answered `--version`.
[[nodiscard]] HealthReport checkHealth(const DiscoveredToolchain& toolchain);

/// The compile flags for a named sanitizer preset. Unknown names return
/// empty, which means "no sanitizer".
[[nodiscard]] QStringList sanitizerFlags(const QString& sanitizer);

/// The `-std=` flag for a language and standard name. Returns empty for
/// unknown names rather than passing a flag the compiler would reject.
[[nodiscard]] QString standardFlag(const QString& language,
                                   const QString& standard);

}  // namespace LightCpp::Plugins::CppToolchain
