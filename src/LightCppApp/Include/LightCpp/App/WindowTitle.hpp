// WindowTitle — the one place that decides what the title bar says.
//
// The title names what is in front of the user, the project it belongs to,
// and the IDE:
//
//   <file> - <project> - LightC++ IDE   (a file of the open project)
//   <file> - LightC++ IDE              (a file outside any project)
//   LightC++ IDE                       (the start page: no file at all)
//
// A tab without a saved file — an Untitled buffer, the start page — is never
// a project file: the project name never appears for it, even when a project
// is open behind it. An Untitled buffer shows its tab title as the file
// part; the start page has no file part at all.
//
// Kept free of widgets so the rules are unit-testable without a MainWindow.

#pragma once

#include <QString>

namespace LightCpp::App::WindowTitle {

/// Compose the window title.
/// `fileName` is the active tab's file name (or the Untitled tab title);
/// empty for the start page. `projectName` is the open project's display
/// name (empty when no project is open). `isSavedFile` is false for a tab
/// without a path on disk (an Untitled buffer) — such a tab is never a
/// project file, so the project name never appears for it.
/// `belongsToProject` says whether the saved file sits inside that project.
/// `ideName` is the app suffix ("LightC++ IDE").
[[nodiscard]] QString compose(const QString& fileName,
                              const QString& projectName,
                              bool belongsToProject,
                              bool isSavedFile,
                              const QString& ideName = QStringLiteral("LightC++ IDE"));

/// True when `filePath` sits inside `projectRoot` (or is the root itself).
/// Both paths are compared after absolute-file/clean normalisation; an empty
/// path or root never matches.
[[nodiscard]] bool isInsideProject(const QString& filePath,
                                   const QString& projectRoot);

}  // namespace LightCpp::App::WindowTitle
