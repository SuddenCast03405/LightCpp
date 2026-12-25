// CompileDatabaseWatch — detect that the project's compilation database
// appeared or changed, and remember which documents a language-server
// session has opened.
//
// G10: the IDE starts clangd before CMake has ever run, so clangd launches
// without `--compile-commands-dir` and every include looks unresolved. The
// build finishes, writes `build/Debug/compile_commands.json`, and nothing
// tells clangd. A server that was started against a database directory that
// has now changed has to be restarted; a session whose database was already
// right must not be restarted just because a build passed.
//
// G11: when the user switches project, the language server still has the old
// project's documents open. Those documents keep receiving diagnostics under
// the new project's compilation database. Close every document that no longer
// belongs to the active project before the server is restarted.

#pragma once

#include <QDateTime>
#include <QSet>
#include <QString>

namespace LightCpp::App::CompileDatabaseWatch {

/// A cheap fingerprint of the database a server was launched against.
/// `directory` is what the host would pass to `--compile-commands-dir`; `file`
/// is the `compile_commands.json` inside it. `stampMs` is the file's modified
/// time in milliseconds since the epoch, or 0 when the directory has no
/// file. An empty `directory` compares equal to every empty directory, so a
/// project still without a database does not look "changed" on every build.
struct Stamp {
    QString directory;
    qint64 stampMs = 0;
};

[[nodiscard]] Stamp stampFor(const QString& rootPath);

/// True when a server started with `before` no longer describes the project's
/// database at `after`. A database appearing where there was none, moving
/// to a different directory, or being rewritten by a new configure all count.
[[nodiscard]] bool databaseChanged(const Stamp& before, const Stamp& after);

/// The subset of `opened` that is no longer part of the `rootPath` project.
/// Paths are compared as absolute paths so `build/../src/a.cpp` and
/// `src/a.cpp` agree. A path exactly equal to the root is kept — it is the
/// project tree's own anchor, not a stale document — and a path outside the
/// root is exactly what has to go.
[[nodiscard]] QSet<QString> documentsOutsideProject(const QSet<QString>& opened,
                                                    const QString& rootPath);

}  // namespace LightCpp::App::CompileDatabaseWatch
