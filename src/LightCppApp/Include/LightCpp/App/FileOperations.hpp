// FileOperations — filesystem operations behind the Explorer and Project pages.
//
// Creating, renaming and deleting entries is shared between the Explorer
// (which shows a folder on disk) and the Project page (which shows the
// project's own files), so the rules live here once:
//
//   * a name is a single path component — no separators, no "." / "..", no
//     characters Windows refuses in a file name, and not a Windows device
//     name (CON, NUL, COM1, ...);
//   * a new entry never overwrites an existing one (the UI offers "replace",
//     which deletes the old entry to the trash first, like an editor does);
//   * deletion goes to the operating system's trash (QFile::moveToTrash); when
//     the platform has no trash (or the trash refuses the move) the caller is
//     told instead of the file being unlinked behind the user's back.

#pragma once

#include <QString>

namespace LightCpp::App::FileOperations {

/// Why an operation refused a name. `Ok` means the name is acceptable.
enum class NameCheck { Ok, Empty, InvalidCharacter, ReservedName, Separator };

/// True when `name` can be used as one file or folder name on this platform.
[[nodiscard]] NameCheck checkName(const QString& name);
/// Human-readable reason for a failed checkName(), empty for Ok.
[[nodiscard]] QString describeNameCheck(NameCheck check);

/// `directory/name`, refusing a name that contains a separator or traversal.
[[nodiscard]] bool joinChildPath(const QString& directory, const QString& name,
                                 QString* path, QString* error = nullptr);

/// Create an empty file. Fails when the name is not acceptable, the parent
/// directory does not exist, or the file already exists.
bool createFile(const QString& directory, const QString& name,
                QString* path, QString* error);

/// Create a directory (one level; the parent must exist).
bool createDirectory(const QString& directory, const QString& name,
                     QString* path, QString* error);

/// Rename `path` to `newName` inside its own parent directory. Fails when the
/// name is not acceptable or the target already exists.
bool rename(const QString& path, const QString& newName, QString* newPath,
            QString* error);

/// Move `path` (file or directory tree) to the operating system's trash.
/// Fails — without deleting anything — when the platform has no trash or the
/// move is refused.
bool moveToTrash(const QString& path, QString* error);

}  // namespace LightCpp::App::FileOperations
