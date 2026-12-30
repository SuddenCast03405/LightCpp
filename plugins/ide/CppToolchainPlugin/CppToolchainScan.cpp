#include "CppToolchainScan.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

namespace LightCpp::Plugins::CppToolchain {

namespace {

/// Run `program args...` and return stdout+stderr, or empty when it did not
/// start or did not finish in time. The timeout is deliberately short: a
/// broken compiler must not stall startup.
QString runTool(const QString& program, const QStringList& arguments,
                int timeoutMs = 1500)
{
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();
    if (!process.waitForStarted(800)) {
        return {};
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(300);
        return {};
    }
    return QString::fromLocal8Bit(process.readAll()).trimmed();
}

QString firstLine(const QString& text)
{
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            return trimmed;
        }
    }
    return {};
}

bool looksLikeCppCompiler(const QString& fileName)
{
    const QString name = fileName.toLower();
    static const QRegularExpression re(
        QStringLiteral("(?:^|[-_])(g\\+\\+|clang\\+\\+)(?:-\\d+(?:\\.\\d+)*)?$"));
    if (re.match(name).hasMatch()) {
        return true;
    }
    return name == QLatin1String("cl.exe");
}

QString familyOf(const QString& path)
{
    const QString name = QFileInfo(path).fileName().toLower();
    if (name.contains(QLatin1String("clang"))) {
        return QStringLiteral("llvm");
    }
    if (name == QLatin1String("cl.exe")) {
        return QStringLiteral("msvc");
    }
    if (name.contains(QLatin1String("g++"))) {
        return QStringLiteral("gcc");
    }
    return QStringLiteral("unknown");
}

QString versionOf(const QString& versionText)
{
    static const QRegularExpression re(
        QStringLiteral("(\\d+\\.\\d+(?:\\.\\d+)?)"));
    const auto match = re.match(versionText);
    return match.hasMatch() ? match.captured(1) : QString();
}

QString identifierFor(const QString& family, const QString& path)
{
    const QByteArray digest = QCryptographicHash::hash(
        QFileInfo(path).canonicalFilePath().toUtf8(),
        QCryptographicHash::Sha1);
    return family + QLatin1Char('-') + QString::fromLatin1(digest.toHex().left(8));
}

/// `-print-file-name=X` answers with X itself when the file is not found.
QString printFileName(const QString& compiler, const QString& what)
{
    return firstLine(
        runTool(compiler, {QStringLiteral("-print-file-name=") + what}));
}

}  // namespace

QStringList defaultSearchRoots()
{
    QStringList roots;
#ifdef Q_OS_WIN
    roots << QStringLiteral("C:/msys64/ucrt64/bin")
          << QStringLiteral("C:/msys64/clang64/bin")
          << QStringLiteral("C:/msys64/mingw64/bin")
          << QStringLiteral("C:/msys64/mingw32/bin")
          << QStringLiteral("C:/mingw64/bin")
          << QStringLiteral("C:/mingw32/bin")
          << QStringLiteral("C:/Program Files/LLVM/bin")
          << QStringLiteral("C:/Program Files (x86)/LLVM/bin");
#else
    roots << QStringLiteral("/usr/bin") << QStringLiteral("/usr/local/bin")
          << QStringLiteral("/opt/homebrew/opt/llvm/bin")
          << QStringLiteral("/usr/local/opt/llvm/bin");
    // Versioned LLVM trees: /usr/lib/llvm-17/bin, /opt/llvm-19/bin.
    for (const QString& base : {QStringLiteral("/usr/lib"),
                                QStringLiteral("/opt")}) {
        QDir directory(base);
        for (const QString& entry :
             directory.entryList({QStringLiteral("llvm*")},
                                 QDir::Dirs | QDir::NoDotAndDotDot)) {
            roots << QDir(directory.filePath(entry))
                         .filePath(QStringLiteral("bin"));
        }
    }
#endif
    const QString path = qEnvironmentVariable("PATH");
    if (!path.isEmpty()) {
        roots.append(path.split(QDir::listSeparator(), Qt::SkipEmptyParts));
    }
    roots.removeDuplicates();
    return roots;
}

