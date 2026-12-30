#include "CtestPresets.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace LightCpp::Plugin::Ctest {

namespace {

CtestPreset parsePreset(const QJsonObject& object)
{
    CtestPreset preset;
    preset.name = object.value(QStringLiteral("name")).toString();
    preset.configurePreset =
        object.value(QStringLiteral("configurePreset")).toString();

    const QJsonObject execution =
        object.value(QStringLiteral("execution")).toObject();
    preset.jobs = execution.value(QStringLiteral("jobs")).toInt(0);
    preset.timeoutSeconds =
        execution.value(QStringLiteral("timeout")).toInt(0);
    const QJsonObject environment =
        execution.value(QStringLiteral("environment")).toObject();
    for (auto it = environment.begin(); it != environment.end(); ++it) {
        preset.environment.insert(it.key(), it.value().toString());
    }

    const QJsonObject output = object.value(QStringLiteral("output")).toObject();
    preset.outputOnFailure =
        output.value(QStringLiteral("outputOnFailure")).toBool(false);
    preset.outputJUnitFile =
        output.value(QStringLiteral("outputJUnitFile")).toString();

    const QJsonObject filter = object.value(QStringLiteral("filter")).toObject();
    const QJsonObject include =
        filter.value(QStringLiteral("include")).toObject();
    const QJsonObject exclude =
        filter.value(QStringLiteral("exclude")).toObject();
    preset.includeName = include.value(QStringLiteral("name")).toString();
    preset.excludeName = exclude.value(QStringLiteral("name")).toString();
    for (const QJsonValue& label :
         include.value(QStringLiteral("label")).toArray()) {
        preset.includeLabels.append(label.toString());
    }
    for (const QJsonValue& label :
         exclude.value(QStringLiteral("label")).toArray()) {
        preset.excludeLabels.append(label.toString());
    }
    return preset;
}

void appendFromFile(const QString& path, QVector<CtestPreset>& out)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject root =
        QJsonDocument::fromJson(file.readAll()).object();
    for (const QJsonValue& value :
         root.value(QStringLiteral("testPresets")).toArray()) {
        const CtestPreset preset = parsePreset(value.toObject());
        if (preset.isValid()) {
            out.append(preset);
        }
    }
}

}  // namespace

QVector<CtestPreset> readCtestPresets(const QString& projectDir)
{
    QVector<CtestPreset> presets;
    if (projectDir.isEmpty()) {
        return presets;
    }
    appendFromFile(QDir(projectDir).filePath(QStringLiteral("CMakePresets.json")),
                   presets);
    appendFromFile(QDir(projectDir).filePath(QStringLiteral("CTestPresets.json")),
                   presets);
    return presets;
}

CtestPreset findCtestPreset(const QString& projectDir, const QString& name)
{
    if (name.isEmpty()) {
        return {};
    }
    for (const CtestPreset& preset : readCtestPresets(projectDir)) {
        if (preset.name == name) {
            return preset;
        }
    }
    return {};
}

}  // namespace LightCpp::Plugin::Ctest
