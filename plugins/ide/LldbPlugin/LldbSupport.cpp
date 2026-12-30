#include "LldbSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QStandardPaths>

namespace LightCpp::Plugin::Lldb {

QString findLldbDap()
{
    for (const QString& name :
         {QStringLiteral("lldb-dap"), QStringLiteral("lldb-vscode")}) {
        const QString path = QStandardPaths::findExecutable(name);
        if (!path.isEmpty()) {
            return path;
        }
    }
    return {};
}

QJsonObject toDapArguments(const LldbLaunchRequest& request)
{
    QJsonObject arguments;
    if (!request.program.isEmpty()) {
        arguments.insert(QStringLiteral("program"), request.program);
    }
    if (!request.arguments.isEmpty()) {
        arguments.insert(QStringLiteral("args"),
                         QJsonArray::fromStringList(request.arguments));
    }
    arguments.insert(QStringLiteral("cwd"),
                     request.workingDirectory.isEmpty()
                         ? QDir::currentPath()
                         : request.workingDirectory);
    arguments.insert(QStringLiteral("stopOnEntry"), request.stopOnEntry);
    if (!request.sourceMap.isEmpty()) {
        arguments.insert(QStringLiteral("sourceMap"),
                         QJsonArray::fromStringList(request.sourceMap));
    }
    if (!request.initCommands.isEmpty()) {
        arguments.insert(QStringLiteral("initCommands"),
                         QJsonArray::fromStringList(request.initCommands));
    }
    if (!request.remoteHostPort.isEmpty()) {
        arguments.insert(QStringLiteral("request"),
                         QStringLiteral("attach"));
        arguments.insert(QStringLiteral("connect"),
                         QJsonObject{{QStringLiteral("host"),
                                      request.remoteHostPort.section(
                                          QLatin1Char(':'), 0, 0)},
                                     {QStringLiteral("port"),
                                      request.remoteHostPort.section(
                                          QLatin1Char(':'), 1, 1).toInt()}});
    } else if (request.attachPid > 0) {
        arguments.insert(QStringLiteral("request"), QStringLiteral("attach"));
        arguments.insert(QStringLiteral("pid"), request.attachPid);
    } else {
        arguments.insert(QStringLiteral("request"), QStringLiteral("launch"));
    }
    return arguments;
}

QStringList symbolFilesFor(const QString& binary)
{
    QStringList files;
    const QFileInfo info(binary);
    const QString base = info.absolutePath() + QLatin1Char('/') + info.fileName();
    const QString dSYM = base + QStringLiteral(".dSYM");
    if (QFileInfo::exists(dSYM)) {
        files.append(dSYM);
    }
    for (const QString& candidate :
         {base + QStringLiteral(".debug"), info.absolutePath()
              + QLatin1Char('/') + QStringLiteral(".debug/") + info.fileName()
              + QStringLiteral(".debug")}) {
        if (QFileInfo::exists(candidate)) {
            files.append(candidate);
        }
    }
    for (const QString& root : {QStringLiteral("/usr/lib/debug")}) {
        const QString candidate = root + base + QStringLiteral(".debug");
        if (QFileInfo::exists(candidate)) {
            files.append(candidate);
        }
    }
    return files;
}

QStringList pythonFormatterCommands(const QString& scriptPath)
{
    if (scriptPath.isEmpty()) {
        return {};
    }
    return {QStringLiteral("command script import \"%1\"").arg(scriptPath)};
}

}  // namespace LightCpp::Plugin::Lldb
