// CMakeCache — the entries CMake wrote into CMakeCache.txt.
//
// The cache is a flat text file with three kinds of line: a `//` comment, a
// blank line, and `NAME:TYPE=VALUE`. CMake records "advanced" as a comment
// above the entry (`//ADVANCED property for variable: NAME`), not as a field,
// so an editor that wants to hide advanced entries has to carry that comment
// forward. This parser does, and keeps the original type so writing a value
// back does not turn a BOOL into a STRING.

#pragma once

#include <QList>
#include <QString>

namespace LightCpp::Plugin::CMake {

struct CacheEntry {
    QString name;
    QString type;  ///< BOOL / PATH / FILEPATH / STRING / INTERNAL / ...
    QString value;
    QString doc;
    bool advanced = false;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
};

[[nodiscard]] QList<CacheEntry> readCMakeCache(const QString& path);

/// Replace the value of `name` in `text`, keeping its type and comment.
/// Returns `text` unchanged when the entry does not exist.
[[nodiscard]] QString writeCacheVariable(const QString& text, const QString& name,
                                         const QString& value);

/// The entries a cache editor shows by default: no INTERNAL values, no
/// advanced ones.
[[nodiscard]] QList<CacheEntry> editableCacheEntries(const QList<CacheEntry>& entries);

}  // namespace LightCpp::Plugin::CMake
