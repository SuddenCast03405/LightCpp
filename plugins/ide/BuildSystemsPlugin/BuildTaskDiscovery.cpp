#include "BuildTaskDiscovery.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace LightCpp::Plugins::BuildSystems {

namespace {

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

bool exists(const QString& dir, const QString& name)
{
    return QFileInfo::exists(QDir(dir).filePath(name));
}

void addNpmTasks(const QString& dir, QList<BuildTask>& tasks)
{
    const QString manifest = QDir(dir).filePath(QStringLiteral("package.json"));
    if (!QFileInfo::exists(manifest)) {
        return;
    }
    const QJsonObject root =
        QJsonDocument::fromJson(readText(manifest).toUtf8()).object();
    const QJsonObject scripts =
        root.value(QStringLiteral("scripts")).toObject();
    const QString manager = javascriptPackageManager(dir);
    for (auto it = scripts.begin(); it != scripts.end(); ++it) {
        BuildTask task;
        task.name = it.key();
        task.system = manager;
        task.command = manager;
        task.arguments = {QStringLiteral("run"), it.key()};
        task.workingDirectory = dir;
        task.sourceFile = manifest;
        tasks.append(task);
    }
}

void addMakeTasks(const QString& dir, QList<BuildTask>& tasks)
{
    const QString makefile = QDir(dir).filePath(QStringLiteral("Makefile"));
    if (!QFileInfo::exists(makefile)) {
        return;
    }
    static const QRegularExpression targetRe(
        QStringLiteral("^([A-Za-z0-9_][A-Za-z0-9_.-]*)\\s*:(?!=)"));
    for (const QString& line : readText(makefile).split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1Char('\t'))
            || line.startsWith(QLatin1Char('.'))) {
            continue;
        }
        const auto match = targetRe.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        BuildTask task;
        task.name = match.captured(1);
        task.system = QStringLiteral("make");
        task.command = QStringLiteral("make");
        task.arguments = {task.name};
        task.workingDirectory = dir;
        task.sourceFile = makefile;
        tasks.append(task);
    }
}

void addMesonTasks(const QString& dir, QList<BuildTask>& tasks)
{
    const QString meson = QDir(dir).filePath(QStringLiteral("meson.build"));
    if (!QFileInfo::exists(meson)) {
        return;
    }
    static const QRegularExpression targetRe(
        QStringLiteral("^\\s*(?:executable|library|shared_library|"
                       "static_library|test|benchmark)\\(\\s*['\"]([^'\"]+)['\"]"));
    for (const QString& line : readText(meson).split(QLatin1Char('\n'))) {
        const auto match = targetRe.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        BuildTask task;
        task.name = match.captured(1);
        task.system = QStringLiteral("meson");
        task.command = QStringLiteral("meson");
        task.arguments = {QStringLiteral("compile"), QStringLiteral("-C"),
                          QStringLiteral("build")};
        task.workingDirectory = dir;
        task.sourceFile = meson;
        tasks.append(task);
    }
}

void addBazelTasks(const QString& dir, QList<BuildTask>& tasks)
{
    for (const QString& name :
         {QStringLiteral("BUILD"), QStringLiteral("BUILD.bazel")}) {
        const QString file = QDir(dir).filePath(name);
        if (!QFileInfo::exists(file)) {
            continue;
        }
        static const QRegularExpression ruleRe(
            QStringLiteral("^\\s*(cc_binary|cc_library|cc_test|py_binary|"
                           "java_binary|genrule)\\(\\s*$"));
        static const QRegularExpression nameRe(
            QStringLiteral("^\\s*name\\s*=\\s*['\"]([^'\"]+)['\"]"));
        QString rule;
        for (const QString& line : readText(file).split(QLatin1Char('\n'))) {
            const auto ruleMatch = ruleRe.match(line);
            if (ruleMatch.hasMatch()) {
                rule = ruleMatch.captured(1);
                continue;
            }
            const auto nameMatch = nameRe.match(line);
            if (!rule.isEmpty() && nameMatch.hasMatch()) {
                BuildTask task;
                task.name = nameMatch.captured(1);
                task.system = QStringLiteral("bazel");
                task.command = QStringLiteral("bazel");
                task.arguments = {QStringLiteral("build"),
                                  QStringLiteral("//:%1").arg(task.name)};
                task.workingDirectory = dir;
                task.sourceFile = file;
                tasks.append(task);
                rule.clear();
            }
        }
    }
}

