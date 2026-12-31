// ProjectManagerTests — the sidebar's project view and the file filter behind
// it. Widgets only (the suite has a QApplication); no CMake or compiler runs.

#include "LightCpp/App/ProjectManager.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>

#include <gtest/gtest.h>

namespace {

bool writeFile(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(contents) == contents.size();
}

QStringList relativePaths(const QStringList& files, const QString& root)
{
    QStringList relative;
    for (const QString& file : files) {
        relative.append(QDir(root).relativeFilePath(file));
    }
    return relative;
}

}  // namespace

TEST(ProjectManagerTest, CollectsOnlyProjectFiles)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(root.mkpath(QStringLiteral("src")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("include")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("build")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("third_party")));
    ASSERT_TRUE(root.mkpath(QStringLiteral(".git")));

    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("CMakeLists.txt")),
                          QByteArrayLiteral("project(demo)\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("include/app.hpp")),
                          QByteArrayLiteral("#pragma once\n")));
    // None of these belong to the project's own sources.
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("notes.md")),
                          QByteArrayLiteral("notes\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("build/generated.cpp")),
                          QByteArrayLiteral("// generated\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("third_party/lib.cpp")),
                          QByteArrayLiteral("// vendored\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral(".git/config.cpp")),
                          QByteArrayLiteral("// hidden\n")));

    const QStringList files = ProjectManager::collectProjectFiles(temp.path());
    EXPECT_EQ(relativePaths(files, temp.path()),
              (QStringList{QStringLiteral("CMakeLists.txt"),
                           QStringLiteral("include/app.hpp"),
                           QStringLiteral("src/main.cpp")}));
}

TEST(ProjectManagerTest, CompileDatabaseEntriesAreIncluded)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(root.mkpath(QStringLiteral("src")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("build")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));
    // A unit CMake compiles but the suffix scan does not recognise.
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/module.ixx")),
                          QByteArrayLiteral("export module demo;\n")));
    const QString json = QStringLiteral(
        "[{\"directory\": \"%1\", \"file\": \"src/main.cpp\"},"
        " {\"directory\": \"%1\", \"file\": \"src/module.ixx\"}]")
                             .arg(temp.path());
    ASSERT_TRUE(writeFile(
        root.filePath(QStringLiteral("build/compile_commands.json")),
        json.toUtf8()));

    const QStringList files = ProjectManager::collectProjectFiles(temp.path());
    EXPECT_EQ(relativePaths(files, temp.path()),
              (QStringList{QStringLiteral("src/main.cpp"),
                           QStringLiteral("src/module.ixx")}));
}

TEST(ProjectManagerTest, EmptyStateOffersOpenProject)
{
    ProjectManager manager;
    EXPECT_FALSE(manager.hasProject());

    auto* button = manager.findChild<QPushButton*>(
        QStringLiteral("projectManagerOpenButton"));
    ASSERT_NE(button, nullptr);

    bool requested = false;
    QObject::connect(&manager, &ProjectManager::openProjectRequested,
                     [&requested] { requested = true; });
    button->click();
    EXPECT_TRUE(requested);
}

TEST(ProjectManagerTest, ShowsProjectFilesAndEmitsActivation)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(root.mkpath(QStringLiteral("src")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("include")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("CMakeLists.txt")),
                          QByteArrayLiteral("project(demo)\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("include/app.hpp")),
                          QByteArrayLiteral("#pragma once\n")));

    ProjectManager manager;
    const QStringList files = ProjectManager::collectProjectFiles(temp.path());
    manager.setProject(QStringLiteral("Demo"), temp.path(), files);

    ASSERT_TRUE(manager.hasProject());
    EXPECT_EQ(manager.projectName(), QStringLiteral("Demo"));
    EXPECT_EQ(manager.projectFiles().size(), files.size());

    auto* tree = manager.findChild<QTreeWidget*>(
        QStringLiteral("projectManagerTree"));
    ASSERT_NE(tree, nullptr);

    int fileItems = 0;
    QTreeWidgetItem* mainItem = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it) {
        const QString path = (*it)->data(0, Qt::UserRole).toString();
        if (path.isEmpty()) {
            continue;  // a directory row
        }
        ++fileItems;
        if (QFileInfo(path).fileName() == QStringLiteral("main.cpp")) {
            mainItem = *it;
        }
    }
    EXPECT_EQ(fileItems, files.size());
    ASSERT_NE(mainItem, nullptr);

    bool activated = false;
    QString activatedPath;
    QObject::connect(&manager, &ProjectManager::fileActivated,
                     [&](const QString& path) {
                         activated = true;
                         activatedPath = path;
                     });
    emit tree->itemActivated(mainItem, 0);
    EXPECT_TRUE(activated);
    EXPECT_EQ(QFileInfo(activatedPath).fileName(), QStringLiteral("main.cpp"));

    manager.clearProject();
    EXPECT_FALSE(manager.hasProject());
    EXPECT_TRUE(manager.projectFiles().isEmpty());
    EXPECT_EQ(tree->topLevelItemCount(), 0);
}

