#include "LightCpp/App/TabTitles.hpp"

#include <QDir>
#include <QHash>

namespace LightCpp::App {

namespace {

/// Comparison form of a path: forward slashes, no redundant components, and
/// the same representation regardless of how the path was spelled. On Linux
/// QDir::cleanPath keeps backslashes as literal characters, so a Windows-style
/// path from a project file or a session would otherwise stay one
/// unsplittable component.
QString canonicalPath(const QString& path)
{
    QString normalized = path;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    return QDir::cleanPath(normalized);
}

/// The path's components, independent of whether the file exists. QDir's
/// cdUp() would silently stop at a directory that is not on disk, which is
/// exactly the case for a tab whose file was deleted.
QStringList componentsOf(const QString& path)
{
    return canonicalPath(path).split(QLatin1Char('/'), Qt::SkipEmptyParts);
}

/// "b/main.cpp" at depth 2, "a/b/main.cpp" at depth 3, and so on. Depth 1 is
/// the base name; a path shorter than `depth` yields everything it has.
QString titleAtDepth(const QString& path, int depth)
{
    const QStringList parts = componentsOf(path);
    if (parts.isEmpty()) {
        return path;
    }
    const int take = qMin(depth, static_cast<int>(parts.size()));
    return parts.mid(parts.size() - take).join(QLatin1Char('/'));
}

}  // namespace

QStringList disambiguatedTabTitles(const QStringList& paths)
{
    QStringList titles(paths.size());
    QHash<QString, int> depth;
    QStringList distinct;
    for (const QString& path : paths) {
        if (path.isEmpty()) {
            continue;
        }
        const QString clean = canonicalPath(path);
        if (!depth.contains(clean)) {
            depth.insert(clean, 1);
            distinct.append(clean);
        }
    }

    // Grow only the colliding labels. Repeating the pass matters because
    // lengthening one label can free a name for another (and because a
    // directory can itself repeat further up the tree).
    bool changed = true;
    while (changed) {
        changed = false;
        QHash<QString, QStringList> byTitle;
        for (const QString& path : distinct) {
            byTitle[titleAtDepth(path, depth.value(path))].append(path);
        }
        for (auto it = byTitle.cbegin(); it != byTitle.cend(); ++it) {
            if (it.value().size() < 2) {
                continue;
            }
            for (const QString& path : it.value()) {
                if (depth.value(path) < componentsOf(path).size()) {
                    depth[path] = depth.value(path) + 1;
                    changed = true;
                }
            }
        }
    }

    for (qsizetype i = 0; i < paths.size(); ++i) {
        if (paths.at(i).isEmpty()) {
            continue;
        }
        const QString clean = canonicalPath(paths.at(i));
        titles[i] = titleAtDepth(clean, depth.value(clean));
    }
    return titles;
}

bool pathIsUnderDirectory(const QString& path, const QString& directory)
{
    if (path.isEmpty() || directory.isEmpty()) {
        return false;
    }
    const QString file = canonicalPath(path);
    const QString root = canonicalPath(directory);
    if (file.isEmpty() || root.isEmpty() || file == root) {
        return false;
    }
#ifdef Q_OS_WIN
    constexpr Qt::CaseSensitivity kCase = Qt::CaseInsensitive;
#else
    constexpr Qt::CaseSensitivity kCase = Qt::CaseSensitive;
#endif
    const QString prefix = root.endsWith(QLatin1Char('/'))
                               ? root
                               : root + QLatin1Char('/');
    return file.startsWith(prefix, kCase);
}

}  // namespace LightCpp::App
