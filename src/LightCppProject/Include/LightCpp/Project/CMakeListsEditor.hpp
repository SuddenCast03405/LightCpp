// CMakeListsEditor — keep a project's CMakeLists.txt in step with file
// operations made from the IDE's project tree.
//
// The project panel creates, renames and deletes files on disk. For a CMake
// project the source list in the root CMakeLists.txt is what makes a file
// part of the build, so an edit that never reaches that file silently drops
// the unit from the next configure. These helpers do the smallest text edit
// that keeps the list correct:
//
//   * add    — append the new source to the first add_executable/add_library
//              (or target_sources) call that already lists sources;
//   * remove — drop the token from every such call;
//   * rename — replace the token in every call (a renamed directory rewrites
//              every entry under it).
//
// Only source/header suffixes are touched: a README or a JSON file is not a
// compilation unit and is not added to a target.

#pragma once

#include <QString>

namespace LightCpp::Project {

/// True when `path` has a suffix CMake compiles or a C/C++ header suffix.
[[nodiscard]] bool isCMakeSourceFile(const QString& path);

/// Add `filePath` (absolute, under `projectDir`) to the root CMakeLists.txt.
/// Returns true when the file was written; false when nothing changed (not a
/// CMake project, already listed, not a source file, or no target call).
bool addCMakeSource(const QString& projectDir, const QString& filePath,
                    QString* error = nullptr);

/// Remove `path` (a file, or a directory and every entry under it) from the
/// root CMakeLists.txt. Returns true when the file was written.
bool removeCMakeSource(const QString& projectDir, const QString& path,
                       QString* error = nullptr);

/// Replace `oldPath` with `newPath` in the root CMakeLists.txt. A directory
/// rename rewrites every entry below that directory. When no existing entry
/// matches, the new file is added instead so a rename of an unlisted file
/// still ends up listed when it is a source.
bool renameCMakeSource(const QString& projectDir, const QString& oldPath,
                       const QString& newPath, QString* error = nullptr);

}  // namespace LightCpp::Project
