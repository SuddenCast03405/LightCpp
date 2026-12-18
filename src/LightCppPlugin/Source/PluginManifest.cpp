#include "LightCpp/Plugin/PluginManifest.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QPluginLoader>

namespace LightCpp::Plugin {

namespace {

QStringList stringList(const QJsonValue& value)
{
    QStringList out;
    if (value.isArray()) {
        const QJsonArray array = value.toArray();
        for (const QJsonValue& entry : array) {
            const QString text = entry.toString().trimmed();
            if (!text.isEmpty() && !out.contains(text)) {
                out.append(text);
            }
        }
    } else if (value.isString()) {
        // "a, b" is a common hand-written shorthand; accept it rather than
        // silently declaring no dependencies at all.
        for (const QString& part : value.toString().split(QLatin1Char(','))) {
            const QString text = part.trimmed();
            if (!text.isEmpty() && !out.contains(text)) {
                out.append(text);
            }
        }
    }
    return out;
}

/// 头部注释里的 `-- lightcpp.<key>: value`。只读文件开头 4 KB：
/// 声明放在别处的脚本按"没有声明"处理。
QHash<QString, QString> luaHeader(const QString& path)
{
    QHash<QString, QString> header;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return header;
    }
    const QString text = QString::fromUtf8(file.read(4096));
    for (const QString& rawLine : text.split(QLatin1Char('\n'))) {
        const QString line = rawLine.trimmed();
        if (!line.startsWith(QLatin1String("--"))) {
            if (!line.isEmpty()) {
                break;  // the header ends at the first real statement
            }
            continue;
        }
        const QString body = line.mid(2).trimmed();
        if (!body.startsWith(QLatin1String("lightcpp."), Qt::CaseInsensitive)) {
            continue;
        }
        const qsizetype colon = body.indexOf(QLatin1Char(':'));
        if (colon <= 0) {
            continue;
        }
        // "lightcpp." is 9 characters; the key follows it up to the colon.
        const QString key = body.mid(9, colon - 9).trimmed().toLower();
        const QString value = body.mid(colon + 1).trimmed();
        if (!key.isEmpty()) {
            header.insert(key, value);
        }
    }
    return header;
}

}  // namespace

QStringList knownPluginPermissions()
{
    return {QStringLiteral("filesystem.read"),
            QStringLiteral("filesystem.write"),
            QStringLiteral("process.execute"), QStringLiteral("network")};
}

QString pluginPermissionTitle(const QString& id)
{
    const QString key = id.trimmed().toLower();
    if (key == QLatin1String("filesystem.read")) {
        return QStringLiteral("Read external files");
    }
    if (key == QLatin1String("filesystem.write")) {
        return QStringLiteral("Write external files");
    }
    if (key == QLatin1String("process.execute")) {
        return QStringLiteral("Run external programs");
    }
    if (key == QLatin1String("network")) {
        return QStringLiteral("Access the network");
    }
    return id;
}

QString pluginPermissionDescription(const QString& id)
{
    const QString key = id.trimmed().toLower();
    if (key == QLatin1String("filesystem.read")) {
        return QStringLiteral(
            "Read any file the user can read, including files outside the "
            "opened project.");
    }
    if (key == QLatin1String("filesystem.write")) {
        return QStringLiteral(
            "Create, change or delete files on disk, including files outside "
            "the opened project.");
    }
    if (key == QLatin1String("process.execute")) {
        return QStringLiteral(
            "Start external programs or shell commands, with the same "
            "permissions as the IDE process.");
    }
    if (key == QLatin1String("network")) {
        return QStringLiteral("Send and receive data over the network.");
    }
    return QStringLiteral("Unrecognised permission requested by the plugin.");
}

bool pluginPermissionIsDangerous(const QString& id)
{
    const QString key = id.trimmed().toLower();
    // External files and programs are the two capabilities that escape the
    // IDE's own document model, so they are the ones the user must approve.
    return key == QLatin1String("filesystem.read")
           || key == QLatin1String("filesystem.write")
           || key == QLatin1String("process.execute");
}

QStringList dangerousPluginPermissions(const QStringList& permissions)
{
    QStringList out;
    for (const QString& permission : permissions) {
        if (pluginPermissionIsDangerous(permission)
            && !out.contains(permission, Qt::CaseInsensitive)) {
            out.append(permission);
        }
    }
    return out;
}

