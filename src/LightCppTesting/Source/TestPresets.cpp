#include "LightCpp/Testing/TestPresets.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace LightCpp::Testing {
namespace {

QString readAll(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot read %1: %2")
                         .arg(path, file.errorString());
        }
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

/// A preset's environment is either an object (`{"K": "V"}`) or the array
/// form (`[{"name": "K", "value": "V"}]`); both spellings are legal in the
/// schema, so both are read.
QStringList environmentOf(const QJsonValue& value)
{
    QStringList entries;
    if (value.isObject()) {
        const QJsonObject object = value.toObject();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            entries << QStringLiteral("%1=%2")
                           .arg(it.key(), it.value().toString());
        }
        return entries;
    }
    for (const auto& item : value.toArray()) {
        const QJsonObject entry = item.toObject();
        const QString name = entry.value(QStringLiteral("name")).toString();
        if (!name.isEmpty()) {
            entries << QStringLiteral("%1=%2")
                           .arg(name, entry.value(QStringLiteral("value")).toString());
        }
    }
    return entries;
}

/// `jobs` may be a number or a string ("8"); anything that is not a plain
/// number (a `$env{}` reference, say) is left unset rather than guessed.
int intOf(const QJsonValue& value)
{
    if (value.isDouble()) {
        return value.toInt();
    }
    if (value.isString()) {
        bool ok = false;
        const int parsed = value.toString().toInt(&ok);
        return ok ? parsed : 0;
    }
    return 0;
}

/// `label` is a string or a list of them.
QStringList stringListOf(const QJsonValue& value)
{
    QStringList values;
    if (value.isString()) {
        const QString single = value.toString().trimmed();
        if (!single.isEmpty()) {
            values << single;
        }
        return values;
    }
    for (const auto& item : value.toArray()) {
        const QString text = item.toString().trimmed();
        if (!text.isEmpty()) {
            values << text;
        }
    }
    return values;
}

CtestPreset parsePreset(const QJsonObject& object)
{
    CtestPreset preset;
    preset.name = object.value(QStringLiteral("name")).toString();
    preset.configurePreset =
        object.value(QStringLiteral("configurePreset")).toString();

    const QJsonObject execution = object.value(QStringLiteral("execution")).toObject();
    preset.parallelJobs = intOf(execution.value(QStringLiteral("jobs")));
    preset.timeoutSec = intOf(execution.value(QStringLiteral("timeout")));
    preset.environment =
        environmentOf(execution.value(QStringLiteral("environment")));

    const QJsonObject output = object.value(QStringLiteral("output")).toObject();
    if (output.contains(QStringLiteral("outputOnFailure"))) {
        preset.outputOnFailure =
            output.value(QStringLiteral("outputOnFailure")).toBool(true);
    }

    const QJsonObject filter = object.value(QStringLiteral("filter")).toObject();
    const QJsonObject include = filter.value(QStringLiteral("include")).toObject();
    preset.labels = stringListOf(include.value(QStringLiteral("label")));
    preset.nameFilter = include.value(QStringLiteral("name")).toString();
    return preset;
}

/// The `testPresets` array of one parsed document.
QList<CtestPreset> presetsOf(const QJsonDocument& document)
{
    QList<CtestPreset> presets;
    const QJsonObject root = document.object();
    for (const auto& value : root.value(QStringLiteral("testPresets")).toArray()) {
        const CtestPreset preset = parsePreset(value.toObject());
        if (preset.isValid()) {
            presets.append(preset);
        }
    }
    return presets;
}

}  // namespace

QList<CtestPreset> loadCtestPresets(const QString& directory, QString* error)
{
    if (error != nullptr) {
        error->clear();
    }
    if (directory.isEmpty()) {
        return {};
    }
    const QDir dir(directory);
    for (const QString& fileName :
         {QStringLiteral("CTestPresets.json"),
          QStringLiteral("CMakePresets.json")}) {
        const QFileInfo info(dir.filePath(fileName));
        if (!info.exists() || !info.isFile()) {
            continue;
        }
        const QString text = readAll(info.absoluteFilePath(), error);
        if (text.isEmpty()) {
            return {};
        }
        QJsonParseError parseError{};
        const QJsonDocument document =
            QJsonDocument::fromJson(text.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            if (error != nullptr) {
                *error = QStringLiteral("%1: %2")
                             .arg(info.absoluteFilePath(), parseError.errorString());
            }
            return {};
        }
        return presetsOf(document);
    }
    return {};
}

}  // namespace LightCpp::Testing
