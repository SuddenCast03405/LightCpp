#include "MsvcMigration.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>

namespace LightCpp::Plugins::Msvc {

namespace {

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QString quoted(const QString& text)
{
    QString escaped = text;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("/"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QStringLiteral("\"%1\"").arg(escaped);
}

QString relativeTo(const QString& base, const QString& path)
{
    const QString relative = QDir(base).relativeFilePath(path);
    return relative.isEmpty() ? path : relative;
}

QString expandImport(const QString& value, const QString& projectDir,
                     const QString& currentDir)
{
    QString path = value;
    path.replace(QStringLiteral("$(MSBuildThisFileDirectory)"), currentDir);
    path.replace(QStringLiteral("$(ProjectDir)"), projectDir);
    path.replace(QStringLiteral("$(SolutionDir)"), projectDir);
    path.replace(QLatin1Char('\\'), QLatin1Char('/'));
    return path;
}

void collectImports(const QString& filePath, const QString& projectDir,
                    QSet<QString>& visited, QStringList& chain)
{
    const QString absolute = QFileInfo(filePath).absoluteFilePath();
    if (visited.contains(absolute)) {
        return;
    }
    visited.insert(absolute);
    QFile file(absolute);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QString currentDir = QFileInfo(absolute).absolutePath();
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement() || xml.name() != QLatin1String("Import")) {
            continue;
        }
        const QString raw =
            xml.attributes().value(QStringLiteral("Project")).toString();
        if (raw.isEmpty()
            || raw.contains(QStringLiteral("Microsoft.Cpp"))
            || raw.contains(QStringLiteral("$(VCTargetsPath)"))) {
            continue;
        }
        QString resolved = expandImport(raw, projectDir, currentDir);
        if (!QFileInfo(resolved).isAbsolute()) {
            resolved = QDir(currentDir).filePath(resolved);
        }
        if (QFileInfo::exists(resolved)) {
            chain.append(QDir::cleanPath(resolved));
            collectImports(resolved, projectDir, visited, chain);
        }
    }
}

}  // namespace

bool MsvcSolutionProject::isFolder() const
{
    // The fixed GUID Visual Studio uses for solution folders.
    return typeGuid.compare(QStringLiteral("{2150E333-8FDC-42A3-9474-1A3956D46DE8}"),
                            Qt::CaseInsensitive) == 0;
}

const MsvcSolutionProject* MsvcSolution::projectByName(const QString& name) const
{
    for (const MsvcSolutionProject& project : projects) {
        if (project.name.compare(name, Qt::CaseInsensitive) == 0) {
            return &project;
        }
    }
    return nullptr;
}

MsvcSolution readSolution(const QString& path)
{
    MsvcSolution solution;
    solution.path = QFileInfo(path).absoluteFilePath();
    solution.directory = QFileInfo(path).absolutePath();
    solution.name = QFileInfo(path).completeBaseName();
    const QString text = readText(path);
    if (text.isEmpty()) {
        return solution;
    }

    static const QRegularExpression projectRe(
        QStringLiteral("^Project\\(\"([^\"]+)\"\\)\\s*=\\s*\"([^\"]+)\",\\s*\"([^\"]+)\",\\s*\"([^\"]+)\""));
    static const QRegularExpression dependencyRe(
        QStringLiteral("^\\s*(\\{[0-9A-Fa-f-]+\\})\\s*=\\s*(\\{[0-9A-Fa-f-]+\\})"));
    MsvcSolutionProject* current = nullptr;
    bool inDependencies = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        const auto project = projectRe.match(line);
        if (project.hasMatch()) {
            MsvcSolutionProject entry;
            entry.typeGuid = project.captured(1);
            entry.name = project.captured(2);
            entry.path = QDir(solution.directory)
                             .filePath(QDir::fromNativeSeparators(project.captured(3)));
            entry.guid = project.captured(4);
            solution.projects.append(entry);
            current = &solution.projects.last();
            inDependencies = false;
            continue;
        }
        if (line == QLatin1String("ProjectSection(ProjectDependencies) = postProject")) {
            inDependencies = true;
            continue;
        }
        if (line == QLatin1String("EndProjectSection")) {
            inDependencies = false;
            continue;
        }
        if (inDependencies && current != nullptr) {
            const auto dependency = dependencyRe.match(line);
            if (dependency.hasMatch()) {
                current->dependencies.append(dependency.captured(1));
            }
        }
    }
    for (const MsvcSolutionProject& project : solution.projects) {
        if (!project.isFolder()) {
            solution.startupProject = project.name;
            break;
        }
    }
    return solution;
}

QStringList propertySheetChain(const QString& projectPath)
{
    QStringList chain;
    QSet<QString> visited;
    collectImports(projectPath, QFileInfo(projectPath).absolutePath(), visited,
                   chain);
    return chain;
}

