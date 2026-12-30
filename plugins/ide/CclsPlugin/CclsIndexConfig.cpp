#include "CclsIndexConfig.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

namespace LightCpp::Plugin::Ccls {

namespace {

QString databaseIn(const QDir& directory)
{
    const QString direct =
        directory.filePath(QStringLiteral("compile_commands.json"));
    if (QFileInfo(direct).isFile()) {
        return direct;
    }
    QStringList children = {QStringLiteral("build"), QStringLiteral("out"),
                            QStringLiteral("Build")};
    children.append(directory.entryList({QStringLiteral("cmake-build-*")},
                                        QDir::Dirs | QDir::NoDotAndDotDot));
    for (const QString& child : children) {
        const QString candidate = QDir(directory.filePath(child))
                                      .filePath(QStringLiteral("compile_commands.json"));
        if (QFileInfo(candidate).isFile()) {
            return candidate;
        }
    }
    return {};
}

}  // namespace

QString findCompilationDatabase(const QString& root)
{
    if (root.isEmpty()) {
        return {};
    }
    QFileInfo info(root);
    if (!info.isAbsolute()) {
        info = QFileInfo(QDir::current().absoluteFilePath(root));
    }
    QDir directory(info.isDir() ? info.absoluteFilePath() : info.absolutePath());
    while (directory.exists()) {
        const QString candidate = databaseIn(directory);
        if (!candidate.isEmpty()) {
            return candidate;
        }
        const QDir parent(QDir::cleanPath(directory.filePath(QStringLiteral(".."))));
        if (!parent.exists()
            || parent.absolutePath() == directory.absolutePath()) {
            break;
        }
        directory = parent;
    }
    return {};
}

QJsonObject initObject(const LanguageServerContext& context,
                       const CclsIndexSettings& settings, int hardwareThreads)
{
    QJsonObject init;

    QString database = context.projectDatabaseDirectory;
    if (database.isEmpty()) {
        const QString found = findCompilationDatabase(context.rootPath);
        if (!found.isEmpty()) {
            database = QFileInfo(found).absolutePath();
        }
    }
    if (!database.isEmpty()) {
        init.insert(QStringLiteral("compilationDatabaseDirectory"), database);
    }

    if (!settings.cacheDirectory.isEmpty()) {
        init.insert(QStringLiteral("cacheDirectory"), settings.cacheDirectory);
    }

    int threads = settings.threads;
    if (threads > 0 && hardwareThreads > 0 && threads > hardwareThreads) {
        threads = hardwareThreads;
    }
    if (threads > 0) {
        QJsonObject index;
        index.insert(QStringLiteral("threads"), threads);
        index.insert(QStringLiteral("trackDependency"),
                     settings.trackDependency);
        init.insert(QStringLiteral("index"), index);
    } else if (!settings.trackDependency) {
        QJsonObject index;
        index.insert(QStringLiteral("trackDependency"), false);
        init.insert(QStringLiteral("index"), index);
    }

    if (!settings.diagnosticsOnChange) {
        QJsonObject diagnostics;
        diagnostics.insert(QStringLiteral("onChange"), false);
        init.insert(QStringLiteral("diagnostics"), diagnostics);
    }

    if (!context.toolchainArguments.isEmpty()) {
        QJsonObject clang;
        QJsonArray extra;
        for (const QString& argument : context.toolchainArguments) {
            extra.append(argument);
        }
        clang.insert(QStringLiteral("extraArgs"), extra);
        init.insert(QStringLiteral("clang"), clang);
    }
    return init;
}

QString initArgument(const LanguageServerContext& context,
                     const CclsIndexSettings& settings, int hardwareThreads)
{
    const QJsonObject init = initObject(context, settings, hardwareThreads);
    if (init.isEmpty()) {
        return {};
    }
    return QString::fromUtf8(
        QJsonDocument(init).toJson(QJsonDocument::Compact));
}

IndexProgress parseIndexProgress(const QJsonObject& params)
{
    IndexProgress progress;
    if (params.isEmpty()) {
        return progress;
    }
    progress.valid = true;
    progress.title = params.value(QStringLiteral("title")).toString();
    progress.message = params.value(QStringLiteral("message")).toString();
    progress.done = params.value(QStringLiteral("done")).toBool(false);
    const QJsonValue percentage = params.value(QStringLiteral("percentage"));
    if (percentage.isDouble()) {
        progress.percentage = qBound(0, percentage.toInt(), 100);
    }
    return progress;
}

QString statusText(const IndexProgress& progress)
{
    if (!progress.valid) {
        return {};
    }
    QString text = progress.title.isEmpty() ? QStringLiteral("ccls")
                                            : progress.title;
    if (!progress.message.isEmpty()) {
        text += QStringLiteral(": ") + progress.message;
    }
    if (progress.percentage >= 0) {
        text += QStringLiteral(" %1%").arg(progress.percentage);
    }
    if (progress.done) {
        text += QStringLiteral(" (done)");
    }
    return text;
}

QString backendDescription(const QString& program,
                           const CclsIndexSettings& settings,
                           const QString& databaseDirectory)
{
    QStringList parts;
    parts.append(program.isEmpty() ? QStringLiteral("ccls (not found)")
                                   : QFileInfo(program).fileName());
    if (settings.threads > 0) {
        parts.append(QStringLiteral("%1 thread(s)").arg(settings.threads));
    }
    parts.append(settings.cacheDirectory.isEmpty()
                     ? QStringLiteral("cache: .ccls-cache")
                     : QStringLiteral("cache: ") + settings.cacheDirectory);
    parts.append(databaseDirectory.isEmpty()
                     ? QStringLiteral("no compile_commands.json")
                     : QStringLiteral("db: ") + databaseDirectory);
    return parts.join(QStringLiteral(" / "));
}

}  // namespace LightCpp::Plugin::Ccls