TEST(ProjectManagerTest, ShowsFileTypeInSecondColumn)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(root.mkpath(QStringLiteral("src")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("CMakeLists.txt")),
                          QByteArrayLiteral("project(demo)\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/app.hpp")),
                          QByteArrayLiteral("#pragma once\n")));

    ProjectManager manager;
    manager.setProject(QStringLiteral("Demo"), temp.path(),
                       ProjectManager::collectProjectFiles(temp.path()));
    auto* tree = manager.findChild<QTreeWidget*>(
        QStringLiteral("projectManagerTree"));
    ASSERT_NE(tree, nullptr);
    EXPECT_EQ(tree->columnCount(), 2);

    QString mainType;
    QString headerType;
    QString cmakeType;
    QString folderType;
    for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it) {
        const QString name = (*it)->text(0);
        if (name == QStringLiteral("main.cpp")) {
            mainType = (*it)->text(1);
        } else if (name == QStringLiteral("app.hpp")) {
            headerType = (*it)->text(1);
        } else if (name == QStringLiteral("CMakeLists.txt")) {
            cmakeType = (*it)->text(1);
        } else if (name == QStringLiteral("src")) {
            folderType = (*it)->text(1);
            // A directory row stores its project-relative path, never a
            // dangling "/src" that would make QFileInfo say "not a folder"
            // and blank the type column.
            EXPECT_FALSE((*it)->data(0, Qt::UserRole + 1).toString().isEmpty()
                         && (*it)->data(0, Qt::UserRole).toString().isEmpty());
        }
    }
    EXPECT_EQ(mainType, QStringLiteral("C++ Source"));
    EXPECT_EQ(headerType, QStringLiteral("C++ Header"));
    EXPECT_EQ(cmakeType, QStringLiteral("CMake"));
    EXPECT_EQ(folderType, QStringLiteral("Folder"));
    EXPECT_EQ(ProjectManager::fileTypeLabel(QStringLiteral("/x/foo.c")),
              QStringLiteral("C Source"));
    EXPECT_EQ(ProjectManager::fileTypeLabel(QStringLiteral("/x/foo.cmake")),
              QStringLiteral("CMake Script"));
    EXPECT_EQ(ProjectManager::fileTypeLabel(temp.path()),
              QStringLiteral("Folder"));
}