DiscoveredToolchain inspectCompiler(const QString& compilerPath)
{
    DiscoveredToolchain toolchain;
    toolchain.compilerPath = QFileInfo(compilerPath).absoluteFilePath();
    toolchain.binDir = QFileInfo(compilerPath).absolutePath();
    toolchain.family = familyOf(compilerPath);
    if (!QFileInfo(compilerPath).isExecutable()) {
        toolchain.problems.append(QStringLiteral("not executable"));
        return toolchain;
    }

    const QString versionText =
        runTool(compilerPath, {QStringLiteral("--version")});
    if (versionText.isEmpty()) {
        // MSVC's cl.exe prints its banner and exits non-zero; --version is
        // not a cl flag at all, so try the bare invocation.
        const QString msvcText = runTool(compilerPath, {});
        if (msvcText.isEmpty()) {
            toolchain.problems.append(QStringLiteral("--version failed"));
            return toolchain;
        }
        toolchain.version = versionOf(msvcText);
    } else {
        toolchain.version = versionOf(versionText);
    }
    if (toolchain.version.isEmpty()) {
        toolchain.problems.append(QStringLiteral("version not recognised"));
    }

    if (toolchain.family != QLatin1String("msvc")) {
        toolchain.targetTriple = firstLine(
            runTool(compilerPath, {QStringLiteral("--dumpmachine")}));
        if (toolchain.targetTriple.isEmpty()) {
            toolchain.problems.append(QStringLiteral("--dumpmachine failed"));
        }
    }

    const QString stem = QFileInfo(compilerPath).completeBaseName();
    toolchain.id = identifierFor(toolchain.family, compilerPath);
    toolchain.name = stem;
    if (!toolchain.version.isEmpty()) {
        toolchain.name += QLatin1Char(' ') + toolchain.version;
    }
    toolchain.usable = toolchain.problems.isEmpty();
    return toolchain;
}

QVector<DiscoveredToolchain> scanRoots(const QStringList& roots, int maxEntries)
{
    QVector<DiscoveredToolchain> found;
    QSet<QString> seen;
    for (const QString& root : roots) {
        if (found.size() >= maxEntries) {
            break;
        }
        QDir directory(root);
        if (!directory.exists()) {
            continue;
        }
        QStringList candidates;
        for (const QString& entry :
             directory.entryList(QDir::Files | QDir::Executable)) {
            if (looksLikeCppCompiler(entry)) {
                candidates.append(directory.filePath(entry));
            }
        }
        // One level down covers MSYS2's ucrt64/bin when the root is C:/msys64.
        if (candidates.isEmpty()) {
            for (const QString& child :
                 directory.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const QDir sub(directory.filePath(child));
                for (const QString& entry :
                     sub.entryList(QDir::Files | QDir::Executable)) {
                    if (looksLikeCppCompiler(entry)) {
                        candidates.append(sub.filePath(entry));
                    }
                }
            }
        }
        for (const QString& candidate : candidates) {
            if (found.size() >= maxEntries) {
                break;
            }
            const QString canonical =
                QFileInfo(candidate).canonicalFilePath();
            if (canonical.isEmpty() || seen.contains(canonical)) {
                continue;
            }
            seen.insert(canonical);
            found.append(inspectCompiler(candidate));
        }
    }
    std::sort(found.begin(), found.end(),
              [](const DiscoveredToolchain& a, const DiscoveredToolchain& b) {
                  return a.name < b.name;
              });
    return found;
}

