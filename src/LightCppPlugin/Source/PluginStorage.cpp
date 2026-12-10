#include "LightCpp/Plugin/PluginStorage.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

namespace LightCpp::Plugin {

PluginStorage::PluginStorage(QString root, QString pluginId)
    : root_(std::move(root)), id_(sanitizeId(pluginId))
{
}

QString PluginStorage::sanitizeId(const QString& pluginId)
{
    QString id;
    id.reserve(pluginId.size());
    for (const QChar c : pluginId.trimmed().toLower()) {
        if ((c >= QLatin1Char('a') && c <= QLatin1Char('z'))
            || (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
            || c == QLatin1Char('-') || c == QLatin1Char('_')) {
            id.append(c);
        } else if (!id.isEmpty() && !id.endsWith(QLatin1Char('-'))) {
            // Fold runs of separators ("Qt/C++" -> "qt-c") instead of
            // turning every slash into a dash.
            id.append(QLatin1Char('-'));
        }
    }
    while (id.endsWith(QLatin1Char('-'))) {
        id.chop(1);
    }
    return id;
}

QString PluginStorage::directory() const
{
    if (!isValid()) {
        return {};
    }
    return QDir(root_).filePath(id_);
}

bool PluginStorage::ensure(QString* error) const
{
    if (!isValid()) {
        if (error != nullptr) {
            *error = QStringLiteral("plugin storage has no root or no id");
        }
        return false;
    }
    const QString dir = directory();
    if (QDir().mkpath(dir)) {
        return true;
    }
    if (error != nullptr) {
        *error = QStringLiteral("cannot create %1")
                     .arg(QDir::toNativeSeparators(dir));
    }
    return false;
}

QString PluginStorage::filePath(const QString& name) const
{
    if (!isValid() || name.isEmpty()) {
        return {};
    }
    // A plugin may name a nested file ("cache/index.json") but never escape
    // its folder: absolute paths and ".." are rejected outright instead of
    // being silently rewritten, so a buggy plugin gets a clear failure.
    if (QDir::isAbsolutePath(name) || name.contains(QLatin1Char('\\'))) {
        return {};
    }
    for (const QString& part : name.split(QLatin1Char('/'), Qt::KeepEmptyParts)) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) {
            return {};
        }
    }
    return QDir(directory()).filePath(name);
}

QJsonObject PluginStorage::readJson(const QString& name, QString* error) const
{
    const QString path = filePath(name);
    if (path.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("invalid storage file name: %1").arg(name);
        }
        return {};
    }
    QFile file(path);
    if (!file.exists()) {
        return {};  // "never saved" and "empty" are the same answer here
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot read %1: %2")
                         .arg(QDir::toNativeSeparators(path),
                              file.errorString());
        }
        return {};
    }
    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error != nullptr) {
            *error = QStringLiteral("%1: %2")
                         .arg(QDir::toNativeSeparators(path),
                              parseError.errorString());
        }
        return {};
    }
    return document.object();
}

bool PluginStorage::writeJson(const QString& name, const QJsonObject& object,
                              QString* error) const
{
    const QString path = filePath(name);
    if (path.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("invalid storage file name: %1").arg(name);
        }
        return false;
    }
    if (!ensure(error)) {
        return false;
    }
    // Nested names need their own parent directory.
    const QString parent = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(parent)) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot create %1")
                         .arg(QDir::toNativeSeparators(parent));
        }
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot write %1: %2")
                         .arg(QDir::toNativeSeparators(path),
                              file.errorString());
        }
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot commit %1: %2")
                         .arg(QDir::toNativeSeparators(path),
                              file.errorString());
        }
        return false;
    }
    return true;
}

QStringList PluginStorage::files() const
{
    const QDir dir(directory());
    if (!dir.exists()) {
        return {};
    }
    QStringList found;
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& entry : entries) {
        found.append(entry.fileName());
    }
    return found;
}

bool PluginStorage::removeAll(QString* error) const
{
    const QString dir = directory();
    if (dir.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("plugin storage has no root or no id");
        }
        return false;
    }
    QDir target(dir);
    if (!target.exists()) {
        return true;
    }
    if (target.removeRecursively()) {
        return true;
    }
    if (error != nullptr) {
        *error = QStringLiteral("cannot remove %1")
                     .arg(QDir::toNativeSeparators(dir));
    }
    return false;
}

}  // namespace LightCpp::Plugin