TEST(ProjectManagerTest, CollectsPluginPatternsAndDescriptors)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(root.mkpath(QStringLiteral("src")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("target/debug")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("__pycache__")));
    ASSERT_TRUE(root.mkpath(QStringLiteral("zig-out/bin")));

    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("pyproject.toml")),
                          QByteArrayLiteral("[project]\nname = \"demo\"\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("main.py")),
                          QByteArrayLiteral("print('hi')\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/app.go")),
                          QByteArrayLiteral("package main\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/main.rs")),
                          QByteArrayLiteral("fn main() {}\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("src/main.zig")),
                          QByteArrayLiteral("pub fn main() void {}\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("target/debug/gen.rs")),
                          QByteArrayLiteral("// skip\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("__pycache__/a.py")),
                          QByteArrayLiteral("# skip\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("zig-out/bin/x.zig")),
                          QByteArrayLiteral("// skip\n")));

    ProjectManager::ProjectFilePolicy policy;
    policy.filePatterns = {QStringLiteral("*.py"), QStringLiteral("*.go"),
                           QStringLiteral("*.rs"), QStringLiteral("*.zig")};
    policy.descriptorNames = {QStringLiteral("pyproject.toml")};
    policy.typeLabels.insert(QStringLiteral("pyproject.toml"),
                             QStringLiteral("Python Project"));
    policy.typeLabels.insert(QStringLiteral("go"), QStringLiteral("Go"));

    const QStringList files = ProjectManager::collectProjectFiles(temp.path(), policy);
    EXPECT_EQ(relativePaths(files, temp.path()),
              (QStringList{QStringLiteral("main.py"),
                           QStringLiteral("pyproject.toml"),
                           QStringLiteral("src/app.go"),
                           QStringLiteral("src/main.rs"),
                           QStringLiteral("src/main.zig")}));
    EXPECT_EQ(ProjectManager::fileTypeLabel(
                  root.filePath(QStringLiteral("pyproject.toml")), policy.typeLabels),
              QStringLiteral("Python Project"));
    EXPECT_EQ(ProjectManager::fileTypeLabel(
                  root.filePath(QStringLiteral("src/app.go")), policy.typeLabels),
              QStringLiteral("Go"));
}

TEST(ProjectManagerTest, CreateRenameDeleteDriveTheTreeAndEmitSignals)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));

    ProjectManager manager;
    manager.setProject(QStringLiteral("Demo"), temp.path(),
                       ProjectManager::collectProjectFiles(temp.path()));

    int created = 0;
    int renamed = 0;
    int deleted = 0;
    int changed = 0;
    QObject::connect(&manager, &ProjectManager::entryCreated, [&](const QString&) { ++created; });
    QObject::connect(&manager, &ProjectManager::entryRenamed, [&](const QString&, const QString&) { ++renamed; });
    QObject::connect(&manager, &ProjectManager::entryDeleted, [&](const QString&) { ++deleted; });
    QObject::connect(&manager, &ProjectManager::projectFilesChanged, [&] { ++changed; });

    QString path;
    QString error;
    ASSERT_TRUE(manager.createFileIn(temp.path(), QStringLiteral("util.cpp"), &path, &error))
        << error.toStdString();
    EXPECT_EQ(created, 1);
    EXPECT_TRUE(QFileInfo::exists(path));

    ASSERT_TRUE(manager.createFolderIn(temp.path(), QStringLiteral("include"), nullptr, &error))
        << error.toStdString();
    EXPECT_TRUE(QFileInfo(root.filePath(QStringLiteral("include"))).isDir());

    ASSERT_TRUE(manager.renameEntry(path, QStringLiteral("tools.cpp"), &path, &error))
        << error.toStdString();
    EXPECT_EQ(renamed, 1);
    EXPECT_TRUE(QFileInfo::exists(root.filePath(QStringLiteral("tools.cpp"))));

    error.clear();
    const bool removed = manager.deleteEntry(
        root.filePath(QStringLiteral("tools.cpp")), &error);
    if (removed) {
        EXPECT_EQ(deleted, 1);
        EXPECT_FALSE(QFileInfo::exists(root.filePath(QStringLiteral("tools.cpp"))));
    } else {
        // A machine without a trash refuses the delete instead of deleting;
        // the entry must then still be there.
        EXPECT_TRUE(QFileInfo::exists(root.filePath(QStringLiteral("tools.cpp"))));
    }
    EXPECT_GE(changed, 3);
}

