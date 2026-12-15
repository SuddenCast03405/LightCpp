#pragma once

#include <QFileSystemModel>
#include <QTreeView>
#include <QWidget>
#include <QString>

class QLabel;
class QPoint;

/// File-explorer panel: a filtered QTreeView backed by QFileSystemModel.
///
/// Deliberately a plain QWidget (not a QDockWidget): the panel lives inside
/// the main window's splitter layout and can never be undocked into a
/// floating window of its own.
///
/// Emits fileActivated() when the user double-clicks a file. The context
/// menu offers New File, New Folder, Rename and Delete (to the trash) on the
/// folder or file under the cursor, plus batch formatting of a folder.
class FileExplorer : public QWidget {
    Q_OBJECT
public:
    explicit FileExplorer(QWidget* parent = nullptr);

    void setRootPath(const QString& path);
    [[nodiscard]] QString rootPath() const noexcept { return rootPath_; }
    [[nodiscard]] QTreeView* treeView() const noexcept { return tree_; }

    // File-management actions without the dialog: the context-menu commands
    // collect a name / a confirmation and then call these, and tests drive
    // them directly. Each returns an empty error on success and appends the
    // path that was created / renamed to `resultPath` when non-null.

    /// Create an empty file `name` in `directory`.
    bool createFileIn(const QString& directory, const QString& name,
                      QString* resultPath = nullptr, QString* error = nullptr);
    /// Create the folder `name` in `directory`.
    bool createFolderIn(const QString& directory, const QString& name,
                        QString* resultPath = nullptr, QString* error = nullptr);
    /// Rename `path` to `newName` in its own folder.
    bool renameEntry(const QString& path, const QString& newName,
                     QString* resultPath = nullptr, QString* error = nullptr);
    /// Move `path` to the operating system's trash.
    bool deleteEntry(const QString& path, QString* error = nullptr);

signals:
    void fileActivated(const QString& path);
    /// The user asked to format every C/C++ file under `path` (a folder
    /// picked from the context menu).
    void formatFolderRequested(const QString& path);
    /// A file or folder was created or deleted from the panel (`path` is
    /// the entry's path).
    void filesystemChanged(const QString& path);
    /// An entry was renamed: `oldPath` no longer exists, `newPath` does.
    void entryRenamed(const QString& oldPath, const QString& newPath);

private:
    QFileSystemModel* model_;
    QTreeView* tree_;
    QLabel* header_;
    QString rootPath_;

    /// Create an empty file / a folder in `directory`, then select it.
    void performNewFile(const QString& directory);
    void performNewFolder(const QString& directory);
    void performRename(const QString& path);
    void performDelete(const QString& path);
    /// Reveal and announce a freshly created/renamed entry.
    void selectPath(const QString& path);

private slots:
    void onDoubleClicked(const QModelIndex& index);
    /// Right-click menu: rename / delete / new entries on whatever the click
    /// landed on (the folder, a file's parent, or the Explorer root), plus
    /// "Format This Folder".
    void onContextMenu(const QPoint& pos);
};
