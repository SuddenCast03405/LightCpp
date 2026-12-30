#include "ZigBuildInfo.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace LightCpp::Plugins::Zig {

namespace {

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

}  // namespace

QStringList ZigBuildInfo::targetNames() const
{
    QStringList names;
    for (const ZigTarget& target : targets) {
        names.append(target.name);
    }
    return names;
}

ZigBuildInfo readZigBuildInfo(const QString& projectDir)
{
    ZigBuildInfo info;
    info.root = QDir(projectDir).absolutePath();
    const QString buildFile = QDir(info.root).filePath(QStringLiteral("build.zig"));
    const QString text = readText(buildFile);

    static const QRegularExpression targetRe(
        QStringLiteral("add(Executable|StaticLibrary|SharedLibrary|Test)\\s*"
                       "\\(\\s*\\.\\{([^}]*)\\}"));
    static const QRegularExpression nameRe(
        QStringLiteral("\\.name\\s*=\\s*\"([^\"]+)\""));
    auto it = targetRe.globalMatch(text);
    while (it.hasNext()) {
        const auto match = it.next();
        const QString kind = match.captured(1);
        const auto name = nameRe.match(match.captured(2));
        if (!name.hasMatch()) {
            continue;
        }
        ZigTarget target;
        target.name = name.captured(1);
        target.kind = kind == QLatin1String("Executable")
                          ? QStringLiteral("executable")
                          : kind == QLatin1String("StaticLibrary")
                                ? QStringLiteral("static-library")
                                : kind == QLatin1String("SharedLibrary")
                                      ? QStringLiteral("shared-library")
                                      : QStringLiteral("test");
        info.targets.append(target);
    }

    static const QRegularExpression stepRe(
        QStringLiteral("b\\.step\\s*\\(\\s*\"([^\"]+)\""));
    auto steps = stepRe.globalMatch(text);
    while (steps.hasNext()) {
        info.steps.append(steps.next().captured(1));
    }

    const QString zonFile =
        QDir(info.root).filePath(QStringLiteral("build.zig.zon"));
    const QString zon = readText(zonFile);
    static const QRegularExpression nameRe2(
        QStringLiteral("\\.name\\s*=\\s*\\.?\"?([A-Za-z0-9_.-]+)\"?"));
    static const QRegularExpression versionRe(
        QStringLiteral("\\.version\\s*=\\s*\"([^\"]+)\""));
    static const QRegularExpression minimumRe(
        QStringLiteral("\\.minimum_zig_version\\s*=\\s*\"([^\"]+)\""));
    if (const auto match = nameRe2.match(zon); match.hasMatch()) {
        info.packageName = match.captured(1);
    }
    if (const auto match = versionRe.match(zon); match.hasMatch()) {
        info.version = match.captured(1);
    }
    if (const auto match = minimumRe.match(zon); match.hasMatch()) {
        info.minimumZigVersion = match.captured(1);
    }

    static const QRegularExpression dependencyRe(
        QStringLiteral("^\\s*\\.([A-Za-z0-9_]+)\\s*=\\s*\\.\\{(.*)$"));
    static const QRegularExpression urlRe(
        QStringLiteral("\\.url\\s*=\\s*\"([^\"]+)\""));
    static const QRegularExpression hashRe(
        QStringLiteral("\\.hash\\s*=\\s*\"([^\"]+)\""));
    QString dependencyName;
    QString dependencyBody;
    const auto finishDependency = [&]() {
        if (dependencyName.isEmpty()) {
            return;
        }
        ZigDependency dependency;
        dependency.name = dependencyName;
        if (const auto url = urlRe.match(dependencyBody); url.hasMatch()) {
            dependency.url = url.captured(1);
        }
        if (const auto hash = hashRe.match(dependencyBody); hash.hasMatch()) {
            dependency.hash = hash.captured(1);
        }
        if (!dependency.url.isEmpty()) {
            info.dependencies.append(dependency);
        }
        dependencyName.clear();
        dependencyBody.clear();
    };
    for (const QString& raw : zon.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (dependencyName.isEmpty()) {
            const auto match = dependencyRe.match(line);
            if (!match.hasMatch()
                || match.captured(1) == QLatin1String("dependencies")) {
                continue;
            }
            dependencyName = match.captured(1);
            dependencyBody = match.captured(2);
        } else {
            dependencyBody += QLatin1Char(' ') + line;
        }
        if (dependencyBody.contains(QLatin1Char('}'))) {
            finishDependency();
        }
    }
    finishDependency();
    return info;
}

bool zlsMatchesZig(const QString& zlsVersion, const QString& zigVersion)
{
    if (zlsVersion.trimmed().isEmpty() || zigVersion.trimmed().isEmpty()) {
        return true;
    }
    const auto majorMinor = [](const QString& version) {
        const QStringList parts = version.trimmed().split(QLatin1Char('.'));
        return parts.size() >= 2 ? parts.at(0) + QLatin1Char('.') + parts.at(1)
                                 : parts.value(0);
    };
    return majorMinor(zlsVersion) == majorMinor(zigVersion);
}

}  // namespace LightCpp::Plugins::Zig
