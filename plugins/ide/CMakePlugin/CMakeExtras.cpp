#include "CMakeExtras.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QDateTime>

#include <functional>
#include <QSet>

namespace LightCpp::Plugin::CMakeBackend {

namespace {

void mergeInto(CMakePreset& target, const QJsonObject& object)
{
    if (target.name.isEmpty()) {
        target.name = object.value(QStringLiteral("name")).toString();
    }
    if (object.contains(QStringLiteral("displayName"))) {
        target.displayName =
            object.value(QStringLiteral("displayName")).toString();
    }
    if (object.contains(QStringLiteral("description"))) {
        target.description =
            object.value(QStringLiteral("description")).toString();
    }
    if (object.contains(QStringLiteral("generator"))) {
        target.generator = object.value(QStringLiteral("generator")).toString();
    }
    if (object.contains(QStringLiteral("binaryDir"))) {
        target.binaryDir = object.value(QStringLiteral("binaryDir")).toString();
    }
    if (object.contains(QStringLiteral("configurePreset"))) {
        target.configurePreset =
            object.value(QStringLiteral("configurePreset")).toString();
    }
    if (object.contains(QStringLiteral("configuration"))) {
        target.configuration =
            object.value(QStringLiteral("configuration")).toString();
    }
    if (object.contains(QStringLiteral("hidden"))) {
        target.hidden = object.value(QStringLiteral("hidden")).toBool(false);
    }
    const QJsonObject cache =
        object.value(QStringLiteral("cacheVariables")).toObject();
    for (auto it = cache.begin(); it != cache.end(); ++it) {
        const QJsonValue value = it.value();
        const QString text = value.isObject()
                                 ? value.toObject()
                                       .value(QStringLiteral("value"))
                                       .toString()
                                 : value.toString();
        target.cacheVariables.insert(it.key(), text);
    }
    const QJsonObject environment =
        object.value(QStringLiteral("environment")).toObject();
    for (auto it = environment.begin(); it != environment.end(); ++it) {
        target.environment.insert(it.key(), it.value().toString());
    }
}

QString lineEndingOf(const QString& text)
{
    return text.contains(QLatin1String("\r\n")) ? QStringLiteral("\r\n")
                                                : QStringLiteral("\n");
}

}  // namespace

QVector<CMakePreset> readPresets(const QString& sourceDir, const QString& kind)
{
    QVector<CMakePreset> presets;
    QFile file(QDir(sourceDir).filePath(QStringLiteral("CMakePresets.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        return presets;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonArray array = root.value(kind).toArray();
    QMap<QString, QJsonObject> byName;
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        const QString name = object.value(QStringLiteral("name")).toString();
        if (!name.isEmpty()) {
            byName.insert(name, object);
        }
    }

    const std::function<CMakePreset(const QString&, QSet<QString>&)> resolve =
        [&](const QString& name, QSet<QString>& stack) -> CMakePreset {
        CMakePreset preset;
        if (!byName.contains(name) || stack.contains(name)) {
            return preset;
        }
        stack.insert(name);
        const QJsonObject object = byName.value(name);
        preset.name = name;
        const QString inherits =
            object.value(QStringLiteral("inherits")).toString();
        if (!inherits.isEmpty()) {
            preset = resolve(inherits, stack);
            preset.name = name;
        }
        mergeInto(preset, object);
        stack.remove(name);
        return preset;
    };

    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        const QString name = object.value(QStringLiteral("name")).toString();
        if (name.isEmpty()) {
            continue;
        }
        QSet<QString> stack;
        presets.append(resolve(name, stack));
    }
    return presets;
}

CMakePreset findPreset(const QString& sourceDir, const QString& kind,
                       const QString& name)
{
    for (const CMakePreset& preset : readPresets(sourceDir, kind)) {
        if (preset.name == name) {
            return preset;
        }
    }
    return {};
}

QVector<CMakeCacheEntry> readCache(const QString& buildTree)
{
    QVector<CMakeCacheEntry> entries;
    QFile file(QDir(buildTree).filePath(QStringLiteral("CMakeCache.txt")));
    if (!file.open(QIODevice::ReadOnly)) {
        return entries;
    }
    QString help;
    bool pendingAdvanced = false;
    for (const QString& raw :
         QString::fromLocal8Bit(file.readAll()).split(QLatin1Char('\n'))) {
        const QString line = raw.endsWith(QLatin1Char('\r'))
                                 ? raw.left(raw.size() - 1)
                                 : raw;
        if (line.startsWith(QLatin1String("//"))) {
            const QString text = line.mid(2).trimmed();
            if (text == QLatin1String("ADVANCED")) {
                pendingAdvanced = true;
            } else {
                help = text;
            }
            continue;
        }
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int colon = line.indexOf(QLatin1Char(':'));
        const int equals = line.indexOf(QLatin1Char('='), colon + 1);
        if (colon <= 0 || equals < 0) {
            continue;
        }
        CMakeCacheEntry entry;
        entry.key = line.left(colon);
        entry.type = line.mid(colon + 1, equals - colon - 1);
        entry.value = line.mid(equals + 1);
        entry.help = help;
        entry.advanced = pendingAdvanced;
        entries.append(entry);
        help.clear();
        pendingAdvanced = false;
    }
    return entries;
}

CMakeCacheEntry readCacheEntry(const QString& buildTree, const QString& key)
{
    for (const CMakeCacheEntry& entry : readCache(buildTree)) {
        if (entry.key == key) {
            return entry;
        }
    }
    return {};
}

bool writeCacheValue(const QString& buildTree, const QString& key,
                     const QString& value, QString* error)
{
    const QString path = QDir(buildTree).filePath(QStringLiteral("CMakeCache.txt"));
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot read %1").arg(path);
        }
        return false;
    }
    const QString text = QString::fromLocal8Bit(input.readAll());
    input.close();
    const QString newline = lineEndingOf(text);
    QStringList lines = text.split(QLatin1Char('\n'));
    bool replaced = false;
    for (QString& raw : lines) {
        QString line = raw.endsWith(QLatin1Char('\r')) ? raw.chopped(1) : raw;
        if (line.startsWith(key + QLatin1Char(':'))) {
            const int equals = line.indexOf(QLatin1Char('='));
            if (equals > 0) {
                line = line.left(equals + 1) + value;
                raw = line;
                replaced = true;
            }
        }
    }
    if (!replaced) {
        lines.append(key + QStringLiteral(":STRING=") + value);
    }
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot write %1").arg(path);
        }
        return false;
    }
    output.write(lines.join(newline).toLocal8Bit());
    if (!output.commit()) {
        if (error != nullptr) {
            *error = output.errorString();
        }
        return false;
    }
    return true;
}

