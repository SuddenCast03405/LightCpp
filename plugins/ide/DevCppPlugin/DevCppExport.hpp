// DevCppExport — turn a parsed .dev project into CMakeLists.txt.
//
// The .dev format is a dead end on non-Windows: Dev-C++ ships a MinGW IDE and
// the project file assumes its compiler layout. Reading it still works
// everywhere (DevCppProject is pure Qt), so the useful migration path is a
// one-way export to CMake, which the IDE can then open as a native project.
//
// The generated file is deliberately plain: sources, include directories,
// defines, link directories and libraries, with Dev-C++'s raw flags passed
// through as COMPILE_OPTIONS / LINK_OPTIONS. Anything CMake cannot express
// (per-unit Compile= toggles) is dropped, and the caller gets a warning list
// so the loss is visible rather than silent.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Project/DevCppProject.hpp"

namespace LightCpp::Plugins::DevCpp {

struct CMakeExportResult {
    QString text;
    QStringList warnings;
};

[[nodiscard]] CMakeExportResult devCppToCMake(
    const LightCpp::Project::DevCppProject& project);

/// Write `<projectDir>/CMakeLists.txt`. Refuses to overwrite an existing file
/// unless `overwrite` is set.
[[nodiscard]] bool writeDevCppCMakeLists(
    const LightCpp::Project::DevCppProject& project, bool overwrite,
    QString* error);

}  // namespace LightCpp::Plugins::DevCpp
