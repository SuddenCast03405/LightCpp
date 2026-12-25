// ProjectFileFilters — the Open Project dialog's filter string.
//
// The filter is assembled from the loaded backends' own filter text, so a
// backend that is not installed cannot leave a stale pattern behind. Keeping
// the assembly here (instead of inline in MainWindow) is what lets the test
// suite check that CMake is listed once, not twice.

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::App {

/// "Projects (CMakeLists.txt go.mod);;CMake (CMakeLists.txt);;Go module
/// (go.mod);;All files (*)". Duplicate backend filters are collapsed.
[[nodiscard]] QString projectFileDialogFilter(const QStringList& backendFilters);

/// The dialog text for a descriptor no backend claims. Names the file and
/// lists the formats that do work, so an unopenable project is not a dead
/// click.
[[nodiscard]] QString unrecognisedProjectMessage(
    const QString& fileName, const QStringList& backendFilters);

}  // namespace LightCpp::App
