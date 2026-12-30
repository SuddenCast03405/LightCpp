// CompileDatabase — reading compile_commands.json, and finding it.
//
// clangd consumes a compilation database itself, but the standalone tools
// (clang-tidy, clang-format's `--style=file` search, a future clang-query)
// need the directory and, for clang-tidy, the exact flags of the file being
// checked. That is what this file provides:
//
//   * findCompilationDatabase(): walk up from a source or a build directory;
//   * parseCompileDatabase():   read the JSON into typed entries;
//   * argumentsFor():           the compiler arguments for one file, with the
//                               compiler driver removed (clang-tidy wants the
//                               flags, not the executable).
//
// The parser accepts both spellings the standard allows: `command` (a shell
// string) and `arguments` (an array). The string form is split with a small
// quote-aware splitter rather than QProcess::splitCommand, so the behaviour
// does not depend on the Qt version and is directly testable.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::ClangCore {

struct CompileCommand {
    QString directory;
    QString file;
    QStringList arguments;
    QString output;
};

/// Every entry in `jsonText`. Empty when the text is not a compilation
/// database; `error` explains why.
[[nodiscard]] QList<CompileCommand>
parseCompileDatabase(const QString& jsonText, QString* error = nullptr);

/// Walk up from `startPath` (file or directory) looking for
/// `compile_commands.json`. Returns the file, not the directory; empty when
/// none is found.
[[nodiscard]] QString findCompilationDatabase(const QString& startPath);

/// The directory of the nearest compilation database, or empty.
[[nodiscard]] QString compilationDatabaseDirectory(const QString& startPath);

/// The compiler arguments for `file`, with the driver removed. `file` may be
/// absolute or relative to the entry's directory. Empty when no entry
/// matches.
[[nodiscard]] QStringList argumentsFor(const QList<CompileCommand>& commands,
                                       const QString& file);

/// The entry whose file matches, or a default-constructed one.
[[nodiscard]] CompileCommand commandFor(const QList<CompileCommand>& commands,
                                        const QString& file);

/// Quote-aware split of a `command` string. Handles single and double quotes
/// and backslash escapes inside double quotes; backslash is not special
/// outside quotes, because Windows command lines use it as a path separator.
[[nodiscard]] QStringList splitCommandLine(const QString& command);

}  // namespace LightCpp::Plugin::ClangCore