void addGradleTasks(const QString& dir, QList<BuildTask>& tasks)
{
    for (const QString& name : {QStringLiteral("build.gradle"),
                                QStringLiteral("build.gradle.kts")}) {
        const QString file = QDir(dir).filePath(name);
        if (!QFileInfo::exists(file)) {
            continue;
        }
        static const QRegularExpression taskRe(
            QStringLiteral("(?:task\\s+|tasks\\.register\\(\\s*['\"])([A-Za-z0-9_:-]+)"));
        auto it = taskRe.globalMatch(readText(file));
        QStringList seen;
        while (it.hasNext()) {
            const QString taskName = it.next().captured(1);
            if (seen.contains(taskName)) {
                continue;
            }
            seen.append(taskName);
            BuildTask task;
            task.name = taskName;
            task.system = QStringLiteral("gradle");
            task.command =
                QFileInfo::exists(QDir(dir).filePath(QStringLiteral("gradlew")))
                    ? QDir(dir).filePath(QStringLiteral("gradlew"))
                    : QStringLiteral("gradle");
            task.arguments = {taskName};
            task.workingDirectory = dir;
            task.sourceFile = file;
            tasks.append(task);
        }
    }
}

void addCargoTasks(const QString& dir, QList<BuildTask>& tasks)
{
    const QString manifest = QDir(dir).filePath(QStringLiteral("Cargo.toml"));
    if (!QFileInfo::exists(manifest)) {
        return;
    }
    static const QRegularExpression binRe(
        QStringLiteral("^\\s*\\[\\[bin\\]\\]\\s*$"));
    static const QRegularExpression nameRe(
        QStringLiteral("^\\s*name\\s*=\\s*\"([^\"]+)\""));
    bool inBin = false;
    for (const QString& line : readText(manifest).split(QLatin1Char('\n'))) {
        if (binRe.match(line).hasMatch()) {
            inBin = true;
            continue;
        }
        if (!inBin) {
            continue;
        }
        const auto match = nameRe.match(line);
        if (match.hasMatch()) {
            BuildTask task;
            task.name = match.captured(1);
            task.system = QStringLiteral("cargo");
            task.command = QStringLiteral("cargo");
            task.arguments = {QStringLiteral("build"), QStringLiteral("--bin"),
                              task.name};
            task.workingDirectory = dir;
            task.sourceFile = manifest;
            tasks.append(task);
            inBin = false;
        }
    }
}

void addXcodeTasks(const QString& dir, QList<BuildTask>& tasks)
{
    const QDir root(dir);
    for (const QString& project :
         root.entryList({QStringLiteral("*.xcodeproj")}, QDir::Dirs)) {
        const QDir schemes(
            root.filePath(project + QStringLiteral("/xcshareddata/xcschemes")));
        for (const QString& scheme :
             schemes.entryList({QStringLiteral("*.xcscheme")}, QDir::Files)) {
            BuildTask task;
            task.name = QFileInfo(scheme).completeBaseName();
            task.system = QStringLiteral("xcodebuild");
            task.command = QStringLiteral("xcodebuild");
            task.arguments = {QStringLiteral("-scheme"), task.name};
            task.workingDirectory = dir;
            task.sourceFile = schemes.filePath(scheme);
            tasks.append(task);
        }
    }
}

}  // namespace

QString javascriptPackageManager(const QString& directory)
{
    if (exists(directory, QStringLiteral("pnpm-lock.yaml"))) {
        return QStringLiteral("pnpm");
    }
    if (exists(directory, QStringLiteral("yarn.lock"))) {
        return QStringLiteral("yarn");
    }
    if (exists(directory, QStringLiteral("bun.lockb"))
        || exists(directory, QStringLiteral("bun.lock"))) {
        return QStringLiteral("bun");
    }
    return QStringLiteral("npm");
}

