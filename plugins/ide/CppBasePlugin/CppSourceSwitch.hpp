// CppSourceSwitch — "open the header/source counterpart of this file".
//
// The operation is small but the lookup is not: a project can put headers in
// include/ and sources in src/, the stem can differ in case on Windows, and a
// header may have several candidate sources. The rules here are the ones a
// C/C++ developer expects, in priority order:
//
//   1. same directory, same stem, any known counterpart extension;
//   2. a sibling src/ or include/ directory under the same project root;
//   3. the mirrored path below those directories (include/a/b.hpp →
//      src/a/b.cpp).
//
// Only files that actually exist are returned. A candidate list that includes
// files the IDE would then fail to open is worse than no candidate at all,
// because it makes the command look broken instead of simply unavailable.

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::CppBase::SourceSwitch {

/// Extensions treated as C/C++ headers, without the dot.
[[nodiscard]] QStringList headerExtensions();

/// Extensions treated as C/C++ sources, without the dot.
[[nodiscard]] QStringList sourceExtensions();

[[nodiscard]] bool isHeaderPath(const QString& path);
[[nodiscard]] bool isSourcePath(const QString& path);

/// Every counterpart of `path` that exists on disk, most specific first.
/// Empty when the file is not C/C++ or no counterpart exists.
[[nodiscard]] QStringList existingCounterparts(const QString& path);

/// The single file the "switch header/source" command should open, or empty.
[[nodiscard]] QString preferredCounterpart(const QString& path);

/// The candidate paths that would be tried, whether or not they exist.
/// Split out so the search order is assertable without a filesystem.
[[nodiscard]] QStringList candidatePaths(const QString& path);

}  // namespace LightCpp::Plugin::CppBase::SourceSwitch
