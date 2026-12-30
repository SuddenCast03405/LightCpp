#include "CppSourceSwitch.hpp"

#include <QDir>
#include <QFileInfo>
#include <QPair>

namespace LightCpp::Plugin::CppBase::SourceSwitch {

namespace {

const QStringList kHeaderExtensions = {
    QStringLiteral("h"),   QStringLiteral("hh"),  QStringLiteral("hpp"),
    QStringLiteral("hxx"), QStringLiteral("h++"), QStringLiteral("inl"),
    QStringLiteral("ipp"), QStringLiteral("tpp"),
};

const QStringList kSourceExtensions = {
    QStringLiteral("c"),   QStringLiteral("cc"),  QStringLiteral("cpp"),
    QStringLiteral("cxx"), QStringLiteral("c++"),
};

/// The directories a counterpart may live in, relative to `root`. The order
/// is the search order.
QStringList counterpartDirectories(const QString& root)
{
    return {root,
            QDir(root).filePath(QStringLiteral("src")),
            QDir(root).filePath(QStringLiteral("include")),
            QDir(root).filePath(QStringLiteral("source")),
            QDir(root).filePath(QStringLiteral("headers"))};
}

/// Walk up from `file` looking for the project root. A directory counts as
/// the root when it holds one of the conventional source directories or a
/// build descriptor; three levels is enough for the usual layouts and keeps
/// the search from reaching a filesystem-wide include/ by accident.
QString guessRoot(const QString& file)
{
    QDir dir = QFileInfo(file).absoluteDir();
    for (int level = 0; level < 4; ++level) {
        for (const QString& marker :
             {QStringLiteral("src"), QStringLiteral("include"),
              QStringLiteral("CMakeLists.txt"), QStringLiteral("Makefile"),
              QStringLiteral("meson.build")}) {
            if (QFileInfo::exists(dir.filePath(marker))) {
                return dir.absolutePath();
            }
        }
        if (!dir.cdUp()) {
            break;
        }
    }
    return QFileInfo(file).absoluteDir().absolutePath();
}

}  // namespace

QStringList headerExtensions()
{
    return kHeaderExtensions;
}

QStringList sourceExtensions()
{
    return kSourceExtensions;
}

bool isHeaderPath(const QString& path)
{
    return kHeaderExtensions.contains(QFileInfo(path).suffix().toLower());
}

bool isSourcePath(const QString& path)
{
    return kSourceExtensions.contains(QFileInfo(path).suffix().toLower());
}

QStringList candidatePaths(const QString& path)
{
    QStringList candidates;
    const QFileInfo info(path);
    if (!info.exists() && info.suffix().isEmpty()) {
        return candidates;
    }
    const bool header = isHeaderPath(path);
    const bool source = isSourcePath(path);
    if (!header && !source) {
        return candidates;
    }
    const QStringList targets = header ? kSourceExtensions : kHeaderExtensions;
    const QString stem = info.completeBaseName();
    if (stem.isEmpty()) {
        return candidates;
    }

    const QString sameDir = info.absolutePath();
    for (const QString& extension : targets) {
        candidates.append(QDir(sameDir).filePath(stem + QLatin1Char('.')
                                                 + extension));
    }

    // Sibling src/ and include/ directories. The same-directory candidates
    // stay first, so a project that keeps .h and .cpp together never pays
    // for the walk.
    const QString root = guessRoot(path);
    if (root != sameDir) {
        for (const QString& directory : counterpartDirectories(root)) {
            for (const QString& extension : targets) {
                candidates.append(QDir(directory).filePath(
                    stem + QLatin1Char('.') + extension));
            }
        }
    }

    // Mirrored path: include/a/b.hpp -> src/a/b.cpp. `info.path()` relative
    // to the include directory is the part that mirrors.
    const QString absolute = info.absoluteFilePath();
    const QString includeDir = QDir(root).filePath(QStringLiteral("include"));
    const QString srcDir = QDir(root).filePath(QStringLiteral("src"));
    for (const auto& pair : {qMakePair(includeDir, srcDir),
                             qMakePair(srcDir, includeDir)}) {
        if (!absolute.startsWith(pair.first + QLatin1Char('/'))) {
            continue;
        }
        const QString relative =
            QDir(pair.first).relativeFilePath(info.absolutePath());
        const QString mirroredDir = relative == QLatin1String(".")
                                        ? pair.second
                                        : QDir(pair.second).filePath(relative);
        for (const QString& extension : targets) {
            candidates.append(QDir(mirroredDir).filePath(
                stem + QLatin1Char('.') + extension));
        }
    }

    candidates.removeDuplicates();
    return candidates;
}

QStringList existingCounterparts(const QString& path)
{
    QStringList found;
    for (const QString& candidate : candidatePaths(path)) {
        if (QFileInfo(candidate).isFile()) {
            found.append(QFileInfo(candidate).absoluteFilePath());
        }
    }
    found.removeDuplicates();
    return found;
}

QString preferredCounterpart(const QString& path)
{
    const QStringList existing = existingCounterparts(path);
    return existing.isEmpty() ? QString() : existing.first();
}

}  // namespace LightCpp::Plugin::CppBase::SourceSwitch
