// ClangTidyRunner — the clang-tidy command line and its output grammar.
//
// clangd can run clang-tidy as part of its own parse, but that is a live
// service: it reports checks while typing and cannot apply a fix. The
// standalone tool is what "run the checks now and fix what is safe" needs,
// and it is a different contract from clang-format's:
//
//   * it wants a compilation database (`-p`) or the compiler flags;
//   * its diagnostics carry a check name in `[brackets]`;
//   * its fixes are printed as `fix-it:"file":{line:col-line:col}:"text"`
//     notes, not as a rewritten buffer.
//
// This file owns all three. The process stays with the host: the plugin only
// describes the command and parses the answer, which is the same split used
// for formatting and for language servers.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/PluginTypes.hpp"

namespace LightCpp::Plugin::ClangCore {

struct TidyOptions {
    /// Explicit executable from the settings; empty = PATH.
    QString toolPath;
    /// `--checks=` value, e.g. "bugprone-*,modernize-*". Empty = clang-tidy's
    /// default set (the project's .clang-tidy still wins).
    QString checks;
    /// `--header-filter=` value. Empty = clang-tidy's default (system headers
    /// are suppressed, project headers are not).
    QString headerFilter;
    /// Ask for `--fix` (or `--fix-errors` when applyErrors is set).
    bool fix = false;
    bool applyErrors = false;
    /// Use `-p <dir>` when a compilation database was found.
    bool useCompileDatabase = true;
};

struct TidyDiagnostic {
    QString file;
    int line = 0;    ///< 1-based, as clang-tidy prints it
    int column = 0;  ///< 1-based
    QString severity;  ///< "error" / "warning" / "note"
    QString message;
    QString check;   ///< "bugprone-use-after-move", empty for notes
};

struct TidyFixIt {
    QString file;
    int line = 1;
    int column = 1;
    int endLine = 1;
    int endColumn = 1;
    QString replacement;
};

struct TidyResult {
    QList<TidyDiagnostic> diagnostics;
    QList<TidyFixIt> fixIts;
    QStringList rawLines;
};

class ClangTidyRunner {
public:
    /// The executable a run would use: the settings override, else
    /// clang-tidy on PATH, else empty.
    [[nodiscard]] static QString resolveProgram(const QString& toolPath);

    [[nodiscard]] static bool isAvailable(const TidyOptions& options);

    /// The command for one file. `compileDatabaseDirectory` is the directory
    /// holding compile_commands.json, or empty when there is none.
    [[nodiscard]] static FormatCommand
    commandFor(const QString& filePath, const TidyOptions& options,
               const QString& compileDatabaseDirectory);

    /// Parse clang-tidy's stdout/stderr into diagnostics and fix-its. A line
    /// that is not a diagnostic is kept in rawLines for the log.
    [[nodiscard]] static TidyResult parse(const QString& output);

    /// Apply every fix-it that belongs to `filePath` to `text`. Fixes are
    /// applied back-to-front so earlier offsets stay valid; overlapping or
    /// out-of-range fixes are skipped rather than corrupting the buffer.
    [[nodiscard]] static QString applyFixIts(const QString& text,
                                             const QString& filePath,
                                             const QList<TidyFixIt>& fixIts);

    /// A named checks preset. Unknown names return the empty string, which
    /// means "let clang-tidy use its default".
    [[nodiscard]] static QString checksForProfile(const QString& profile);
};

}  // namespace LightCpp::Plugin::ClangCore
