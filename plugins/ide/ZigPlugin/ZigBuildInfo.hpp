// ZigBuildInfo — what build.zig declares, without compiling it.
//
// build.zig is Zig code, so a complete answer needs the compiler. The useful
// subset for an IDE is still textual: the `addExecutable`/`addLibrary`/
// `addTest` calls name the targets, `b.step("name", ...)` names the steps,
// and build.zig.zon lists the package dependencies and the minimum Zig
// version. That is what the project tree and the target picker show.
//
// The zls check compares the language server's major.minor with the compiler
// it would run against: zls tracks Zig closely and a mismatch is the usual
// cause of a server that starts and then silently does nothing.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Zig {

struct ZigTarget {
    QString name;
    QString kind;  ///< "executable" / "static-library" / "shared-library" / "test"
};

struct ZigDependency {
    QString name;
    QString url;
    QString hash;
};

struct ZigBuildInfo {
    QString root;
    QList<ZigTarget> targets;
    QStringList steps;
    QString packageName;
    QString version;
    QString minimumZigVersion;
    QList<ZigDependency> dependencies;

    [[nodiscard]] QStringList targetNames() const;
};

[[nodiscard]] ZigBuildInfo readZigBuildInfo(const QString& projectDir);

/// True when both versions have the same major.minor. Empty inputs are
/// treated as compatible (nothing to compare).
[[nodiscard]] bool zlsMatchesZig(const QString& zlsVersion,
                                 const QString& zigVersion);

}  // namespace LightCpp::Plugins::Zig
