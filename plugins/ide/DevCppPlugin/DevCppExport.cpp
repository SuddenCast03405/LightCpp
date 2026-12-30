#include "DevCppExport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace LightCpp::Plugins::DevCpp {

namespace {

QString quoted(const QString& text)
{
    QString escaped = text;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("/"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QStringLiteral("\"%1\"").arg(escaped);
}

QStringList quotedList(const QStringList& values)
{
    QStringList out;
    out.reserve(values.size());
    for (const QString& value : values) {
        out.append(quoted(value));
    }
    return out;
}

QString relativeTo(const QString& base, const QString& path)
{
    const QString relative = QDir(base).relativeFilePath(path);
    return relative.isEmpty() ? path : relative;
}

}  // namespace

CMakeExportResult devCppToCMake(
    const LightCpp::Project::DevCppProject& project)
{
    using LightCpp::Project::kDevCppDynamicLibrary;
    using LightCpp::Project::kDevCppStaticLibrary;
    CMakeExportResult result;
    QStringList lines;
    lines << QStringLiteral("cmake_minimum_required(VERSION 3.20)");
    lines << QStringLiteral("project(%1 LANGUAGES %2)")
                 .arg(project.name.isEmpty() ? QStringLiteral("devcpp_project")
                                             : project.name,
                      project.isCpp ? QStringLiteral("CXX") : QStringLiteral("C"));
    lines << QString();

    QStringList sources;
    for (const LightCpp::Project::DevCppUnit& unit : project.units) {
        if (!unit.compile) {
            result.warnings.append(
                QStringLiteral("%1 is listed but not compiled; dropped")
                    .arg(unit.fileName));
            continue;
        }
        sources.append(relativeTo(project.projectDir, unit.fileName));
    }
    if (!project.privateResource.isEmpty()) {
        sources.append(relativeTo(project.projectDir, project.privateResource));
    }
    if (sources.isEmpty()) {
        result.warnings.append(QStringLiteral("no compilable units"));
    }

    const QString target =
        project.name.isEmpty() ? QStringLiteral("devcpp_project") : project.name;
    if (project.type == kDevCppStaticLibrary) {
        lines << QStringLiteral("add_library(%1 STATIC)").arg(target);
    } else if (project.type == kDevCppDynamicLibrary) {
        lines << QStringLiteral("add_library(%1 SHARED)").arg(target);
    } else {
        lines << QStringLiteral("add_executable(%1)").arg(target);
    }
    if (!sources.isEmpty()) {
        lines << QStringLiteral("target_sources(%1 PRIVATE %2)")
                     .arg(target, quotedList(sources).join(QStringLiteral(" ")));
    }

    if (!project.includeDirs.isEmpty()) {
        lines << QStringLiteral("target_include_directories(%1 PRIVATE %2)")
                     .arg(target,
                          quotedList(project.includeDirs)
                              .join(QStringLiteral(" ")));
    }
    if (!project.defines.isEmpty()) {
        lines << QStringLiteral("target_compile_definitions(%1 PRIVATE %2)")
                     .arg(target,
                          quotedList(project.defines)
                              .join(QStringLiteral(" ")));
    }
    if (!project.compilerFlags.isEmpty()) {
        lines << QStringLiteral("target_compile_options(%1 PRIVATE %2)")
                     .arg(target,
                          quotedList(project.compilerFlags)
                              .join(QStringLiteral(" ")));
    }
    if (!project.libraryDirs.isEmpty()) {
        lines << QStringLiteral("target_link_directories(%1 PRIVATE %2)")
                     .arg(target,
                          quotedList(project.libraryDirs)
                              .join(QStringLiteral(" ")));
    }
    const QStringList linkItems = project.linkerFlags;
    if (!linkItems.isEmpty()) {
        lines << QStringLiteral("target_link_libraries(%1 PRIVATE %2)")
                     .arg(target,
                          quotedList(linkItems).join(QStringLiteral(" ")));
    }
    if (!project.exeOutput.isEmpty()) {
        lines << QStringLiteral(
                     "set_target_properties(%1 PROPERTIES RUNTIME_OUTPUT_DIRECTORY %2)")
                     .arg(target, quoted(project.exeOutput));
    }
    lines << QString();
    result.text = lines.join(QLatin1Char('\n'));
    return result;
}

bool writeDevCppCMakeLists(const LightCpp::Project::DevCppProject& project,
                           bool overwrite, QString* error)
{
    const QString path =
        QDir(project.projectDir).filePath(QStringLiteral("CMakeLists.txt"));
    if (QFileInfo::exists(path) && !overwrite) {
        if (error != nullptr) {
            *error = QStringLiteral("%1 already exists").arg(path);
        }
        return false;
    }
    const CMakeExportResult result = devCppToCMake(project);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    file.write(result.text.toUtf8());
    if (!file.commit()) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    return true;
}

}  // namespace LightCpp::Plugins::DevCpp
