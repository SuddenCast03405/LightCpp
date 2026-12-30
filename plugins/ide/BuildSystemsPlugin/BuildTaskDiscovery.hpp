// BuildTaskDiscovery — what a project can build, without running it.
//
// The declarative backend knows how to *invoke* each build system. What it
// could not do is tell the user what is inside one: the npm scripts, make
// targets, Meson/Bazel targets, Gradle tasks, Cargo binaries and Xcode
// schemes are all declared in files, so they can be listed by reading them.
//
// The second job here is the unified diagnostic parser: every build system
// prints errors in its own shape, and the IDE wants one list. The parser
// recognises the common shapes (GCC/Clang, MSVC, TypeScript, Go, Rust,
// Maven/Gradle, CMake) and leaves unrecognised lines alone.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/PluginTypes.hpp"

namespace LightCpp::Plugins::BuildSystems {

struct BuildTask {
    QString name;
    QString system;      ///< "npm" / "make" / "meson" / "bazel" / ...
    QString command;     ///< program to run
    QStringList arguments;
    QString workingDirectory;
    QString sourceFile;  ///< the file that declared the task
};

/// Every task declared in `directory` by any recognised build system.
[[nodiscard]] QList<BuildTask> discoverTasks(const QString& directory);

/// Package-manager program for a JavaScript project: pnpm/yarn/bun/npm,
/// chosen by lockfile presence (npm when none is found).
[[nodiscard]] QString javascriptPackageManager(const QString& directory);

/// Sub-project directories of a monorepo: npm/yarn `workspaces`,
/// `pnpm-workspace.yaml` globs, Cargo workspace members. Paths are absolute
/// and only existing directories are returned.
[[nodiscard]] QStringList workspacePackages(const QString& directory);

/// Unified diagnostics from mixed build output.
[[nodiscard]] QList<LightCpp::Plugin::PluginDiagnostic> parseBuildDiagnostics(
    const QString& text);

}  // namespace LightCpp::Plugins::BuildSystems