HealthReport checkHealth(const DiscoveredToolchain& toolchain)
{
    HealthReport report;
    if (!toolchain.usable) {
        report.problems.append(toolchain.problems);
        return report;
    }
    if (toolchain.family == QLatin1String("msvc")) {
        // cl.exe has no sysroot/print-file-name contract; the MSVC plugin
        // owns its health checks.
        report.ok = true;
        report.notes.append(QStringLiteral("MSVC health is checked by msvc plugin"));
        return report;
    }

    const QString sysroot =
        firstLine(runTool(toolchain.compilerPath,
                          {QStringLiteral("--print-sysroot")}));
    if (sysroot.isEmpty()) {
        report.notes.append(QStringLiteral("sysroot: compiler default"));
    } else if (!QFileInfo(sysroot).isDir()) {
        report.problems.append(
            QStringLiteral("sysroot does not exist: %1").arg(sysroot));
    } else {
        report.notes.append(QStringLiteral("sysroot: %1").arg(sysroot));
    }

    const QString includeDir = printFileName(
        toolchain.compilerPath, QStringLiteral("include"));
    if (includeDir.isEmpty() || includeDir == QLatin1String("include")
        || !QFileInfo(includeDir).isDir()) {
        report.problems.append(QStringLiteral(
            "builtin include directory not found"));
    }

    const QString runtime =
        printFileName(toolchain.compilerPath,
                      toolchain.family == QLatin1String("llvm")
                          ? QStringLiteral("libc++.so")
                          : QStringLiteral("libstdc++.so"));
    const QString runtimeName =
        toolchain.family == QLatin1String("llvm") ? QStringLiteral("libc++.so")
                                                  : QStringLiteral("libstdc++.so");
    if (runtime.isEmpty() || runtime == runtimeName) {
        // clang on Linux links libstdc++ too; only report when neither name
        // resolves.
        const QString fallback =
            printFileName(toolchain.compilerPath, QStringLiteral("libstdc++.so"));
        if (fallback.isEmpty() || fallback == QLatin1String("libstdc++.so")) {
            report.problems.append(
                QStringLiteral("C++ standard library not found"));
        }
    }

    const QString linker = firstLine(runTool(
        toolchain.compilerPath, {QStringLiteral("-print-prog-name=ld")}));
    const bool linkerResolves =
        !linker.isEmpty() && linker != QLatin1String("ld")
        && QFileInfo(linker).isExecutable();
    if (!linkerResolves) {
        QStringList localNames = {QStringLiteral("ld"), QStringLiteral("ld.lld"),
                                  QStringLiteral("lld"), QStringLiteral("ld.exe")};
        bool local = false;
        for (const QString& name : localNames) {
            if (QFileInfo(QDir(toolchain.binDir).filePath(name)).isExecutable()) {
                local = true;
                break;
            }
        }
        if (!local) {
            report.problems.append(QStringLiteral("linker not found"));
        }
    }

    report.notes.append(
        QStringLiteral("target: %1").arg(toolchain.targetTriple));
    report.ok = report.problems.isEmpty();
    return report;
}

QStringList sanitizerFlags(const QString& sanitizer)
{
    const QString name = sanitizer.trimmed().toLower();
    if (name.isEmpty() || name == QLatin1String("none")
        || name == QLatin1String("off")) {
        return {};
    }
    if (name == QLatin1String("address") || name == QLatin1String("asan")) {
        return {QStringLiteral("-fsanitize=address"),
                QStringLiteral("-fno-omit-frame-pointer")};
    }
    if (name == QLatin1String("undefined") || name == QLatin1String("ubsan")) {
        return {QStringLiteral("-fsanitize=undefined"),
                QStringLiteral("-fno-omit-frame-pointer")};
    }
    if (name == QLatin1String("thread") || name == QLatin1String("tsan")) {
        return {QStringLiteral("-fsanitize=thread")};
    }
    if (name == QLatin1String("memory") || name == QLatin1String("msan")) {
        return {QStringLiteral("-fsanitize=memory")};
    }
    if (name == QLatin1String("address+undefined")
        || name == QLatin1String("asan+ubsan")) {
        return {QStringLiteral("-fsanitize=address,undefined"),
                QStringLiteral("-fno-omit-frame-pointer")};
    }
    return {};
}

QString standardFlag(const QString& language, const QString& standard)
{
    const QString lang = language.trimmed().toLower();
    const QString value = standard.trimmed();
    if (value.isEmpty()) {
        return {};
    }
    if (lang == QLatin1String("c")) {
        static const QStringList allowed = {
            QStringLiteral("c89"), QStringLiteral("c90"),
            QStringLiteral("c99"), QStringLiteral("c11"),
            QStringLiteral("c17"), QStringLiteral("c23"),
            QStringLiteral("gnu89"), QStringLiteral("gnu99"),
            QStringLiteral("gnu11"), QStringLiteral("gnu17"),
            QStringLiteral("gnu23")};
        return allowed.contains(value) ? QStringLiteral("-std=") + value
                                       : QString();
    }
    static const QStringList allowed = {
        QStringLiteral("c++98"), QStringLiteral("c++03"),
        QStringLiteral("c++11"), QStringLiteral("c++14"),
        QStringLiteral("c++17"), QStringLiteral("c++20"),
        QStringLiteral("c++23"), QStringLiteral("c++26"),
        QStringLiteral("gnu++98"), QStringLiteral("gnu++11"),
        QStringLiteral("gnu++14"), QStringLiteral("gnu++17"),
        QStringLiteral("gnu++20"), QStringLiteral("gnu++23")};
    return allowed.contains(value) ? QStringLiteral("-std=") + value
                                   : QString();
}

}  // namespace LightCpp::Plugins::CppToolchain
