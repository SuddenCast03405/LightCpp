#include "LightCpp/Plugin/ToolchainLocator.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace LightCpp::Plugin::ToolchainLocator {
namespace {

QString cachedHostBin;
QStringList cachedNames;
bool hostBinResolved = false;

/// Return a compiler directory only when it actually contains one of the
/// caller-supplied executables. This avoids treating an arbitrary PATH entry
/// as an MSYS2 root.
QString compilerBinIfPresent(const QString& bin, const QStringList& names)
{
    if (bin.isEmpty()) {
        return {};
    }
    for (const QString& name : names) {
        const QFileInfo info(QDir(bin).filePath(name));
        if (info.isFile() && info.isExecutable()) {
            return QDir(bin).absolutePath();
        }
    }
    return {};
}

/// Probe standard MSYS2 sub-environments under a discovered installation
/// root. The root itself comes from environment, bash on PATH, or mounted
/// drives; no drive letter or user-specific directory is embedded here.
QString msys2BinFromRoot(const QString& root, const QStringList& names)
{
    if (root.isEmpty()) {
        return {};
    }
    for (const QString& relative : candidateBinDirectories(root)) {
        const QString found =
            compilerBinIfPresent(QDir(root).filePath(relative), names);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

}  // namespace

QStringList candidateBinDirectories(const QString& root)
{
    Q_UNUSED(root);
    return {QStringLiteral("ucrt64/bin"), QStringLiteral("mingw64/bin"),
            QStringLiteral("clang64/bin"), QStringLiteral("mingw32/bin"),
            QStringLiteral("clang32/bin"), QStringLiteral("bin")};
}

QString findInBin(const QString& bin, const QStringList& fileNames)
{
    if (bin.isEmpty()) {
        return {};
    }
    for (const QString& name : fileNames) {
        const QString path = QDir(bin).filePath(name);
        const QFileInfo info(path);
        if (info.isFile() && info.isExecutable()) {
            return path;
        }
    }
    return {};
}

QString locateTool(const QString& bin, const QStringList& fileNames)
{
    const QString local = findInBin(bin, fileNames);
    if (!local.isEmpty()) {
        return local;
    }
    for (const QString& name : fileNames) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

bool directoryHasAny(const QString& dir, const QStringList& fileNames)
{
    return !compilerBinIfPresent(dir, fileNames).isEmpty();
}

QString firstWithTool(const QStringList& candidates,
                      const std::function<bool(const QString&)>& hasTool)
{
    if (!hasTool) {
        return {};
    }
    for (const QString& candidate : candidates) {
        if (candidate.isEmpty() || !hasTool(candidate)) {
            continue;
        }
        return candidate;
    }
    return {};
}

QString hostBin(const QStringList& compilerFileNames)
{
    // The result is cached per process, but the request includes the file
    // names: a different list must not reuse the previous answer.
    if (hostBinResolved && cachedNames == compilerFileNames) {
        return cachedHostBin;
    }

    QString resolved;
    const QString prefix = qEnvironmentVariable("MINGW_PREFIX");
    if (!prefix.isEmpty()) {
        resolved = compilerBinIfPresent(prefix, compilerFileNames);
        if (resolved.isEmpty()) {
            resolved = compilerBinIfPresent(
                QDir(prefix).filePath(QStringLiteral("bin")), compilerFileNames);
        }
    }

    if (resolved.isEmpty()) {
        resolved = msys2BinFromRoot(qEnvironmentVariable("MSYS2_ROOT"),
                                    compilerFileNames);
    }

    if (resolved.isEmpty()) {
        // If an MSYS2 shell is on PATH but its UCRT64 compiler directory is
        // not, infer the installation root from <root>/usr/bin/bash.
        QString bash = QStandardPaths::findExecutable(QStringLiteral("bash.exe"));
        if (bash.isEmpty()) {
            bash = QStandardPaths::findExecutable(QStringLiteral("bash"));
        }
        if (!bash.isEmpty()) {
            QDir root(QFileInfo(bash).absolutePath());
            if (root.dirName().compare(QLatin1String("bin"),
                                       Qt::CaseInsensitive) == 0
                && root.cdUp()
                && root.dirName().compare(QLatin1String("usr"),
                                          Qt::CaseInsensitive) == 0
                && root.cdUp()) {
                resolved = msys2BinFromRoot(root.absolutePath(),
                                            compilerFileNames);
            }
        }
    }

#ifdef Q_OS_WIN
    if (resolved.isEmpty()) {
        // Search the standard MSYS2 folder names on mounted drives rather
        // than assuming it was installed on C: or E:.
        for (const QFileInfo& drive : QDir::drives()) {
            for (const QString& name : {QStringLiteral("msys64"),
                                        QStringLiteral("msys32")}) {
                resolved = msys2BinFromRoot(
                    QDir(drive.absoluteFilePath()).filePath(name),
                    compilerFileNames);
                if (!resolved.isEmpty()) {
                    break;
                }
            }
            if (!resolved.isEmpty()) {
                break;
            }
        }
    }
#endif

    if (resolved.isEmpty()) {
        for (const QString& name : compilerFileNames) {
            const QString found = QStandardPaths::findExecutable(name);
            if (!found.isEmpty()) {
                resolved = QFileInfo(found).absolutePath();
                break;
            }
        }
    }

    cachedHostBin = resolved;
    cachedNames = compilerFileNames;
    hostBinResolved = true;
    return resolved;
}

void resetHostBinCache()
{
    hostBinResolved = false;
    cachedHostBin.clear();
    cachedNames.clear();
}

}  // namespace LightCpp::Plugin::ToolchainLocator