bool manifestHasPermission(const PluginManifest& manifest, const QString& id)
{
    for (const QString& permission : manifest.permissions) {
        if (permission.compare(id, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

QString fallbackPluginId(const QString& path)
{
    QString stem = QFileInfo(path).completeBaseName();
    if (stem.startsWith(QLatin1String("lib"), Qt::CaseInsensitive)) {
        stem.remove(0, 3);
    }
    if (stem.endsWith(QLatin1String("Plugin"), Qt::CaseInsensitive)) {
        stem.chop(6);
    }
    // CamelCase becomes kebab-case so "QtCppPlugin" -> "qt-cpp" and matches
    // the id a plugin would declare, instead of a squashed "qtcpp".
    QString id;
    for (qsizetype i = 0; i < stem.size(); ++i) {
        const QChar c = stem.at(i);
        const bool upper = c.isUpper();
        const bool previousIsLower =
            i > 0 && (stem.at(i - 1).isLower() || stem.at(i - 1).isDigit());
        if (upper && previousIsLower && !id.isEmpty()
            && !id.endsWith(QLatin1Char('-'))) {
            id.append(QLatin1Char('-'));
        }
        if (c.isLetterOrNumber()) {
            id.append(c.toLower());
        } else if (!id.isEmpty() && !id.endsWith(QLatin1Char('-'))) {
            id.append(QLatin1Char('-'));
        }
    }
    while (id.endsWith(QLatin1Char('-'))) {
        id.chop(1);
    }
    return id;
}

PluginManifest manifestFromMetadata(const QJsonObject& metaData)
{
    PluginManifest manifest;
    manifest.id = metaData.value(QStringLiteral("id")).toString().trimmed();
    manifest.declaredId = !manifest.id.isEmpty();
    manifest.name = metaData.value(QStringLiteral("name")).toString();
    manifest.version = metaData.value(QStringLiteral("version")).toString();
    manifest.publisher = metaData.value(QStringLiteral("publisher")).toString();
    manifest.description =
        metaData.value(QStringLiteral("description")).toString();
    manifest.dependencies =
        stringList(metaData.value(QStringLiteral("dependencies")));
    manifest.recommends =
        stringList(metaData.value(QStringLiteral("recommends")));
    manifest.capabilities =
        stringList(metaData.value(QStringLiteral("capabilities")));
    manifest.permissions =
        stringList(metaData.value(QStringLiteral("permissions")));
    return manifest;
}

PluginManifest readPluginManifest(const QString& path)
{
    const QFileInfo info(path);
    PluginManifest manifest;
    manifest.id = fallbackPluginId(path);

    if (info.suffix().compare(QLatin1String("lua"), Qt::CaseInsensitive) == 0) {
        const QHash<QString, QString> header = luaHeader(path);
        const QString id = header.value(QStringLiteral("id")).trimmed();
        if (!id.isEmpty()) {
            manifest.id = id;
            manifest.declaredId = true;
        }
        manifest.name = header.value(QStringLiteral("name"));
        manifest.dependencies =
            stringList(header.value(QStringLiteral("dependencies")));
        manifest.recommends =
            stringList(header.value(QStringLiteral("recommends")));
        manifest.capabilities =
            stringList(header.value(QStringLiteral("capabilities")));
        manifest.permissions =
            stringList(header.value(QStringLiteral("permissions")));
        return manifest;
    }

    // QPluginLoader::metaData() reads the embedded JSON without instantiating
    // the plugin, so a disabled or broken library still reports its identity
    // and its dependency list — exactly what the panel needs before it
    // decides whether to show a "missing dependency" warning.
    QPluginLoader loader(path);
    const QJsonObject metaData = loader.metaData();
    const QJsonObject object = metaData.value(QStringLiteral("MetaData")).toObject();
    PluginManifest fromJson = manifestFromMetadata(object);
    if (fromJson.declaredId) {
        manifest = fromJson;
    } else {
        // No embedded metadata at all: keep the file-name id, but still take
        // whatever fields exist so a partially annotated plugin is not
        // treated as dependency-free by accident.
        fromJson.id = manifest.id;
        manifest = fromJson;
    }
    return manifest;
}

}  // namespace LightCpp::Plugin
