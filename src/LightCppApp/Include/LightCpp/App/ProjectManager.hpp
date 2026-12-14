// ProjectManager — the sidebar page that represents the open project.
//
// Without a project it is an invitation: a short note and an Open Project
// button. With one it lists the files that actually belong to the project —
// the translation units CMake compiles, the project's own headers, and its
// CMake files — instead of the whole folder tree the Explorer shows. That is
// the difference between "what is on disk" and "what this project is made of".

#pragma once

#include <QString>
#include <QStringList>
#include <QWidget>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTreeWidget;

/// Sidebar view of the open project.
class ProjectManager : public QWidget {
    Q_OBJECT
public:
    explicit ProjectManager(QWidget* parent = nullptr);

    /// Show the project rooted at `rootDir`. `name` is the display name (a
    /// backend's project name, or the folder name). `files` are absolute.
    void setProject(const QString& name, const QString& rootDir,
                    const QStringList& files);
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

signals:
    /// The user pressed Open Project on the empty page.
    void openProjectRequested();
    /// A file in the tree was activated (double-click / Enter).
    void fileActivated(const QString& path);

private:
    void rebuildTree();

    QStackedWidget* stack_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QPushButton* openButton_ = nullptr;
    bool hasProject_ = false;
    QString projectName_;
    QString rootDirectory_;
    QStringList files_;
};
