#include "LightCpp/Project/CMakeProject.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QVector>

#include <algorithm>

namespace LightCpp::Project {
namespace {

const QString kCmakeLists = QStringLiteral("CMakeLists.txt");

/// CMake's own marker that a build tree has been configured.
const QString kCacheFile = QStringLiteral("CMakeCache.txt");

bool isExecutableArtifact(const QString& path)
{
#ifdef Q_OS_WIN
    // PE executables conventionally carry this suffix on Windows.
    return QFileInfo(path).fileName().endsWith(
        QStringLiteral(".exe"), Qt::CaseInsensitive);
#else
    // Unix executables are identified by their executable permission bits,
    // not by a filename suffix. Shared libraries often have the executable
    // bit too, so exclude their platform suffixes before accepting a file.
    const QFileInfo info(path);
    const QString name = info.fileName().toLower();
    if (name.endsWith(QStringLiteral(".dylib"))
        || name.endsWith(QStringLiteral(".so"))
        || name.contains(QStringLiteral(".so."))
        || name.endsWith(QStringLiteral(".a"))
        || name.endsWith(QStringLiteral(".o"))) {
        return false;
    }
    return info.isFile() && info.isExecutable();
#endif
}

bool isInsideCMakeFiles(const QString& path)
{
    // Compiler feature probes land here (cmTC_1a2b3c) and are never the
    // program the user asked for.
    return path.contains(QStringLiteral("/CMakeFiles/"), Qt::CaseInsensitive);
}

/// Strip `#` line comments and `#[[ ... ]]` bracket comments outside
/// double-quoted strings so commented-out `add_executable(...)` lines never
/// fool target detection.
QString stripCMakeComments(const QString& text)
{
    QString out;
    out.reserve(text.size());
    bool inQuote = false;
    bool escaped = false;
    bool inLineComment = false;
    int bracketLevel = -1;
    const qsizetype n = text.size();
    for (qsizetype i = 0; i < n; ++i) {
        const QChar ch = text.at(i);
        if (bracketLevel >= 0) {
            if (ch == QLatin1Char(']')) {
                qsizetype j = i + 1;
                int eq = 0;
                while (j < n && text.at(j) == QLatin1Char('=')) {
                    ++eq;
                    ++j;
                }
                if (eq == bracketLevel && j < n && text.at(j) == QLatin1Char(']')) {
                    i = j;
                    bracketLevel = -1;
                }
            }
            if (ch == QLatin1Char('\n')) {
                out.append(ch);
            }
            continue;
        }
        if (inLineComment) {
            if (ch == QLatin1Char('\n')) {
                inLineComment = false;
                out.append(ch);
            }
            continue;
        }
        if (escaped) {
            escaped = false;
            out.append(ch);
            continue;
        }
        if (ch == QLatin1Char('\\') && inQuote) {
            escaped = true;
            out.append(ch);
            continue;
        }
        if (ch == QLatin1Char('"')) {
            inQuote = !inQuote;
            out.append(ch);
            continue;
        }
        if (ch == QLatin1Char('#') && !inQuote) {
            if (i + 1 < n && text.at(i + 1) == QLatin1Char('[')) {
                qsizetype j = i + 2;
                int eq = 0;
                while (j < n && text.at(j) == QLatin1Char('=')) {
                    ++eq;
                    ++j;
                }
                if (j < n && text.at(j) == QLatin1Char('[')) {
                    bracketLevel = eq;
                    i = j;
                    continue;
                }
            }
            inLineComment = true;
            continue;
        }
        out.append(ch);
    }
    return out;
}

struct CMakeTargetScan {
    QStringList executableNames;
    bool sawExecutable = false;
    bool sawLibrary = false;
};

void scanCMakeListsRecursive(const QString& directory, int depth,
                             QSet<QString>* visited, CMakeTargetScan* result)
{
    constexpr int kMaxDepth = 8;
    if (depth > kMaxDepth || directory.isEmpty()) {
        return;
    }
    const QString canonical = QDir(directory).absolutePath();
    if (visited->contains(canonical)) {
        return;
    }
    visited->insert(canonical);

    const QString listsPath = QDir(canonical).filePath(kCmakeLists);
    QFile file(listsPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QString cleaned = stripCMakeComments(QString::fromUtf8(file.readAll()));
    file.close();

    static const QRegularExpression kExecCall(
        QStringLiteral("\\b(?:qt6?_)?add_executable\\s*\\(([^\\)]*)\\)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kWhitespace(QStringLiteral("\\s+"));
    auto execIt = kExecCall.globalMatch(cleaned);
    while (execIt.hasNext()) {
        const QStringList tokens = execIt.next().captured(1).trimmed().split(
            kWhitespace, Qt::SkipEmptyParts);
        if (tokens.isEmpty()) {
            continue;
        }
        // IMPORTED / ALIAS declarations do not produce a buildable executable
        // belonging to this project.
        bool nonBuildable = false;
        for (qsizetype idx = 1; idx < tokens.size(); ++idx) {
            if (tokens.at(idx) == QLatin1String("IMPORTED")
                || tokens.at(idx) == QLatin1String("ALIAS")) {
                nonBuildable = true;
                break;
            }
        }
        if (nonBuildable) {
            continue;
        }
        const QString target = tokens.first().trimmed();
        result->sawExecutable = true;
        if (!target.isEmpty() && !target.contains(QLatin1Char('$'))
            && !target.startsWith(QLatin1Char('"'))
            && !result->executableNames.contains(target)) {
            result->executableNames.append(target);
        }
    }

    static const QRegularExpression kLibCall(
        QStringLiteral("\\b(?:qt6?_)?add_library\\s*\\("),
        QRegularExpression::CaseInsensitiveOption);
    if (kLibCall.match(cleaned).hasMatch()) {
        result->sawLibrary = true;
    }

    static const QRegularExpression kSubdirCall(
        QStringLiteral("\\badd_subdirectory\\s*\\(\\s*\"?([^\\s\\)\"]+)\"?"),
        QRegularExpression::CaseInsensitiveOption);
    auto subIt = kSubdirCall.globalMatch(cleaned);
    while (subIt.hasNext()) {
        const QString sub = subIt.next().captured(1).trimmed();
        if (sub.isEmpty() || sub.contains(QLatin1Char('$'))) {
            continue;
        }
        const QString subDir = QDir(canonical).absoluteFilePath(sub);
        if (QFileInfo(subDir).isDir()) {
            scanCMakeListsRecursive(subDir, depth + 1, visited, result);
        }
    }
}

/// Inspect CMake File API target reply files if present.
/// Returns `true` when at least one `target-*.json` reply file was read.
bool readFileApiTargets(const QString& buildTree, QStringList* executables,
                        bool* sawAnyExecutable)
{
    if (buildTree.isEmpty()) {
        return false;
    }
    const QDir replyDir(QDir(buildTree).filePath(
        QStringLiteral(".cmake/api/v1/reply")));
    if (!replyDir.exists()) {
        return false;
    }
    const QStringList files = replyDir.entryList(
        {QStringLiteral("target-*.json")}, QDir::Files, QDir::Name);
    if (files.isEmpty()) {
        return false;
    }

    bool readAny = false;
    for (const QString& fileName : files) {
        QFile file(replyDir.filePath(fileName));
        if (!file.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        if (!doc.isObject()) {
            continue;
        }
        readAny = true;
        const QJsonObject obj = doc.object();
        if (obj.value(QStringLiteral("type")).toString()
            != QLatin1String("EXECUTABLE")) {
            continue;
        }
        if (sawAnyExecutable != nullptr) {
            *sawAnyExecutable = true;
        }
        if (executables == nullptr) {
            continue;
        }
        for (const QJsonValue& artifactVal :
             obj.value(QStringLiteral("artifacts")).toArray()) {
            const QString relPath =
                artifactVal.toObject().value(QStringLiteral("path")).toString();
            if (relPath.isEmpty()) {
                continue;
            }
            const QString absPath = QDir::cleanPath(
                QDir(buildTree).absoluteFilePath(relPath));
            if (QFileInfo(absPath).isFile() && !executables->contains(absPath)) {
                executables->append(absPath);
            }
        }
    }
    return readAny;
}

}  // namespace

std::optional<CMakeProject> findCMakeProject(const QString& startDir, int maxDepth)
{
    if (startDir.isEmpty()) {
        return std::nullopt;
    }
    QDir dir = QFileInfo(startDir).isDir()
                   ? QDir(startDir)
                   : QFileInfo(startDir).absoluteDir();
    if (!dir.exists()) {
        return std::nullopt;
    }

    for (int depth = 0; depth <= maxDepth; ++depth) {
        if (QFileInfo(dir.filePath(kCmakeLists)).isFile()) {
            return CMakeProject{dir.absolutePath()};
        }
        // A repository or a Dev-C++ project marks the top of the project far
        // more reliably than a depth count, so stop climbing there.
        if (QFileInfo(dir.filePath(QStringLiteral(".git"))).exists()) {
            return std::nullopt;
        }
        if (!dir.cdUp()) {
            break;  // hit the filesystem root
        }
    }
    return std::nullopt;
}

QString buildDirectory(const CMakeProject& project, BuildConfiguration config)
{
    return QDir(QDir(project.sourceDir).filePath(QStringLiteral("build")))
        .filePath(toString(config));
}

QStringList configureArguments(const CMakeProject& project, BuildConfiguration config,
                               const QString& generator, bool exportCompileCommands)
{
    // Forward slashes throughout: CMake takes them on every platform, and a
    // command line that reads the same everywhere is one less thing to get
    // wrong when it gets printed into the build log.
    QStringList args{QStringLiteral("-S"), project.sourceDir,
                     QStringLiteral("-B"),
                     buildDirectory(project, config)};
    if (!generator.isEmpty()) {
        // Ninja is single-config, so CMAKE_BUILD_TYPE actually selects the
        // flags; with a multi-config generator it is ignored and --config on
        // the build step takes over.
        args << QStringLiteral("-G") << generator;
    }
    args << QStringLiteral("-DCMAKE_BUILD_TYPE=%1").arg(toString(config));
    if (exportCompileCommands) {
        // Free to produce and the standard way to let external tooling (and
        // the user's own clangd setup) see the real command lines. It lands in
        // the build tree, never in the source tree.
        args << QStringLiteral("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON");
    }
    return args;
}

QStringList buildArguments(const CMakeProject& project, BuildConfiguration config)
{
    return {QStringLiteral("--build"),
            buildDirectory(project, config),
            QStringLiteral("--config"), toString(config)};
}

bool isConfigured(const CMakeProject& project, BuildConfiguration config)
{
    return QFileInfo(QDir(buildDirectory(project, config)).filePath(kCacheFile)).isFile();
}

QStringList builtExecutables(const QString& buildTree)
{
    QStringList found;
    if (buildTree.isEmpty() || !QFileInfo(buildTree).isDir()) {
        return found;
    }
    QDirIterator it(buildTree, QDir::Files | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (!isExecutableArtifact(path) || isInsideCMakeFiles(path)) {
            continue;
        }
        found.append(path);
    }
    std::sort(found.begin(), found.end(), [](const QString& a, const QString& b) {
        return QFileInfo(a).lastModified() > QFileInfo(b).lastModified();
    });
    return found;
}

QString newestExecutable(const QString& buildTree)
{
    const QStringList found = builtExecutables(buildTree);
    return found.isEmpty() ? QString() : found.first();
}

QString readCacheValue(const QString& buildTree, const QString& key)
{
    if (buildTree.isEmpty() || key.isEmpty()) {
        return {};
    }
    QFile cache(QDir(buildTree).filePath(kCacheFile));
    if (!cache.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray content = cache.readAll();
    const bool ok = (cache.error() == QFileDevice::NoError);
    cache.close();
    if (!ok) {
        return {};
    }
    const QByteArray prefix = key.toUtf8() + ':';
    for (const QByteArray& rawLine : content.split('\n')) {
        const QByteArray line = rawLine.trimmed();
        if (line.startsWith(prefix)) {
            const qsizetype equals = line.indexOf('=');
            if (equals > 0) {
                return QString::fromUtf8(line.mid(equals + 1).trimmed());
            }
        }
    }
    return {};
}

QStringList fileApiExecutables(const QString& buildTree)
{
    QStringList executables;
    readFileApiTargets(buildTree, &executables, nullptr);
    return executables;
}

QStringList declaredExecutableTargets(const QString& sourceDir)
{
    QSet<QString> visited;
    CMakeTargetScan scan;
    scanCMakeListsRecursive(sourceDir, 0, &visited, &scan);
    return scan.executableNames;
}

bool hasExecutableTarget(const QString& sourceDir, const QString& buildTree)
{
    bool sawApiExecutable = false;
    if (readFileApiTargets(buildTree, nullptr, &sawApiExecutable)) {
        return sawApiExecutable;
    }

    QSet<QString> visited;
    CMakeTargetScan scan;
    scanCMakeListsRecursive(sourceDir, 0, &visited, &scan);
    if (scan.sawExecutable) {
        return true;
    }
    if (scan.sawLibrary) {
        return false;
    }
    // Inconclusive CMakeLists (e.g. targets created inside custom macros):
    // trust any real executable artifact already present in the build tree.
    return !builtExecutables(buildTree).isEmpty();
}

QString preferredExecutable(const QString& buildTree)
{
    const QString projectName =
        readCacheValue(buildTree, QStringLiteral("CMAKE_PROJECT_NAME"));

    // 1. Prefer authoritative CMake File API EXECUTABLE targets so helper
    //    scripts, Qt build tools or unreferenced binaries are never selected.
    const QStringList apiExecutables = fileApiExecutables(buildTree);
    if (!apiExecutables.isEmpty()) {
        if (!projectName.isEmpty()) {
            for (const QString& path : apiExecutables) {
                if (QFileInfo(path).completeBaseName().compare(
                        projectName, Qt::CaseInsensitive) == 0) {
                    return path;
                }
            }
        }
        return apiExecutables.first();
    }

    const QStringList found = builtExecutables(buildTree);
    if (found.size() <= 1) {
        return found.isEmpty() ? QString() : found.first();
    }

    // 2. Match CMAKE_PROJECT_NAME:<TYPE>=<value> in the cache.
    if (!projectName.isEmpty()) {
        for (const QString& path : found) {
            if (QFileInfo(path).completeBaseName().compare(
                    projectName, Qt::CaseInsensitive) == 0) {
                return path;
            }
        }
    }

    // 3. Match executable targets declared in CMakeLists.txt via
    //    CMAKE_HOME_DIRECTORY so a differently named app target beats a
    //    more recently built test runner or helper.
    const QString sourceDir =
        readCacheValue(buildTree, QStringLiteral("CMAKE_HOME_DIRECTORY"));
    if (!sourceDir.isEmpty()) {
        const QStringList declared = declaredExecutableTargets(sourceDir);
        for (const QString& target : declared) {
            for (const QString& path : found) {
                if (QFileInfo(path).completeBaseName().compare(
                        target, Qt::CaseInsensitive) == 0) {
                    return path;
                }
            }
        }
    }
    return found.first();  // newest — final fallback
}

}  // namespace LightCpp::Project
