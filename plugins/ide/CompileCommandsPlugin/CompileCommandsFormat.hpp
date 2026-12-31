// CompileCommandsFormat — pure helpers for compile_commands.json import and
// generation, kept free of host/UI code so they can be unit-tested directly.
//
// A compilation database is a JSON array of {directory, file, command or
// arguments} entries. The plugin reads an existing database to open a project
// without a build system, and generates one from CMake (-B ... -DCMAKE_EXPORT_
// COMPILE_COMMANDS=ON) or Ninja (-t compdb) so the database is no longer a
// read-only input.

#pragma once

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::CompileCommands {

struct DatabaseSummary {
    bool ok = false;
    int entryCount = 0;
    /// Unique `directory` values, sorted. Used for diagnostics and tests.
    QStringList directories;
    QString error;
};

/// Validates and counts the entries of a compile_commands.json payload.
/// An entry counts only when it names a file; `directory`/`command` are
/// optional for the count because some generators omit them for header-only
/// translation units, and the IDE only needs the file list to index.
[[nodiscard]] inline DatabaseSummary parseCompileDatabase(const QByteArray& data)
{
    DatabaseSummary out;
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (document.isNull() || !document.isArray()) {
        out.error = parseError.error != QJsonParseError::NoError
                        ? QStringLiteral("compile_commands.json is not valid "
                                         "JSON: %1")
                              .arg(parseError.errorString())
                        : QStringLiteral("compile_commands.json must contain a "
                                         "JSON array");
        return out;
    }
    int count = 0;
    for (const QJsonValue& entry : document.array()) {
        const QJsonObject object = entry.toObject();
        const QString file = object.value(QStringLiteral("file")).toString();
        if (file.trimmed().isEmpty()) {
            continue;
        }
        ++count;
        const QString directory =
            object.value(QStringLiteral("directory")).toString().trimmed();
        if (!directory.isEmpty() && !out.directories.contains(directory)) {
            out.directories.append(directory);
        }
    }
    if (count == 0) {
        out.error = QStringLiteral("compile_commands.json has no entries with "
                                   "a \"file\" field");
        return out;
    }
    out.directories.sort();
    out.entryCount = count;
    out.ok = true;
    return out;
}

enum class Generator {
    Auto,   ///< CMake when CMakeLists.txt exists, else Ninja when build.ninja does
    CMake,  ///< cmake -S <src> -B <dir> -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    Ninja,  ///< ninja -C <dir> -t compdb
};

[[nodiscard]] inline Generator parseGenerator(const QString& text)
{
    if (text.compare(QLatin1String("cmake"), Qt::CaseInsensitive) == 0) {
        return Generator::CMake;
    }
    if (text.compare(QLatin1String("ninja"), Qt::CaseInsensitive) == 0) {
        return Generator::Ninja;
    }
    return Generator::Auto;
}

[[nodiscard]] inline QString generatorName(Generator generator)
{
    switch (generator) {
    case Generator::CMake:
        return QStringLiteral("cmake");
    case Generator::Ninja:
        return QStringLiteral("ninja");
    case Generator::Auto:
        break;
    }
    return QStringLiteral("auto");
}

struct GenerationPlan {
    QString program;
    QStringList arguments;
    QString workingDirectory;
    QString outputPath;
    /// Copy this generated file to outputPath (CMake writes into the build
    /// directory, which may differ from the requested output path).
    QString copyFrom;
    /// Write the program's stdout to outputPath (Ninja's `-t compdb`).
    bool captureStdout = false;
    bool needsCMake = false;
    bool needsNinja = false;
    QString error;
};

[[nodiscard]] inline QString resolveAgainst(const QString& baseDir,
                                            const QString& value)
{
    const QString trimmed = value.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (QDir::isAbsolutePath(trimmed)) {
        return QDir::cleanPath(trimmed);
    }
    return QDir::cleanPath(QDir(baseDir).filePath(trimmed));
}

[[nodiscard]] inline bool hasCMakeLists(const QString& projectDir)
{
    return QFileInfo(QDir(projectDir).filePath(QStringLiteral("CMakeLists.txt")))
        .isFile();
}

[[nodiscard]] inline bool hasBuildNinja(const QString& directory)
{
    return QFileInfo(QDir(directory).filePath(QStringLiteral("build.ninja")))
        .isFile();
}

/// Plans the command that regenerates the compilation database. The plan is
/// pure data: the plugin runs `program` with `arguments` in `workingDirectory`
/// and then stores the result at `outputPath`.
[[nodiscard]] inline GenerationPlan planGeneration(
    const QString& projectDir, Generator generator,
    const QString& buildDirSetting, const QString& outputSetting,
    const QStringList& extraArgs)
{
    GenerationPlan plan;
    if (projectDir.trimmed().isEmpty()) {
        plan.error = QStringLiteral("No project folder is open.");
        return plan;
    }
    const QString outputPath =
        outputSetting.trimmed().isEmpty()
            ? QDir(projectDir).filePath(QStringLiteral("compile_commands.json"))
            : resolveAgainst(projectDir, outputSetting);
    plan.outputPath = outputPath;
    const QString buildDir = buildDirSetting.trimmed().isEmpty()
                                 ? QDir::cleanPath(projectDir)
                                 : resolveAgainst(projectDir, buildDirSetting);
    plan.workingDirectory = projectDir;

    Generator chosen = generator;
    if (chosen == Generator::Auto) {
        if (hasCMakeLists(projectDir)) {
            chosen = Generator::CMake;
        } else if (hasBuildNinja(buildDir)) {
            chosen = Generator::Ninja;
        } else {
            plan.error = QStringLiteral(
                "No CMakeLists.txt in the project folder and no build.ninja in "
                "the build directory; pick a generator or build directory in "
                "the compile_commands.json settings page.");
            return plan;
        }
    }

    if (chosen == Generator::CMake) {
        if (!hasCMakeLists(projectDir)) {
            plan.error = QStringLiteral(
                             "No CMakeLists.txt in %1; CMake cannot export a "
                             "compilation database.")
                             .arg(QDir::toNativeSeparators(projectDir));
            return plan;
        }
        plan.needsCMake = true;
        plan.program = QStringLiteral("cmake");
        plan.arguments = {QStringLiteral("-S"), projectDir, QStringLiteral("-B"),
                          buildDir,
                          QStringLiteral("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")};
        plan.arguments.append(extraArgs);
        const QString generated =
            QDir(buildDir).filePath(QStringLiteral("compile_commands.json"));
        if (QDir::cleanPath(generated) != QDir::cleanPath(outputPath)) {
            plan.copyFrom = generated;
        }
        return plan;
    }

    if (!hasBuildNinja(buildDir)) {
        plan.error = QStringLiteral(
                         "No build.ninja in %1; configure the build or set the "
                         "build directory in the compile_commands.json settings "
                         "page.")
                         .arg(QDir::toNativeSeparators(buildDir));
        return plan;
    }
    plan.needsNinja = true;
    plan.program = QStringLiteral("ninja");
    plan.arguments = {QStringLiteral("-C"), buildDir, QStringLiteral("-t"),
                      QStringLiteral("compdb")};
    plan.arguments.append(extraArgs);
    plan.captureStdout = true;
    return plan;
}

}  // namespace LightCpp::Plugins::CompileCommands
