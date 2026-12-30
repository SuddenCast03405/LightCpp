#include "PythonEnvironment.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace LightCpp::Plugins::Python {

namespace {

QString interpreterIn(const QString& root)
{
#ifdef Q_OS_WIN
    const QStringList candidates{QStringLiteral("Scripts/python.exe"),
                                 QStringLiteral("python.exe")};
#else
    const QStringList candidates{QStringLiteral("bin/python3"),
                                 QStringLiteral("bin/python")};
#endif
    for (const QString& candidate : candidates) {
        const QString path = QDir(root).filePath(candidate);
        if (QFileInfo(path).isExecutable()) {
            return path;
        }
    }
    return {};
}

QString systemPython()
{
    for (const QString& name : {QStringLiteral("python3"), QStringLiteral("python")}) {
        const QString path = QStandardPaths::findExecutable(name);
        if (!path.isEmpty()) {
            return path;
        }
    }
    return QStringLiteral("python3");
}

PythonEnvironment systemEnvironment()
{
    PythonEnvironment environment;
    environment.kind = QStringLiteral("system");
    environment.interpreter = systemPython();
    environment.manager = QStringLiteral("pip");
    return environment;
}

void appendIfValid(const QString& kind, const QString& root, const QString& manager,
                   QList<PythonEnvironment>& environments)
{
    const QString interpreter = interpreterIn(root);
    if (interpreter.isEmpty()) {
        return;
    }
    PythonEnvironment environment;
    environment.kind = kind;
    environment.root = QDir(root).absolutePath();
    environment.interpreter = interpreter;
    environment.manager = manager;
    environments.append(environment);
}

}  // namespace

QList<PythonEnvironment> discoverEnvironments(const QString& projectDir)
{
    QList<PythonEnvironment> environments;
    const QDir root(projectDir);
    const bool uvProject = QFileInfo::exists(root.filePath(QStringLiteral("uv.lock")));
    const bool poetryProject =
        QFileInfo::exists(root.filePath(QStringLiteral("poetry.lock")))
        || QFileInfo::exists(root.filePath(QStringLiteral("poetry.toml")));

    for (const QString& name : {QStringLiteral(".venv"), QStringLiteral("venv"),
                                QStringLiteral("env"), QStringLiteral("ENV")}) {
        appendIfValid(QStringLiteral("venv"), root.filePath(name),
                      uvProject ? QStringLiteral("uv")
                                : poetryProject ? QStringLiteral("poetry")
                                                : QStringLiteral("pip"),
                      environments);
    }
    // A Conda environment is identified by conda-meta/ next to python.
    for (const QString& name : {QStringLiteral(".conda"), QStringLiteral("conda")}) {
        const QString candidate = root.filePath(name);
        if (QFileInfo::exists(QDir(candidate).filePath(QStringLiteral("conda-meta")))) {
            appendIfValid(QStringLiteral("conda"), candidate,
                          QStringLiteral("conda"), environments);
        }
    }

    if (poetryProject) {
        PythonEnvironment poetry;
        poetry.kind = QStringLiteral("poetry");
        poetry.interpreter = QStringLiteral("poetry");
        poetry.manager = QStringLiteral("poetry");
        environments.append(poetry);
    }
    if (uvProject) {
        PythonEnvironment uv;
        uv.kind = QStringLiteral("uv");
        uv.interpreter = QStringLiteral("uv");
        uv.manager = QStringLiteral("uv");
        environments.append(uv);
    }
    return environments;
}

PythonEnvironment preferredEnvironment(const QString& projectDir)
{
    const QList<PythonEnvironment> environments = discoverEnvironments(projectDir);
    return environments.isEmpty() ? systemEnvironment() : environments.first();
}

QList<PythonPackage> parsePackageList(const QString& json)
{
    QList<PythonPackage> packages;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    for (const QJsonValue& value : document.array()) {
        const QJsonObject object = value.toObject();
        PythonPackage package;
        package.name = object.value(QStringLiteral("name")).toString();
        package.version = object.value(QStringLiteral("version")).toString();
        if (!package.name.isEmpty()) {
            packages.append(package);
        }
    }
    return packages;
}

QStringList lintCommand(const PythonEnvironment& environment,
                        const QString& projectDir, const QString& tool)
{
    Q_UNUSED(projectDir);
    const QString normalized = tool.trimmed().isEmpty()
                                   ? QStringLiteral("ruff")
                                   : tool.trimmed();
    if (environment.manager == QLatin1String("poetry")) {
        return {QStringLiteral("poetry"), QStringLiteral("run"), normalized,
                QStringLiteral("check"), QStringLiteral(".")};
    }
    if (environment.manager == QLatin1String("uv")) {
        return {QStringLiteral("uv"), QStringLiteral("run"), normalized,
                QStringLiteral("check"), QStringLiteral(".")};
    }
    if (normalized == QLatin1String("black")) {
        return {environment.interpreter, QStringLiteral("-m"),
                QStringLiteral("black"), QStringLiteral("--check"),
                QStringLiteral(".")};
    }
    return {normalized, QStringLiteral("check"), QStringLiteral(".")};
}

QStringList formatCommand(const PythonEnvironment& environment,
                          const QString& projectDir, const QString& tool)
{
    Q_UNUSED(projectDir);
    const QString normalized = tool.trimmed().isEmpty()
                                   ? QStringLiteral("ruff")
                                   : tool.trimmed();
    if (environment.manager == QLatin1String("poetry")) {
        return {QStringLiteral("poetry"), QStringLiteral("run"), normalized,
                normalized == QLatin1String("black")
                    ? QStringLiteral(".")
                    : QStringLiteral("format"),
                QStringLiteral(".")};
    }
    if (environment.manager == QLatin1String("uv")) {
        return {QStringLiteral("uv"), QStringLiteral("run"), normalized,
                normalized == QLatin1String("black")
                    ? QStringLiteral(".")
                    : QStringLiteral("format"),
                QStringLiteral(".")};
    }
    if (normalized == QLatin1String("black")) {
        return {environment.interpreter, QStringLiteral("-m"),
                QStringLiteral("black"), QStringLiteral(".")};
    }
    return {normalized, QStringLiteral("format"), QStringLiteral(".")};
}

}  // namespace LightCpp::Plugins::Python
