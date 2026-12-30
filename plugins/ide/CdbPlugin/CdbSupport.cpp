#include "CdbSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStandardPaths>

namespace LightCpp::Plugin::Cdb {

SymbolConfig symbolConfigFor(const QString& binary)
{
    SymbolConfig config;
    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString existing = environment.value(QStringLiteral("_NT_SYMBOL_PATH"));
    for (const QString& entry : existing.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        if (entry.startsWith(QLatin1String("srv*"), Qt::CaseInsensitive)) {
            config.symbolServer = entry;
        } else {
            config.localPaths.append(entry);
        }
    }
    const QFileInfo info(binary);
    if (!binary.isEmpty() && info.absoluteDir().exists()) {
        config.localPaths.append(info.absolutePath());
    }
    const QString localAppData = environment.value(QStringLiteral("LOCALAPPDATA"));
    if (!localAppData.isEmpty()) {
        config.cacheDirectory = QDir(localAppData).filePath(QStringLiteral("LightCpp/Symbols"));
        config.symbolServer =
            config.symbolServer.arg(config.cacheDirectory);
    } else {
        config.symbolServer = config.symbolServer.arg(QStringLiteral("C:/Symbols"));
    }
    config.useMicrosoftServer = true;
    return config;
}

QStringList pdbFilesFor(const QString& binary)
{
    QStringList files;
    const QFileInfo info(binary);
    const QDir directory = info.absoluteDir();
    if (!directory.exists()) {
        return files;
    }
    const QStringList candidates =
        directory.entryList({info.completeBaseName() + QStringLiteral("*.pdb"),
                             QStringLiteral("*.pdb")},
                            QDir::Files);
    for (const QString& name : candidates) {
        files.append(directory.filePath(name));
    }
    files.removeDuplicates();
    return files;
}

QStringList symbolCommands(const SymbolConfig& config)
{
    QStringList paths = config.localPaths;
    if (config.useMicrosoftServer && !config.symbolServer.isEmpty()) {
        paths.append(config.symbolServer);
    }
    return {QStringLiteral(".sympath %1").arg(paths.join(QLatin1Char(';'))),
            QStringLiteral(".reload")};
}

QStringList dumpAnalysisCommand(const QString& dumpPath, const QString& binary)
{
    if (dumpPath.isEmpty()) {
        return {};
    }
    QStringList arguments;
    if (!binary.isEmpty()) {
        arguments << QStringLiteral("-z") << dumpPath << QStringLiteral("-c")
                  << QStringLiteral("!analyze -v; kv; q")
                  << QStringLiteral("-y") << QFileInfo(binary).absolutePath();
    } else {
        arguments << QStringLiteral("-z") << dumpPath << QStringLiteral("-c")
                  << QStringLiteral("!analyze -v; kv; q");
    }
    return arguments;
}

QString findVcvars()
{
    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString vcInstall = environment.value(QStringLiteral("VCINSTALLDIR"));
    if (!vcInstall.isEmpty()) {
        const QString candidate = QDir(vcInstall).filePath(
            QStringLiteral("Auxiliary/Build/vcvars64.bat"));
        if (QFileInfo::exists(candidate)) {
            return candidate;
        }
    }
    for (const QString& root :
         {QStringLiteral("C:/Program Files/Microsoft Visual Studio/2022"),
          QStringLiteral("C:/Program Files (x86)/Microsoft Visual Studio/2019")}) {
        const QDir base(root);
        for (const QString& edition :
             base.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString candidate = base.filePath(
                edition + QStringLiteral("/VC/Auxiliary/Build/vcvars64.bat"));
            if (QFileInfo::exists(candidate)) {
                return candidate;
            }
        }
    }
    return {};
}

}  // namespace LightCpp::Plugin::Cdb