QList<BuildTask> discoverTasks(const QString& directory)
{
    QList<BuildTask> tasks;
    addNpmTasks(directory, tasks);
    addMakeTasks(directory, tasks);
    addMesonTasks(directory, tasks);
    addBazelTasks(directory, tasks);
    addGradleTasks(directory, tasks);
    addCargoTasks(directory, tasks);
    addXcodeTasks(directory, tasks);
    return tasks;
}

QStringList workspacePackages(const QString& directory)
{
    QStringList result;
    const auto addIfDirectory = [&result](const QString& base,
                                          const QString& relative) {
        const QString path = QDir::cleanPath(QDir(base).filePath(relative));
        if (QFileInfo(path).isDir() && !result.contains(path)) {
            result.append(path);
        }
    };
    const auto addGlob = [&addIfDirectory](const QString& base,
                                           const QString& pattern) {
        const int star = pattern.indexOf(QLatin1Char('*'));
        if (star < 0) {
            addIfDirectory(base, pattern);
            return;
        }
        const QString parent =
            QDir::cleanPath(QDir(base).filePath(pattern.left(star)));
        const QDir parentDir(parent);
        for (const QString& entry :
             parentDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            addIfDirectory(parent, entry);
        }
    };

    const QString manifest =
        QDir(directory).filePath(QStringLiteral("package.json"));
    const QJsonObject root =
        QJsonDocument::fromJson(readText(manifest).toUtf8()).object();
    const QJsonValue workspaces = root.value(QStringLiteral("workspaces"));
    QStringList globs;
    if (workspaces.isArray()) {
        for (const QJsonValue& value : workspaces.toArray()) {
            globs.append(value.toString());
        }
    } else if (workspaces.isObject()) {
        for (const QJsonValue& value :
             workspaces.toObject().value(QStringLiteral("packages")).toArray()) {
            globs.append(value.toString());
        }
    }
    for (const QString& glob : globs) {
        addGlob(directory, glob);
    }

    const QString pnpm =
        QDir(directory).filePath(QStringLiteral("pnpm-workspace.yaml"));
    for (const QString& line : readText(pnpm).split(QLatin1Char('\n'))) {
        QString pattern = line.trimmed();
        if (!pattern.startsWith(QLatin1Char('-'))
            && !pattern.startsWith(QLatin1Char('"'))
            && !pattern.startsWith(QLatin1Char('\''))) {
            continue;
        }
        pattern.remove(QRegularExpression(QStringLiteral("^[-\\s]+")));
        pattern.remove(QLatin1Char('"'));
        pattern.remove(QLatin1Char('\''));
        addGlob(directory, pattern);
    }

    const QString cargo = QDir(directory).filePath(QStringLiteral("Cargo.toml"));
    if (QFileInfo::exists(cargo)) {
        bool inMembers = false;
        static const QRegularExpression memberRe(
            QStringLiteral("\"([^\"]+)\""));
        for (const QString& line : readText(cargo).split(QLatin1Char('\n'))) {
            if (line.contains(QStringLiteral("members"))) {
                inMembers = true;
            }
            if (!inMembers) {
                continue;
            }
            auto it = memberRe.globalMatch(line);
            while (it.hasNext()) {
                const QString member = it.next().captured(1);
                if (!member.contains(QLatin1Char('*'))) {
                    addIfDirectory(directory, member);
                }
            }
            if (line.contains(QLatin1Char(']'))) {
                inMembers = false;
            }
        }
    }
    return result;
}