TEST(ProjectManagerTest, CMakeProjectSourceChangesSyncCMakeLists)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(writeFile(
        root.filePath(QStringLiteral("CMakeLists.txt")),
        QByteArrayLiteral("cmake_minimum_required(VERSION 3.20)\n"
                          "project(demo CXX)\n"
                          "add_executable(demo\n"
                          "    main.cpp\n"
                          ")\n")));
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));

    ProjectManager manager;
    manager.setProject(QStringLiteral("Demo"), temp.path(),
                       ProjectManager::collectProjectFiles(temp.path()));

    // New source joins the first target's source list.
    QString path;
    QString error;
    ASSERT_TRUE(manager.createFileIn(temp.path(), QStringLiteral("util.cpp"),
                                     &path, &error))
        << error.toStdString();
    QString lists = QString::fromUtf8(
        [&] {
            QFile file(root.filePath(QStringLiteral("CMakeLists.txt")));
            (void)file.open(QIODevice::ReadOnly);
            return file.readAll();
        }());
    EXPECT_TRUE(lists.contains(QStringLiteral("util.cpp"))) << lists.toStdString();

    // A non-source file does not enter the target.
    ASSERT_TRUE(manager.createFileIn(temp.path(), QStringLiteral("notes.md"),
                                     &path, &error))
        << error.toStdString();
    lists = QString::fromUtf8(
        [&] {
            QFile file(root.filePath(QStringLiteral("CMakeLists.txt")));
            (void)file.open(QIODevice::ReadOnly);
            return file.readAll();
        }());
    EXPECT_FALSE(lists.contains(QStringLiteral("notes.md"))) << lists.toStdString();

    // Rename rewrites the entry.
    QString renamed;
    ASSERT_TRUE(manager.renameEntry(root.filePath(QStringLiteral("util.cpp")),
                                    QStringLiteral("tools.cpp"), &renamed, &error))
        << error.toStdString();
    lists = QString::fromUtf8(
        [&] {
            QFile file(root.filePath(QStringLiteral("CMakeLists.txt")));
            (void)file.open(QIODevice::ReadOnly);
            return file.readAll();
        }());
    EXPECT_TRUE(lists.contains(QStringLiteral("tools.cpp"))) << lists.toStdString();
    EXPECT_FALSE(lists.contains(QStringLiteral("util.cpp"))) << lists.toStdString();

    // Delete removes the entry. A headless machine without a trash refuses
    // the delete, in which case the entry correctly stays.
    error.clear();
    if (manager.deleteEntry(renamed, &error)) {
        lists = QString::fromUtf8(
            [&] {
                QFile file(root.filePath(QStringLiteral("CMakeLists.txt")));
                (void)file.open(QIODevice::ReadOnly);
                return file.readAll();
            }());
        EXPECT_FALSE(lists.contains(QStringLiteral("tools.cpp"))) << lists.toStdString();
        EXPECT_TRUE(lists.contains(QStringLiteral("main.cpp"))) << lists.toStdString();
    }
}

TEST(ProjectManagerTest, RefusesOverwriteThroughPublicApi)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    QDir root(temp.path());
    ASSERT_TRUE(writeFile(root.filePath(QStringLiteral("main.cpp")),
                          QByteArrayLiteral("int main() {}\n")));
    ProjectManager manager;
    manager.setProject(QStringLiteral("Demo"), temp.path(),
                       ProjectManager::collectProjectFiles(temp.path()));

    QString error;
    EXPECT_FALSE(manager.createFileIn(temp.path(), QStringLiteral("main.cpp"),
                                      nullptr, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_FALSE(manager.renameEntry(root.filePath(QStringLiteral("main.cpp")),
                                     QStringLiteral("."), nullptr, &error));
}

// Regression: the sidebar tree used to give Type a fixed wide column and
// squeeze Name to unreadable width. Type sizes to its contents, Name takes
// the rest, and the tree refuses to shrink below a readable minimum.
TEST(ProjectManagerTest, TreeSizesTypeToContentsAndKeepsNameReadable)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    ASSERT_TRUE(writeFile(QDir(temp.path()).filePath(QStringLiteral("CMakeLists.txt")),
                          QByteArrayLiteral("project(demo)\n")));

    ProjectManager manager;
    manager.setProject(QStringLiteral("Demo"), temp.path(),
                       ProjectManager::collectProjectFiles(temp.path()));
    auto* tree = manager.findChild<QTreeWidget*>(
        QStringLiteral("projectManagerTree"));
    ASSERT_NE(tree, nullptr);
    EXPECT_GE(tree->minimumWidth(), 200);
    EXPECT_EQ(tree->header()->sectionResizeMode(0), QHeaderView::Stretch);
    EXPECT_EQ(tree->header()->sectionResizeMode(1),
              QHeaderView::ResizeToContents);
}
