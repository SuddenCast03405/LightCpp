#include "LanguageSchemaSupport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>

namespace LightCpp::Plugins::Basics {

namespace {

QString absoluteLocal(const QString& path, const QString& base)
{
    const QFileInfo info(path);
    if (info.isAbsolute()) {
        return QDir::cleanPath(path);
    }
    return QDir::cleanPath(QDir(base).filePath(path));
}

bool globMatches(const QString& glob, const QString& fileName)
{
    const QRegularExpression re(
        QRegularExpression::wildcardToRegularExpression(glob),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(fileName).hasMatch();
}

QString conventionalSchema(const QString& filePath, const QString& projectRoot)
{
    const QFileInfo info(filePath);
    const QString stem = info.completeBaseName();
    const QStringList candidates = {
        info.absoluteDir().filePath(stem + QStringLiteral(".schema.json")),
        info.absoluteDir().filePath(stem + QStringLiteral(".schema.yaml")),
        QDir(projectRoot).filePath(QStringLiteral("schemas/") + stem
                                   + QStringLiteral(".schema.json")),
        QDir(projectRoot).filePath(QStringLiteral("schemas/") + stem
                                   + QStringLiteral(".schema.yaml")),
    };
    for (const QString& candidate : candidates) {
        if (QFileInfo(candidate).isFile()) {
            return QDir::cleanPath(candidate);
        }
    }
    return {};
}

/// `json.schemas` is an array of {fileMatch, url}; `yaml.schemas` is an
/// object mapping url to a list of globs. Both are read here so the caller
/// does not need to know which server it is feeding.
SchemaBinding bindingFromSettings(const QString& filePath,
                                  const QString& projectRoot,
                                  const QString& languageId)
{
    const QString settingsPath =
        QDir(projectRoot).filePath(QStringLiteral(".vscode/settings.json"));
    QFile file(settingsPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonObject root =
        QJsonDocument::fromJson(file.readAll()).object();
    if (root.isEmpty()) {
        return {};
    }
    const QString fileName = QFileInfo(filePath).fileName();
    const QString base = projectRoot;

    if (languageId == QLatin1String("json")) {
        const QJsonArray schemas =
            root.value(QStringLiteral("json.schemas")).toArray();
        for (const QJsonValue& value : schemas) {
            const QJsonObject entry = value.toObject();
            const QString url = entry.value(QStringLiteral("url")).toString();
            if (url.isEmpty()) {
                continue;
            }
            for (const QJsonValue& match :
                 entry.value(QStringLiteral("fileMatch")).toArray()) {
                if (globMatches(match.toString(), fileName)) {
                    return {absoluteLocal(url, base), QStringLiteral("settings")};
                }
            }
        }
    } else if (languageId == QLatin1String("yaml")) {
        const QJsonObject schemas =
            root.value(QStringLiteral("yaml.schemas")).toObject();
        for (auto it = schemas.begin(); it != schemas.end(); ++it) {
            for (const QJsonValue& glob : it.value().toArray()) {
                if (globMatches(glob.toString(), fileName)) {
                    return {absoluteLocal(it.key(), base),
                            QStringLiteral("settings")};
                }
            }
        }
    }
    return {};
}

}  // namespace

SchemaBinding findSchema(const QString& filePath, const QString& projectRoot,
                         const QString& languageId)
{
    if (filePath.isEmpty()) {
        return {};
    }
    const SchemaBinding configured =
        bindingFromSettings(filePath, projectRoot, languageId);
    if (configured.isValid()) {
        return configured;
    }
    const QString conventional = conventionalSchema(filePath, projectRoot);
    if (!conventional.isEmpty()) {
        return {conventional, QStringLiteral("conventional")};
    }
    return {};
}

QJsonObject schemaSettings(const QString& filePath, const QString& projectRoot,
                           const QString& languageId)
{
    const SchemaBinding binding = findSchema(filePath, projectRoot, languageId);
    if (!binding.isValid()) {
        return {};
    }
    QJsonObject settings;
    if (languageId == QLatin1String("json")) {
        QJsonObject entry;
        entry.insert(QStringLiteral("fileMatch"),
                     QJsonArray{QFileInfo(filePath).fileName()});
        entry.insert(QStringLiteral("url"), binding.schema);
        QJsonObject json;
        json.insert(QStringLiteral("schemas"), QJsonArray{entry});
        json.insert(QStringLiteral("validate"), QJsonObject{
                                                     {QStringLiteral("enable"),
                                                      true}});
        settings.insert(QStringLiteral("json"), json);
    } else if (languageId == QLatin1String("yaml")) {
        QJsonObject yaml;
        yaml.insert(QStringLiteral("schemas"),
                    QJsonObject{{binding.schema,
                                 QJsonArray{QStringLiteral("*.yaml"),
                                            QStringLiteral("*.yml")}}});
        yaml.insert(QStringLiteral("validate"), true);
        settings.insert(QStringLiteral("yaml"), yaml);
    }
    return settings;
}

}  // namespace LightCpp::Plugins::Basics