QVector<CMakeTargetInfo> readCodemodelTargets(const QString& buildTree)
{
    QVector<CMakeTargetInfo> targets;
    const QDir reply(QDir(buildTree).filePath(
        QStringLiteral(".cmake/api/v1/reply")));
    if (!reply.exists()) {
        return targets;
    }
    QString newest;
    QDateTime newestTime;
    for (const QString& name :
         reply.entryList({QStringLiteral("codemodel-v2-*.json")}, QDir::Files)) {
        const QFileInfo info(reply.filePath(name));
        if (newest.isEmpty() || info.lastModified() > newestTime) {
            newest = info.absoluteFilePath();
            newestTime = info.lastModified();
        }
    }
    if (newest.isEmpty()) {
        return targets;
    }
    QFile codemodel(newest);
    if (!codemodel.open(QIODevice::ReadOnly)) {
        return targets;
    }
    const QJsonObject root =
        QJsonDocument::fromJson(codemodel.readAll()).object();
    const QJsonArray configurations =
        root.value(QStringLiteral("configurations")).toArray();
    for (const QJsonValue& configurationValue : configurations) {
        const QJsonArray modelTargets =
            configurationValue.toObject()
                .value(QStringLiteral("targets"))
                .toArray();
        for (const QJsonValue& reference : modelTargets) {
            const QString jsonFile =
                reference.toObject().value(QStringLiteral("jsonFile")).toString();
            QFile targetFile(reply.filePath(jsonFile));
            if (!targetFile.open(QIODevice::ReadOnly)) {
                continue;
            }
            const QJsonObject object =
                QJsonDocument::fromJson(targetFile.readAll()).object();
            CMakeTargetInfo info;
            info.name = object.value(QStringLiteral("name")).toString();
            info.type = object.value(QStringLiteral("type")).toString();
            info.sourceDirectory =
                object.value(QStringLiteral("sourceDirectory")).toString();
            for (const QJsonValue& artifact :
                 object.value(QStringLiteral("artifacts")).toArray()) {
                const QString artifactPath =
                    artifact.toObject().value(QStringLiteral("path")).toString();
                if (!artifactPath.isEmpty()) {
                    info.artifacts.append(artifactPath);
                }
            }
            if (!info.name.isEmpty()) {
                targets.append(info);
            }
        }
    }
    return targets;
}

QList<BuildStep> packageStepsFor(const QString& buildTree,
                                 const QString& generator,
                                 const QString& packageDirectory,
                                 const QString& configuration)
{
    BuildStep step;
    step.program = QStringLiteral("cpack");
    step.workingDirectory = buildTree;
    step.label = QStringLiteral("cpack (%1)").arg(configuration);
    if (!generator.trimmed().isEmpty()) {
        step.arguments << QStringLiteral("-G") << generator.trimmed();
    }
    if (!packageDirectory.trimmed().isEmpty()) {
        step.arguments << QStringLiteral("-B") << packageDirectory.trimmed();
    }
    if (!configuration.trimmed().isEmpty()) {
        step.arguments << QStringLiteral("-C") << configuration.trimmed();
    }
    return {step};
}

}  // namespace LightCpp::Plugin::CMakeBackend