QList<LightCpp::Plugin::PluginDiagnostic> parseBuildDiagnostics(
    const QString& text)
{
    QList<LightCpp::Plugin::PluginDiagnostic> diagnostics;
    // file:line:col: error: message (GCC, Clang, Go, Rust's short form)
    static const QRegularExpression gnuRe(QStringLiteral(
        "^(.*?):(\\d+)(?::(\\d+))?:\\s*(error|warning|note):\\s*(.*)$"));
    // file(line,col): error C1234: message (MSVC)
    static const QRegularExpression msvcRe(QStringLiteral(
        "^(.*?)\\((\\d+)(?:,(\\d+))?\\):\\s*(error|warning)\\s+"
        "[A-Z]+\\d+\\s*:\\s*(.*)$"));
    // file(line,col): error TS1234: message (TypeScript)
    static const QRegularExpression tsRe(QStringLiteral(
        "^(.*?)\\((\\d+),(\\d+)\\):\\s*(error|warning)\\s+"
        "TS\\d+\\s*:\\s*(.*)$"));
    // CMake Error at CMakeLists.txt:12 (target):
    static const QRegularExpression cmakeRe(QStringLiteral(
        "^CMake Error at (.*?):(\\d+)\\s*\\(([^)]*)\\):\\s*(.*)$"));
    // [ERROR] /path/File.java:[12,3] message (Maven)
    static const QRegularExpression mavenRe(QStringLiteral(
        "^\\[(ERROR|WARNING)\\]\\s+(.*?):\\[(\\d+),(\\d+)\\]\\s*(.*)$"));
    // e: file:///path.kt:12:3 message (Gradle/Kotlin)
    static const QRegularExpression gradleRe(
        QStringLiteral("^e:\\s+(?:file://)?(.*?):(\\d+):(\\d+)\\s+(.*)$"));

    const auto severityOf = [](const QString& value) {
        if (value.compare(QLatin1String("warning"), Qt::CaseInsensitive) == 0
            || value.compare(QLatin1String("WARNING"), Qt::CaseInsensitive) == 0) {
            return 2;
        }
        if (value.compare(QLatin1String("note"), Qt::CaseInsensitive) == 0) {
            return 3;
        }
        return 1;
    };

    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        LightCpp::Plugin::PluginDiagnostic diagnostic;
        if (const auto match = msvcRe.match(line); match.hasMatch()) {
            diagnostic.file = match.captured(1);
            diagnostic.line = match.captured(2).toInt();
            diagnostic.column = match.captured(3).toInt();
            diagnostic.severity = severityOf(match.captured(4));
            diagnostic.message = match.captured(5);
        } else if (const auto match = tsRe.match(line); match.hasMatch()) {
            diagnostic.file = match.captured(1);
            diagnostic.line = match.captured(2).toInt();
            diagnostic.column = match.captured(3).toInt();
            diagnostic.severity = severityOf(match.captured(4));
            diagnostic.message = match.captured(5);
        } else if (const auto match = cmakeRe.match(line); match.hasMatch()) {
            diagnostic.file = match.captured(1);
            diagnostic.line = match.captured(2).toInt();
            diagnostic.severity = 1;
            diagnostic.message = match.captured(4);
        } else if (const auto match = mavenRe.match(line); match.hasMatch()) {
            diagnostic.file = match.captured(2);
            diagnostic.line = match.captured(3).toInt();
            diagnostic.column = match.captured(4).toInt();
            diagnostic.severity = severityOf(match.captured(1));
            diagnostic.message = match.captured(5);
        } else if (const auto match = gradleRe.match(line); match.hasMatch()) {
            diagnostic.file = match.captured(1);
            diagnostic.line = match.captured(2).toInt();
            diagnostic.column = match.captured(3).toInt();
            diagnostic.severity = 1;
            diagnostic.message = match.captured(4);
        } else if (const auto match = gnuRe.match(line); match.hasMatch()) {
            diagnostic.file = match.captured(1);
            diagnostic.line = match.captured(2).toInt();
            diagnostic.column = match.captured(3).toInt();
            diagnostic.severity = severityOf(match.captured(4));
            diagnostic.message = match.captured(5);
        } else {
            continue;
        }
        diagnostics.append(diagnostic);
    }
    return diagnostics;
}

}  // namespace LightCpp::Plugins::BuildSystems
