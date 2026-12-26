#include "LightCpp/App/CompileDatabaseWatch.hpp"

#include "LightCpp/App/CompileDatabase.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

namespace LightCpp::App::CompileDatabaseWatch {

namespace {

constexpr const char* kDatabaseName = "compile_commands.json";

}  // namespace

Stamp stampFor(const QString& rootPath)
{
    Stamp stamp;
    if (rootPath.isEmpty()) {
        return stamp;
    }
    stamp.directory = CompileDatabase::findProjectDirectory(rootPath);
    if (stamp.directory.isEmpty()) {
        return stamp;
    }
    const QFileInfo info(
        QDir(stamp.directory).filePath(QLatin1String(kDatabaseName)));
    if (info.exists()) {
        // The mtime alone is coarse (a configure within the same second as
        // the previous one could go unnoticed), so the size joins it: a
        // rewritten database almost never has the same length. Both are
        // cheap — no hashing of a file that can be several megabytes.
        stamp.stampMs = info.lastModified().toMSecsSinceEpoch() * 1000
                        + (info.size() & 0xFFF);
    }
    return stamp;
}

bool databaseChanged(const Stamp& before, const Stamp& after)
{
    if (before.directory != after.directory) {
        return true;
    }
    return before.stampMs != after.stampMs;
}

QSet<QString> documentsOutsideProject(const QSet<QString>& opened,
                                      const QString& rootPath)
{
    QSet<QString> outside;
    if (rootPath.isEmpty()) {
        // No project: every open document is outside any project, so a
        // language server running for a previous one has to let them go.
        return opened;
    }
    const QString root =
        QDir(rootPath).absolutePath();
    const QString prefix = root.endsWith(QLatin1Char('/')) ? root
                                                           : root + QLatin1Char('/');
    for (const QString& path : opened) {
        if (path.isEmpty()) {
            continue;
        }
        const QString absolute = QDir(path).absolutePath();
        if (absolute == root || absolute.startsWith(prefix)) {
            continue;
        }
        outside.insert(path);
    }
    return outside;
}

}  // namespace LightCpp::App::CompileDatabaseWatch
