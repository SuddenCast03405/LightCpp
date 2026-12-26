#include "PascalProject.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include "PluginSupport.hpp"

namespace LightCpp::Plugin::Pascal {
namespace {

QString suffixOf(const QString& path)
{
    return QFileInfo(path).suffix().toLower();
}

bool hasDescriptorSibling(const QDir& dir)
{
    const QStringList descriptors = {QStringLiteral("*.lpi"),
                                     QStringLiteral("*.lpr"),
                                     QStringLiteral("*.dpr"),
                                     QStringLiteral("*.dpk")};
    for (const QString& pattern : descriptors) {
        const QStringList files = dir.entryList(
            {pattern}, QDir::Files | QDir::Readable, QDir::Name);
        if (!files.isEmpty()) {
            return true;
        }
    }
    return false;
}

/// Read `program`, `library`, `package` or `unit` from the first declaration.
void parseDeclaration(const QString& text, QString* kind, QString* name)
{
    static const QRegularExpression declaration(
        QStringLiteral(
            R"(^\s*(program|library|package|unit)\s+([A-Za-z_][A-Za-z0-9_]*)\.{0,1})"),
        QRegularExpression::CaseInsensitiveOption
            | QRegularExpression::MultilineOption);
    const QRegularExpressionMatch match = declaration.match(text);
    if (!match.hasMatch()) {
        kind->clear();
        name->clear();
        return;
    }
    *kind = match.captured(1).toLower();
    *name = match.captured(2);
}

QString outputNameFor(const QString& dir, QString target, const QString& fallback)
{
    target = target.trimmed();
    if (target.isEmpty()) {
        target = fallback;
    }
    QString path = QDir(dir).filePath(target);
    if (QFileInfo(path).suffix().isEmpty()) {
        path += Support::hostExecutableSuffix();
    }
    return QDir::cleanPath(path);
}

struct LpiInfo {
    QString title;
    QString target;
    QString mainSource;
};

LpiInfo parseLpi(const QString& text)
{
    LpiInfo info;
    static const QRegularExpression title(
        QStringLiteral(R"xml(<Title\s+Value="([^"]*)")xml"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch titleMatch = title.match(text);
    if (titleMatch.hasMatch()) {
        info.title = titleMatch.captured(1);
    }

    static const QRegularExpression targetBlock(
        QStringLiteral(R"xml(<Target>(.*?)</Target>)xml"),
        QRegularExpression::CaseInsensitiveOption
            | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch targetBlockMatch = targetBlock.match(text);
    if (targetBlockMatch.hasMatch()) {
        static const QRegularExpression targetFile(
            QStringLiteral(R"xml(<Filename\s+Value="([^"]*)")xml"),
            QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch targetMatch =
            targetFile.match(targetBlockMatch.captured(1));
        if (targetMatch.hasMatch()) {
            info.target = targetMatch.captured(1);
        }
    }

    static const QRegularExpression filename(
        QStringLiteral(R"xml(<Filename\s+Value="([^"]*)")xml"),
        QRegularExpression::CaseInsensitiveOption);
    QStringList candidates;
    auto it = filename.globalMatch(text);
    while (it.hasNext()) {
        candidates.append(it.next().captured(1));
    }
    const auto pick = [&candidates](const QStringList& suffixes) {
        for (const QString& candidate : candidates) {
            if (suffixes.contains(suffixOf(candidate), Qt::CaseInsensitive)) {
                return candidate;
            }
        }
        return QString();
    };
    info.mainSource = pick({QStringLiteral("lpr"), QStringLiteral("dpr")});
    if (info.mainSource.isEmpty()) {
        info.mainSource = pick({QStringLiteral("pas"), QStringLiteral("pp"),
                                QStringLiteral("p")});
    }
    return info;
}

}  // namespace

bool PascalProject::canOpen(const QString& path)
{
    const QString suffix = suffixOf(path);
    if (suffix == QLatin1String("lpi") || suffix == QLatin1String("lpr")
        || suffix == QLatin1String("dpr") || suffix == QLatin1String("dpk")) {
        return true;
    }
    if (suffix == QLatin1String("pas") || suffix == QLatin1String("pp")
        || suffix == QLatin1String("p")) {
        // A standalone program is a valid project; a unit in a directory that
        // also holds a real project descriptor is not, and must not win the
        // directory scan just because its name sorts first.
        return !hasDescriptorSibling(QFileInfo(path).absoluteDir());
    }
    return false;
}

QStringList PascalProject::sourceSuffixes()
{
    return {QStringLiteral("pas"), QStringLiteral("pp"),
            QStringLiteral("p"),   QStringLiteral("lpr"),
            QStringLiteral("dpr"), QStringLiteral("dpk"),
            QStringLiteral("inc")};
}

bool PascalProject::open(const QString& path, QString* error)
{
    *this = {};
    const QFileInfo info(path);
    descriptorPath = info.absoluteFilePath();
    projectDir = info.absolutePath();
    const QString suffix = suffixOf(descriptorPath);

    QString nameFromSource;
    QString text;
    if (suffix == QLatin1String("lpi")) {
        QString readError;
        text = Support::readTextFile(descriptorPath, &readError);
        if (!readError.isEmpty()) {
            if (error != nullptr) {
                *error = readError;
            }
            return false;
        }
        lazarusProject = true;
        const LpiInfo lpi = parseLpi(text);
        name = lpi.title.trimmed();
        if (name.isEmpty()) {
            name = info.completeBaseName();
        }
        if (!lpi.mainSource.isEmpty()) {
            entryFile = QDir(projectDir).filePath(lpi.mainSource);
            QString entryError;
            const QString entryText =
                Support::readTextFile(entryFile, &entryError);
            if (entryError.isEmpty()) {
                parseDeclaration(entryText, &unitKind, &nameFromSource);
            }
        }
        if (!nameFromSource.isEmpty()) {
            name = nameFromSource;
        }
        outputFile = outputNameFor(projectDir, lpi.target, name);
        executable = !entryFile.isEmpty()
                     && (unitKind.isEmpty() || unitKind == QLatin1String("program"));
    } else {
        QString readError;
        text = Support::readTextFile(descriptorPath, &readError);
        if (!readError.isEmpty()) {
            if (error != nullptr) {
                *error = readError;
            }
            return false;
        }
        entryFile = descriptorPath;
        parseDeclaration(text, &unitKind, &nameFromSource);
        name = nameFromSource;
        if (name.isEmpty()) {
            name = info.completeBaseName();
        }
        if (suffix == QLatin1String("dpk")) {
            unitKind = QStringLiteral("package");
        }
        executable = unitKind.isEmpty() || unitKind == QLatin1String("program");
        if (executable) {
            outputFile = outputNameFor(projectDir, QString(), name);
        }
    }

    if (name.isEmpty()) {
        name = QFileInfo(projectDir).fileName();
    }
    if (name.isEmpty()) {
        name = QStringLiteral("project");
    }
    sourceCount = Support::countFilesWithSuffix(projectDir, sourceSuffixes());
    if (sourceCount == 0) {
        sourceCount = 1;
    }
    return true;
}

QStringList
PascalProject::fpcArguments(const Support::LanguageToolSettings& settings,
                            const QString& configuration) const
{
    QStringList arguments;
    QString mode = settings.standard.trimmed();
    if (mode.isEmpty()
        || mode.compare(QLatin1String("default"), Qt::CaseInsensitive) == 0) {
        mode = suffixOf(descriptorPath) == QLatin1String("dpr")
                   ? QStringLiteral("delphi")
                   : QStringLiteral("objfpc");
    }
    arguments << QStringLiteral("-M") + mode;
    // Line info keeps stack traces useful in both profiles.
    arguments << QStringLiteral("-gl");

    if (Support::wantsRelease(settings.optimize, configuration)) {
        arguments << QStringLiteral("-O2");
    } else {
        arguments << QStringLiteral("-g");
    }
    const QStringList targetParts =
        settings.target.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (!targetParts.isEmpty()) {
        arguments << QStringLiteral("-T") + targetParts.first().trimmed();
    }
    if (targetParts.size() > 1) {
        arguments << QStringLiteral("-P") + targetParts.at(1).trimmed();
    }
    arguments << QStringLiteral("-Fu") + projectDir;
    arguments << QStringLiteral("-Fi") + projectDir;
    arguments << settings.buildArgs;
    if (!outputFile.isEmpty()) {
        arguments << QStringLiteral("-o") + outputFile;
    }
    arguments << relativeEntry();
    return arguments;
}

QStringList
PascalProject::lazbuildArguments(
    const Support::LanguageToolSettings& settings) const
{
    QStringList arguments;
    arguments << settings.buildArgs;
    arguments << descriptorPath;
    return arguments;
}

QString PascalProject::relativeEntry() const
{
    const QString relative = QDir(projectDir).relativeFilePath(entryFile);
    if (relative.isEmpty() || relative.startsWith(QLatin1String(".."))) {
        return entryFile;
    }
    return relative;
}

}  // namespace LightCpp::Plugin::Pascal
