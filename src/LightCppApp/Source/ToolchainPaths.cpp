#include "LightCpp/App/ToolchainPaths.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace LightCpp::App::ToolchainPaths {
namespace {

/// Return a compiler directory only when it actually contains a host
/// compiler. This avoids treating an arbitrary PATH entry as an MSYS2 root.
QString compilerBinIfPresent(const QString& bin)
{
    if (bin.isEmpty()) {
        return {};
    }
    for (const QString& name : {QStringLiteral("g++"),
                                QStringLiteral("g++.exe"),
                                QStringLiteral("clang++"),
                                QStringLiteral("clang++.exe")}) {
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
QString msys2BinFromRoot(const QString& root)
{
    if (root.isEmpty()) {
        return {};
    }
    for (const QString& relative : {
             QStringLiteral("ucrt64/bin"), QStringLiteral("mingw64/bin"),
             QStringLiteral("clang64/bin"), QStringLiteral("mingw32/bin"),
             QStringLiteral("clang32/bin"), QStringLiteral("bin")}) {
        const QString found =
            compilerBinIfPresent(QDir(root).filePath(relative));
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

/// A tool: the copy in the compiler bin directory first, then PATH.
/// Check both Unix names and Windows .exe names without assuming the host.
QString toolPath(const QStringList& names)
{
    const QString bin = mingwBin();
    for (const QString& name : names) {
        if (!bin.isEmpty()) {
            const QString local = QDir(bin).filePath(name);
            const QFileInfo localInfo(local);
            if (localInfo.isFile() && localInfo.isExecutable()) {
                return local;
            }
        }
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

}  // namespace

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

QString mingwBin()
{
    static const QString resolved = [] {
        const QString prefix = qEnvironmentVariable("MINGW_PREFIX");
        if (!prefix.isEmpty()) {
            if (const QString bin = compilerBinIfPresent(prefix);
                !bin.isEmpty()) {
                return bin;
            }
            if (const QString bin = compilerBinIfPresent(
                    QDir(prefix).filePath(QStringLiteral("bin")));
                !bin.isEmpty()) {
                return bin;
            }
        }

        if (const QString bin = msys2BinFromRoot(
                qEnvironmentVariable("MSYS2_ROOT")); !bin.isEmpty()) {
            return bin;
        }

        // MSYS2 is a Windows installation: infer its root from
        // <root>/usr/bin/bash.exe only there. A POSIX host's /usr/bin/bash
        // would walk up to "/" and msys2BinFromRoot("/") finds /bin (the
        // system /usr/bin), reporting the whole system directory as if it
        // were an MSYS2 prefix — that is where a starter kit's "/bin/gmake"
        // and friends came from (F7).
#ifdef Q_OS_WIN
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
                if (const QString bin = msys2BinFromRoot(root.absolutePath());
                    !bin.isEmpty()) {
                    return bin;
                }
            }
        }
#endif

#ifdef Q_OS_WIN
        // Search the standard MSYS2 folder names on mounted drives rather
        // than assuming it was installed on C: or E:.
        for (const QFileInfo& drive : QDir::drives()) {
            for (const QString& name : {QStringLiteral("msys64"),
                                        QStringLiteral("msys32")}) {
                if (const QString bin = msys2BinFromRoot(
                        QDir(drive.absoluteFilePath()).filePath(name));
                    !bin.isEmpty()) {
                    return bin;
                }
            }
        }
#endif

        QString found = QStandardPaths::findExecutable(QStringLiteral("g++"));
        if (found.isEmpty()) {
            found = QStandardPaths::findExecutable(QStringLiteral("g++.exe"));
        }
        if (found.isEmpty()) {
            found = QStandardPaths::findExecutable(QStringLiteral("clang++"));
        }
        if (found.isEmpty()) {
            found = QStandardPaths::findExecutable(QStringLiteral("clang++.exe"));
        }
        return found.isEmpty() ? QString() : QFileInfo(found).absolutePath();
    }();
    return resolved;
}

QString clangdPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("clangd"), QStringLiteral("clangd.exe")});
    return resolved;
}

QString clangFormatPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("clang-format"), QStringLiteral("clang-format.exe")});
    return resolved;
}

QString gitPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("git"), QStringLiteral("git.exe")});
    return resolved;
}


QString cppcheckPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("cppcheck"), QStringLiteral("cppcheck.exe")});
    return resolved;
}

QString clangTidyPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("clang-tidy"), QStringLiteral("clang-tidy.exe")});
    return resolved;
}

QString scanBuildPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("scan-build"), QStringLiteral("scan-build.exe"),
         QStringLiteral("scan-build.bat")});
    return resolved;
}

QString pvsStudioPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("pvs-studio-analyzer"),
         QStringLiteral("pvs-studio-analyzer.exe")});
    return resolved;
}

QString coverityPath()
{
    static const QString resolved = toolPath(
        {QStringLiteral("cov-build"), QStringLiteral("cov-build.exe")});
    return resolved;
}

}  // namespace LightCpp::App::ToolchainPaths
