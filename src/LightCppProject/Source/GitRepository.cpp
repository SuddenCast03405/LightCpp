#include "LightCpp/Project/GitRepository.hpp"

#include <QDir>
#include <QFileInfo>

namespace LightCpp::Project {

std::optional<QString> gitRepositoryRoot(const QString& directory)
{
    if (directory.trimmed().isEmpty()) {
        return std::nullopt;
    }

    const QFileInfo info(directory);
    if (!info.exists()) {
        return std::nullopt;
    }

    QDir dir(info.isDir() ? info.absoluteFilePath() : info.absolutePath());
    while (true) {
        // `.git` is a directory in a normal checkout and a file in a linked
        // worktree or a submodule; both mean this folder is a repository root.
        if (QFileInfo::exists(dir.filePath(QStringLiteral(".git")))) {
            return dir.absolutePath();
        }
        if (!dir.cdUp()) {
            break;
        }
    }
    return std::nullopt;
}

}  // namespace LightCpp::Project
