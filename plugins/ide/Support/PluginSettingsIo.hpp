// PluginSettingsIo — read the values a plugin's declarative settings page
// saved, and the small parsing helpers build-backend plugins share.
//
// The IDE writes every SchemaProvider page into
// <pluginConfigRoot>/plugins/<pluginId>/settings.json (PluginStorage owns the
// layout). The plugin that declared the schema is the only reader, so the
// accessors here stay deliberately generic: a missing file, a missing key or
// a key with the wrong JSON type is the same "not configured" answer, because
// every consumer already has a documented fallback (PATH lookup, the selected
// build configuration, the project file's own value).

#pragma once

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/PluginStorage.hpp"

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QProcess>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Support {

/// The JSON object the settings dialog stored for `pluginId`, or an empty
/// object when the host exposes no config root or the file does not exist.
[[nodiscard]] inline QJsonObject readPluginSettings(
    const LightCpp::Plugin::IdeServices* services, const QString& pluginId,
    const QString& fileName = QStringLiteral("settings.json"))
{
    if (services == nullptr || pluginId.isEmpty()) {
        return {};
    }
    const QString configRoot = services->pluginConfigRoot();
    if (configRoot.isEmpty()) {
        return {};
    }
    const LightCpp::Plugin::PluginStorage storage(
        QDir(configRoot).filePath(QStringLiteral("plugins")), pluginId);
    return storage.readJson(fileName);
}

/// One trimmed string value; numbers and booleans are rendered the way the
/// settings page shows them. Empty when the key is absent.
[[nodiscard]] inline QString settingsText(const QJsonObject& values,
                                          const char* key)
{
    const QJsonValue value = values.value(QLatin1String(key));
    if (value.isString()) {
        return value.toString().trimmed();
    }
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true")
                              : QStringLiteral("false");
    }
    if (value.isDouble()) {
        return QString::number(value.toInt());
    }
    return {};
}

/// One trimmed entry per line of a "multiline" field. A JSON array is
/// accepted too so a hand-written settings file may hold a real list.
[[nodiscard]] inline QStringList settingsLines(const QJsonObject& values,
                                               const char* key)
{
    QStringList lines;
    const auto add = [&lines](const QString& raw) {
        const QString trimmed = raw.trimmed();
        if (!trimmed.isEmpty()) {
            lines.append(trimmed);
        }
    };
    const QJsonValue value = values.value(QLatin1String(key));
    if (value.isArray()) {
        for (const QJsonValue& entry : value.toArray()) {
            add(entry.toString());
        }
        return lines;
    }
    if (value.isString()) {
        for (const QString& line : value.toString().split(QLatin1Char('\n'))) {
            add(line);
        }
    }
    return lines;
}

/// A boolean field; a hand-written string "true"/"1" is accepted as well.
[[nodiscard]] inline bool settingsBool(const QJsonObject& values,
                                       const char* key, bool fallback)
{
    const QJsonValue value = values.value(QLatin1String(key));
    if (value.isBool()) {
        return value.toBool();
    }
    if (value.isString()) {
        const QString text = value.toString().trimmed();
        if (text.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0
            || text == QLatin1String("1")) {
            return true;
        }
        if (text.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0
            || text == QLatin1String("0")) {
            return false;
        }
    }
    return fallback;
}

/// An integer field; out-of-range or non-numeric text falls back.
[[nodiscard]] inline int settingsInt(const QJsonObject& values, const char* key,
                                     int fallback)
{
    const QJsonValue value = values.value(QLatin1String(key));
    if (value.isDouble()) {
        return value.toInt(fallback);
    }
    if (value.isString()) {
        bool ok = false;
        const int parsed = value.toString().trimmed().toInt(&ok);
        if (ok) {
            return parsed;
        }
    }
    return fallback;
}

/// Splits a command line the way QProcess and shells do: quoted arguments
/// stay one argument, so a path with spaces survives.
[[nodiscard]] inline QStringList splitCommandLine(const QString& line)
{
    return QProcess::splitCommand(line.trimmed());
}

}  // namespace LightCpp::Plugins::Support