QList<MsvcPackage> packagesFor(const QString& projectPath)
{
    QList<MsvcPackage> packages;
    const QString projectDir = QFileInfo(projectPath).absolutePath();

    // packages.config (packages.config-style NuGet).
    QFile config(QDir(projectDir).filePath(QStringLiteral("packages.config")));
    if (config.open(QIODevice::ReadOnly)) {
        QXmlStreamReader xml(&config);
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement() && xml.name() == QLatin1String("package")) {
                MsvcPackage package;
                package.id = xml.attributes().value(QStringLiteral("id")).toString();
                package.version =
                    xml.attributes().value(QStringLiteral("version")).toString();
                package.manager = QStringLiteral("nuget");
                if (!package.id.isEmpty()) {
                    packages.append(package);
                }
            }
        }
    }

    // PackageReference inside the project.
    QFile project(projectPath);
    if (project.open(QIODevice::ReadOnly)) {
        QXmlStreamReader xml(&project);
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement()
                && xml.name() == QLatin1String("PackageReference")) {
                MsvcPackage package;
                package.id =
                    xml.attributes().value(QStringLiteral("Include")).toString();
                package.version =
                    xml.attributes().value(QStringLiteral("Version")).toString();
                package.manager = QStringLiteral("nuget");
                if (!package.id.isEmpty()) {
                    packages.append(package);
                }
            }
        }
    }

    // vcpkg.json, in the project directory or a parent (manifest mode).
    QDir dir(projectDir);
    for (int depth = 0; depth < 4; ++depth) {
        const QString manifest = dir.filePath(QStringLiteral("vcpkg.json"));
        if (QFileInfo::exists(manifest)) {
            const QJsonObject root =
                QJsonDocument::fromJson(readText(manifest).toUtf8()).object();
            for (const QJsonValue& value :
                 root.value(QStringLiteral("dependencies")).toArray()) {
                MsvcPackage package;
                package.manager = QStringLiteral("vcpkg");
                if (value.isString()) {
                    package.id = value.toString();
                } else {
                    package.id = value.toObject()
                                     .value(QStringLiteral("name"))
                                     .toString();
                    package.version = value.toObject()
                                          .value(QStringLiteral("version>="))
                                          .toString();
                }
                if (!package.id.isEmpty()) {
                    packages.append(package);
                }
            }
            break;
        }
        if (!dir.cdUp()) {
            break;
        }
    }
    return packages;
}

QString msvcProjectToCMake(const LightCpp::Project::MsvcProject& project,
                           const QString& solutionDir)
{
    using LightCpp::Project::MsvcTargetKind;
    QStringList lines;
    lines << QStringLiteral("cmake_minimum_required(VERSION 3.20)");
    const QString target = project.name.isEmpty() ? QStringLiteral("msvc_project")
                                                  : project.name;
    QStringList languages;
    languages << QStringLiteral("CXX");
    if (!project.resourceFiles.isEmpty()) {
        languages << QStringLiteral("RC");
    }
    lines << QStringLiteral("project(%1 LANGUAGES %2)")
                 .arg(target, languages.join(QLatin1Char(' ')));

    const LightCpp::Project::MsvcConfiguration* config =
        project.defaultConfiguration();
    const MsvcTargetKind kind =
        config != nullptr ? config->kind : MsvcTargetKind::Application;
    if (kind == MsvcTargetKind::StaticLibrary) {
        lines << QStringLiteral("add_library(%1 STATIC)").arg(target);
    } else if (kind == MsvcTargetKind::DynamicLibrary) {
        lines << QStringLiteral("add_library(%1 SHARED)").arg(target);
    } else {
        lines << QStringLiteral("add_executable(%1)").arg(target);
    }

    QStringList sources;
    for (const QString& file : project.sourceFiles) {
        sources.append(relativeTo(project.projectDir, file));
    }
    for (const QString& file : project.resourceFiles) {
        sources.append(relativeTo(project.projectDir, file));
    }
    if (!sources.isEmpty()) {
        QStringList quotedSources;
        for (const QString& source : sources) {
            quotedSources.append(quoted(source));
        }
        lines << QStringLiteral("target_sources(%1 PRIVATE %2)")
                     .arg(target, quotedSources.join(QLatin1Char(' ')));
    }
    if (config != nullptr) {
        QStringList includes;
        for (const QString& include : config->includeDirs) {
            includes.append(quoted(include));
        }
        if (!includes.isEmpty()) {
            lines << QStringLiteral("target_include_directories(%1 PRIVATE %2)")
                         .arg(target, includes.join(QLatin1Char(' ')));
        }
        QStringList defines;
        for (const QString& define : config->defines) {
            defines.append(quoted(define));
        }
        if (!defines.isEmpty()) {
            lines << QStringLiteral("target_compile_definitions(%1 PRIVATE %2)")
                         .arg(target, defines.join(QLatin1Char(' ')));
        }
        const QString output = project.outputPathFor(*config, solutionDir);
        if (!output.isEmpty()) {
            lines << QStringLiteral(
                         "set_target_properties(%1 PROPERTIES RUNTIME_OUTPUT_DIRECTORY %2)")
                         .arg(target, quoted(QFileInfo(output).absolutePath()));
        }
    }
    lines << QString();
    return lines.join(QLatin1Char('\n'));
}

}  // namespace LightCpp::Plugins::Msvc
