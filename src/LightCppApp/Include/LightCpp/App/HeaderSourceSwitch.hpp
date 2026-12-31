// HeaderSourceSwitch — the counterpart candidates for Switch Header/Source.
//
// The action has to answer "where would the .cpp for this .hpp be?" for the
// layouts people actually use. Same-directory pairing is the cheap, common
// case; a CMake project that keeps public headers in include/ and sources in
// src/ is just as common, so the candidates include the paired roots with the
// same sub-path below them.

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::App {

/// True when `path` is a C/C++ header or source file this switch knows how
/// to pair (h/hh/hpp/hxx, c/cpp/cc/cxx/c++).
[[nodiscard]] bool isHeaderOrSourceFile(const QString& path);

/// Counterpart paths for `path`, most specific first: the same directory,
/// then every paired root (include/ inc/ headers/ <-> src/ source/ lib/
/// private/) found on the way up, keeping the relative sub-path below that
/// root. The list does not check which candidates exist; empty when the file
/// is not a C/C++ header or source.
[[nodiscard]] QStringList headerSourceCandidates(const QString& path);

/// First path of headerSourceCandidates() that exists as a file, or empty.
[[nodiscard]] QString findHeaderSourceCounterpart(const QString& path);

}  // namespace LightCpp::App
