#include "LightCpp/App/TabTitles.hpp"

#include <QDir>
#include <QHash>

namespace LightCpp::App {

namespace {

/// The path's components, independent of whether the file exists. QDir's
/// cdUp() would silently stop at a directory that is not on disk, which is
/// exactly the case for a tab whose file was deleted.
QStringList componentsOf(const QString& path)
{
    // Normalize backslashes first: on Linux QDir::cleanPath keeps them as
    // literal characters, so a Windows-style path from a project file or a
    // session would produce one unsplittable component and two tabs with the
    // same name would never disambiguate.
    QString normalized = path;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    return QDir::cleanPath(normalized).split(QLatin1Char('/'), Qt::SkipEmptyParts);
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
        const QString clean = QDir::cleanPath(path);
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
        const QString clean = QDir::cleanPath(paths.at(i));
        titles[i] = titleAtDepth(clean, depth.value(clean));
    }
    return titles;
}

}  // namespace LightCpp::App
