#include "LightCpp/App/HeaderSourceSwitch.hpp"

#include <QDir>
#include <QFileInfo>

namespace LightCpp::App {

namespace {

const QStringList& headerExtensions()
{
    static const QStringList exts = {QStringLiteral("h"), QStringLiteral("hh"),
                                     QStringLiteral("hpp"),
                                     QStringLiteral("hxx")};
    return exts;
}

const QStringList& sourceExtensions()
{
    static const QStringList exts = {
        QStringLiteral("cpp"), QStringLiteral("cc"), QStringLiteral("cxx"),
        QStringLiteral("c++"), QStringLiteral("c")};
    return exts;
}

/// The roots a header may live in, paired with the roots its source is
/// expected in. Only the conventional spellings: guessing more (a project
/// directory called "code/") would make the order arbitrary.
QStringList counterpartRoots(const QString& rootName)
{
    const QString lower = rootName.toLower();
    if (lower == QLatin1String("include") || lower == QLatin1String("inc")
        || lower == QLatin1String("headers")) {
        return {QStringLiteral("src"), QStringLiteral("source"),
                QStringLiteral("lib"), QStringLiteral("private")};
    }
    if (lower == QLatin1String("src") || lower == QLatin1String("source")
        || lower == QLatin1String("lib") || lower == QLatin1String("private")) {
        return {QStringLiteral("include"), QStringLiteral("inc"),
                QStringLiteral("headers")};
    }
    return {};
}

}  // namespace

bool isHeaderOrSourceFile(const QString& path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return !ext.isEmpty()
           && (headerExtensions().contains(ext) || sourceExtensions().contains(ext));
}

QStringList headerSourceCandidates(const QString& path)
{
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo info(path);
    const QString ext = info.suffix().toLower();
    QStringList targets;
    if (headerExtensions().contains(ext)) {
        targets = sourceExtensions();
    } else if (ext == QLatin1String("c")) {
        // A C source pairs with a C header first, then C++ ones it may be
        // included from (a .c compiled as C++ in some projects).
        targets = {QStringLiteral("h"), QStringLiteral("hh"),
                   QStringLiteral("hpp"), QStringLiteral("hxx"),
                   QStringLiteral("cpp"), QStringLiteral("cc"),
                   QStringLiteral("cxx"), QStringLiteral("c++")};
    } else if (sourceExtensions().contains(ext)) {
        targets = headerExtensions();
    } else {
        return {};
    }

    QStringList out;
    const QString base = info.completeBaseName();
    const auto appendIn = [&out, &base, &targets](const QString& folder) {
        if (folder.isEmpty()) {
            return;
        }
        const QDir dir(folder);
        for (const QString& target : targets) {
            const QString candidate = dir.filePath(base + u'.' + target);
            if (!out.contains(candidate)) {
                out.append(candidate);
            }
        }
    };

    const QDir fileDir = info.absoluteDir();
    appendIn(fileDir.absolutePath());  // same directory: the common layout

    // include/ <-> src/ (and friends). `tail` is the sub-path from the
    // current ancestor down to the file's directory, so include/net/http.hpp
    // looks for src/net/http.cpp before src/http.cpp.
    QString current = fileDir.absolutePath();
    QString tail;
    for (;;) {
        const QDir dir(current);
        const QString name = dir.dirName();
        const QStringList roots = counterpartRoots(name);
        if (!roots.isEmpty()) {
            QDir parent = dir;
            if (parent.cdUp()) {
                for (const QString& root : roots) {
                    const QString folder =
                        tail.isEmpty()
                            ? parent.filePath(root)
                            : parent.filePath(root + QLatin1Char('/') + tail);
                    appendIn(folder);
                }
            }
        }
        QDir up = dir;
        if (!up.cdUp() || up.absolutePath() == dir.absolutePath()) {
            break;  // reached the filesystem root
        }
        if (name.isEmpty()) {
            break;  // a drive root ("C:") has no name to move past
        }
        tail = tail.isEmpty() ? name : name + QLatin1Char('/') + tail;
        current = up.absolutePath();
    }
    return out;
}

QString findHeaderSourceCounterpart(const QString& path)
{
    for (const QString& candidate : headerSourceCandidates(path)) {
        if (QFileInfo(candidate).isFile()) {
            return candidate;
        }
    }
    return {};
}

}  // namespace LightCpp::App
