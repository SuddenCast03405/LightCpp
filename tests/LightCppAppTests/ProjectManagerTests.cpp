// ProjectManagerTests — the sidebar's project view and the file filter behind
// it. Widgets only (the suite has a QApplication); no CMake or compiler runs.

#include "LightCpp/App/ProjectManager.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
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
