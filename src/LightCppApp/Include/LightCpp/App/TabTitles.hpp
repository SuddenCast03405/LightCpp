// TabTitles — file names for editor tabs, disambiguated when they collide.
//
// A tab is labelled with the file's base name, which is what the user reads.
// Two open files called main.cpp (a project and a scratch copy, or two
// projects side by side) would otherwise be indistinguishable, so the label
// grows just enough leading path components to tell them apart.

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::App {

/// One label per path, in the same order. Empty paths get an empty label and
/// are left to the caller (untitled buffers keep their own title).
///
/// A path with a unique base name stays as that name. Paths that share a base
/// name gain the shortest parent-directory prefix that makes every label in
/// the set unique. When even the absolute paths are identical (the same file
/// opened twice) the labels are identical too.
[[nodiscard]] QStringList disambiguatedTabTitles(const QStringList& paths);

/// True when `path` names a file inside `directory` (not the directory
/// itself). Both sides are normalised first, so a Windows-style path with
/// backslashes is understood on every host, and the comparison ignores case
/// on Windows where the filesystem does.
[[nodiscard]] bool pathIsUnderDirectory(const QString& path,
                                        const QString& directory);

}  // namespace LightCpp::App
