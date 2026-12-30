// CMakeExtras — the parts of CMake that are files, not command lines.
//
// The backend already answers "what do I run to configure and build". The
// remaining CMake knowledge is about the files CMake writes and reads:
//
//   * CMakePresets.json — configure / build / test presets, with inheritance;
//   * CMakeCache.txt    — typed key=value entries, editable in place;
//   * the File API      — codemodel-v2 replies that describe targets and
//                         their dependencies without parsing CMakeLists;
//   * CPack             — the package step, which is a build step like any
//                         other.
//
// Keeping them here means the host can offer a preset picker, a cache editor
// and a target tree without knowing any of these formats.

#pragma once

#include <QObject>  // Q_DECLARE_INTERFACE in ProjectBackend.hpp
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include "LightCpp/Plugin/ProjectBackend.hpp"

namespace LightCpp::Plugin::CMakeBackend {

struct CMakePreset {
    QString name;
    QString displayName;
    QString description;
    QString generator;
    QString binaryDir;
    QString configurePreset;
    QString configuration;
    QString inherits;
    bool hidden = false;
    QMap<QString, QString> cacheVariables;
    QMap<QString, QString> environment;
};

/// All presets of one kind ("configurePresets" / "buildPresets" /
/// "testPresets") from `<sourceDir>/CMakePresets.json`, with `inherits`
/// applied. Hidden presets are returned too: the host decides whether to show
/// them as a base for others.
[[nodiscard]] QVector<CMakePreset> readPresets(const QString& sourceDir,
                                               const QString& kind);

/// The preset named `name`, or an empty preset.
[[nodiscard]] CMakePreset findPreset(const QString& sourceDir,
                                     const QString& kind, const QString& name);

struct CMakeCacheEntry {
    QString key;
    QString type;  ///< BOOL / PATH / FILEPATH / STRING / INTERNAL / STATIC
    QString value;
    QString help;
    bool advanced = false;
};

/// Parse `CMakeCache.txt`. Comments and the trailing "//" help lines are kept
/// as the help of the entry that follows them.
[[nodiscard]] QVector<CMakeCacheEntry> readCache(const QString& buildTree);
[[nodiscard]] CMakeCacheEntry readCacheEntry(const QString& buildTree,
                                             const QString& key);

/// Replace one entry's value, preserving the rest of the file byte for byte
/// where possible. A missing key is appended.
[[nodiscard]] bool writeCacheValue(const QString& buildTree, const QString& key,
                                   const QString& value, QString* error = nullptr);

struct CMakeTargetInfo {
    QString name;
    QString type;  ///< EXECUTABLE / STATIC_LIBRARY / SHARED_LIBRARY / ...
    QString sourceDirectory;
    QStringList artifacts;
    QStringList dependencies;
};

/// Targets from the newest codemodel-v2 reply under
/// `<buildTree>/.cmake/api/v1/reply`. Empty when CMake has not written one.
[[nodiscard]] QVector<CMakeTargetInfo> readCodemodelTargets(
    const QString& buildTree);

/// The `cpack` step for a configured tree. `generator` is CPack's own
/// generator (ZIP, TGZ, DEB, NSIS, ...); empty means CPack's default.
[[nodiscard]] QList<BuildStep> packageStepsFor(const QString& buildTree,
                                               const QString& generator,
                                               const QString& packageDirectory,
                                               const QString& configuration);

}  // namespace LightCpp::Plugin::CMakeBackend
