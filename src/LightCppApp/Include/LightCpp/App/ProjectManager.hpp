// ProjectManager — the sidebar page that represents the open project.
//
// Without a project it is an invitation: a short note and an Open Project
// button. With one it lists the files that actually belong to the project —
// the translation units CMake compiles, the project's own headers, and its
// CMake files — instead of the whole folder tree the Explorer shows. That is
// the difference between "what is on disk" and "what this project is made of".

#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QWidget>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;

/// Sidebar view of the open project.
class ProjectManager : public QWidget {
    Q_OBJECT
public:
    /// Plugin-supplied file patterns and labels used by the project collector
    /// and the tree's Type column so non-C/C++ projects display their sources.
    struct ProjectFilePolicy {
        QStringList filePatterns;           // e.g. "*.py", "*.go", "*.rs"
        QStringList descriptorNames;        // e.g. "pyproject.toml", "Cargo.toml"
        QHash<QString, QString> typeLabels; // lowercase filename or suffix -> label
    };

    explicit ProjectManager(QWidget* parent = nullptr);

    /// Show the project rooted at `rootDir`. `name` is the display name (a
    /// backend's project name, or the folder name). `files` are absolute.
    void setProject(const QString& name, const QString& rootDir,
                    const QStringList& files);
    /// Supply plugin-provided type labels shown in the tree's Type column.
    void setFileTypeLabels(const QHash<QString, QString>& labels);
    /// Go back to the "no project open" page.
    void clearProject();

    [[nodiscard]] bool hasProject() const noexcept { return hasProject_; }
    [[nodiscard]] QString projectName() const { return projectName_; }
    [[nodiscard]] QString rootDirectory() const { return rootDirectory_; }
    /// The project files currently listed, absolute and sorted.
    [[nodiscard]] QStringList projectFiles() const { return files_; }

    /// The files that belong to the project rooted at `rootDir`, absolute.
    ///
    /// A configured CMake project writes `compile_commands.json`, and the
    /// translation units listed there are the authoritative set. The project's
    /// own headers and CMake files are added because they belong to it without
    /// appearing in the database. Build trees, hidden directories and vendored
    /// third-party trees are skipped either way.
    [[nodiscard]] static QStringList collectProjectFiles(const QString& rootDir);
    /// Plugin-aware variant: collects built-in C/C++/CMake files plus every
    /// file matching `policy.filePatterns` or `policy.descriptorNames`.
    [[nodiscard]] static QStringList collectProjectFiles(
        const QString& rootDir, const ProjectFilePolicy& policy);

    /// Human-readable type of a project file, shown beside its name in the
    /// tree ("C++ Source", "C++ Header", "CMake", ...). An empty string for
    /// an unknown suffix.
    [[nodiscard]] static QString fileTypeLabel(const QString& path);
    /// Variant that checks plugin-supplied `extraLabels` (exact lowercase
    /// filename, then lowercase suffix) before built-in C/C++/CMake labels.
    [[nodiscard]] static QString fileTypeLabel(
        const QString& path, const QHash<QString, QString>& extraLabels);

    // File-management actions without the dialog (the context-menu commands
    // collect a name / confirmation and then call these; tests drive them
    // directly). Each returns false and fills `error` on failure.
    bool createFileIn(const QString& directory, const QString& name,
                      QString* resultPath = nullptr, QString* error = nullptr);
    bool createFolderIn(const QString& directory, const QString& name,
                        QString* resultPath = nullptr, QString* error = nullptr);
    bool renameEntry(const QString& path, const QString& newName,
                     QString* resultPath = nullptr, QString* error = nullptr);
    bool deleteEntry(const QString& path, QString* error = nullptr);

signals:
    /// The user pressed Open Project on the empty page.
    void openProjectRequested();
    /// A file in the tree was activated (double-click / Enter).
    void fileActivated(const QString& path);
    /// The project's file list changed because of an action in this panel
    /// (created / renamed / deleted). The host re-collects the project files
    /// and refreshes the view.
    void projectFilesChanged();

    /// A file or folder was created, renamed or deleted from the tree.
    /// Targets a folder for new entries; `oldPath` is the previous name on a
    /// rename.
    void entryCreated(const QString& path);
    void entryRenamed(const QString& oldPath, const QString& newPath);
    void entryDeleted(const QString& path);

private:
    void rebuildTree();
    QTreeWidgetItem* addFileItem(QTreeWidgetItem* parent, const QString& path);
    QTreeWidgetItem* addDirectoryItem(QTreeWidgetItem* parent,
                                      const QString& path);
    /// The folder a new entry is created in for the clicked item: the
    /// directory itself, or the parent of a file.
    [[nodiscard]] QString targetDirectory(const QTreeWidgetItem* item) const;
    void performNewFile(const QString& directory);
    void performNewFolder(const QString& directory);
    void performRename(const QString& path);
    void performDelete(const QString& path);

    QStackedWidget* stack_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QPushButton* openButton_ = nullptr;
    bool hasProject_ = false;
    QString projectName_;
    QString rootDirectory_;
    QStringList files_;
    QHash<QString, QString> typeLabels_;
    /// Path of a freshly created / renamed entry to highlight on the next
    /// rebuildTree().
    QString pendingSelection_;
};
