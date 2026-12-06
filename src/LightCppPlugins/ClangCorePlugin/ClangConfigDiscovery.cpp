#include "ClangConfigDiscovery.hpp"

#include <QDir>
#include <QFileInfo>

namespace LightCpp::Plugin::ClangCore {

namespace {

QString findIn(const QDir& directory, const QString& fileName)
{
    const QFileInfo candidate(directory.filePath(fileName));
    if (candidate.exists() && candidate.isFile()) {
        return candidate.absoluteFilePath();
    }
    return {};
}

}  // namespace

bool ClangConfigFiles::any() const
{
    return !clangd.isEmpty() || !clangFormat.isEmpty() || !clangTidy.isEmpty();
}

bool ClangConfigFiles::hasFormat() const
{
    return !clangFormat.isEmpty();
}

bool ClangConfigFiles::hasTidy() const
{
    return !clangTidy.isEmpty();
}

ClangConfigFiles ClangConfigDiscovery::inDirectory(const QString& directory)
{
    ClangConfigFiles files;
    if (directory.isEmpty()) {
        return files;
    }
    const QDir dir(QFileInfo(directory).absoluteFilePath());
    files.clangd = findIn(dir, QStringLiteral(".clangd"));
    files.clangFormat = findIn(dir, QStringLiteral(".clang-format"));
    files.clangTidy = findIn(dir, QStringLiteral(".clang-tidy"));
    return files;
}

ClangConfigFiles ClangConfigDiscovery::discover(const QString& startPath)
{
    ClangConfigFiles files;
    if (startPath.isEmpty()) {
        return files;
    }

    QFileInfo info(startPath);
    if (!info.isAbsolute()) {
        // A relative path from the host means "relative to where the IDE is
        // running", which is what QFileInfo already assumes — make it
        // explicit so the walk upward starts from a real directory.
        info = QFileInfo(QDir::current().absoluteFilePath(startPath));
    }
    QDir directory(info.isDir() ? info.absoluteFilePath()
                                : info.absolutePath());
    if (!directory.exists()) {
        return files;
    }

    // Nearest wins and the first hit for each file is kept: a project may
    // override .clang-format locally while inheriting .clang-tidy from a
    // shared parent, and that mixed answer is the correct one.
    while (true) {
        if (files.clangd.isEmpty()) {
            files.clangd = findIn(directory, QStringLiteral(".clangd"));
        }
        if (files.clangFormat.isEmpty()) {
            files.clangFormat = findIn(directory, QStringLiteral(".clang-format"));
        }
        if (files.clangTidy.isEmpty()) {
            files.clangTidy = findIn(directory, QStringLiteral(".clang-tidy"));
        }
        if (!files.clangd.isEmpty() && !files.clangFormat.isEmpty()
            && !files.clangTidy.isEmpty()) {
            break;
        }
        const QString parentPath = QDir::cleanPath(directory.filePath(QStringLiteral("..")));
        const QDir parent(parentPath);
        if (!parent.exists() || parent.absolutePath() == directory.absolutePath()) {
            break;
        }
        directory = parent;
    }
    // Roots differ across platforms ("/" vs "C:/"); the loop above stops when
    // ..'ing no longer changes the path, which covers both.
    return files;
}

}  // namespace LightCpp::Plugin::ClangCore
