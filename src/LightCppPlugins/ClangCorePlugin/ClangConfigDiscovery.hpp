// ClangConfigDiscovery — finds the clang configuration files a project owns.
//
// lightcpp.1.md asks the clang-core plugin to scan the project root and its
// parents for .clang-format and .clang-tidy when a project opens, and to apply
// whatever it finds without the user configuring anything.
//
// clangd already walks up from the source file on its own, so the point of
// doing it here is not to duplicate that work but to *know the answer*:
//
//   * a project that owns a .clang-format gets file style, and the fallback
//     preset (LLVM/Google/...) must not be passed — it would only be dead
//     weight on the command line;
//   * the discovery result is reported to the host, so "why is my formatting
//     wrong" has an answer in the language-server log instead of a guess;
//   * tests can assert the lookup without starting a server.
//
// The walk stops at the filesystem root and at the first directory that
// contains the file, nearest wins — the same precedence clang itself uses.

#pragma once

#include <QString>

namespace LightCpp::Plugin::ClangCore {

/// The configuration files that govern one source file.
struct ClangConfigFiles {
    /// Nearest .clangd, or empty.
    QString clangd;
    /// Nearest .clang-format, or empty.
    QString clangFormat;
    /// Nearest .clang-tidy, or empty.
    QString clangTidy;

    [[nodiscard]] bool any() const;
    [[nodiscard]] bool hasFormat() const;
    [[nodiscard]] bool hasTidy() const;
};

class ClangConfigDiscovery {
public:
    /// Walk from `startPath` — a file or a directory — upwards to the
    /// filesystem root. A file path starts the walk in its own directory.
    /// Relative input is resolved against the process's working directory.
    [[nodiscard]] static ClangConfigFiles discover(const QString& startPath);

    /// Look in exactly one directory, no walking. Split out so a caller that
    /// already knows the directory (the project root, a test) does not pay
    /// for a pointless walk.
    [[nodiscard]] static ClangConfigFiles inDirectory(const QString& directory);
};

}  // namespace LightCpp::Plugin::ClangCore
