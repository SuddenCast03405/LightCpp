#include "BasicProject.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include "PluginSupport.hpp"

namespace LightCpp::Plugin::Basic {

bool BasicProject::canOpen(const QString& path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QLatin1String("bas") || suffix == QLatin1String("fbas");
}

QStringList BasicProject::sourceSuffixes()
{
    return {QStringLiteral("bas"), QStringLiteral("bi"),
            QStringLiteral("fbas")};
}

bool BasicProject::open(const QString& path, QString* error)
{
    *this = {};
    const QFileInfo info(path);
    descriptorPath = info.absoluteFilePath();
    projectDir = info.absolutePath();
    entryFile = descriptorPath;

    QString readError;
    const QString text = Support::readTextFile(descriptorPath, &readError);
    if (!readError.isEmpty()) {
        if (error != nullptr) {
            *error = readError;
        }
        return false;
    }

    name = info.completeBaseName().trimmed();
    if (name.isEmpty()) {
        name = QFileInfo(projectDir).fileName();
    }
    if (name.isEmpty()) {
        name = QStringLiteral("main");
    }

    static const QRegularExpression langDirective(
        QStringLiteral(R"(#lang\s+"?(fb|fblite|qb|deprecated)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch langMatch = langDirective.match(text);
    if (langMatch.hasMatch()) {
        dialect = langMatch.captured(1).toLower();
    }

    outputFile = QDir(projectDir).filePath(name
                                           + Support::hostExecutableSuffix());
    sourceCount = Support::countFilesWithSuffix(projectDir, sourceSuffixes());
    if (sourceCount == 0) {
        sourceCount = 1;
    }
    executable = true;
    return true;
}

QStringList
BasicProject::buildArguments(const Support::LanguageToolSettings& settings,
                             const QString& configuration) const
{
    QStringList arguments;
    QString language = settings.standard.trimmed();
    if (language.isEmpty()
        || language.compare(QLatin1String("default"), Qt::CaseInsensitive)
               == 0) {
        language = dialect;
    }
    if (!language.isEmpty()
        && language.compare(QLatin1String("default"), Qt::CaseInsensitive)
               != 0) {
        arguments << QStringLiteral("-lang") << language;
    }

    if (Support::wantsRelease(settings.optimize, configuration)) {
        arguments << QStringLiteral("-O") << QStringLiteral("2");
    } else {
        // Debug builds keep symbols and enable array/pointer bounds checks.
        arguments << QStringLiteral("-g") << QStringLiteral("-exx");
    }
    // Warnings share the compiler's diagnostic grammar, so they show up as
    // Problems entries instead of staying buried in the Build Log.
    arguments << QStringLiteral("-w") << QStringLiteral("all");
    if (!settings.target.isEmpty()) {
        arguments << QStringLiteral("-target") << settings.target;
    }
    if (!projectDir.isEmpty()) {
        arguments << QStringLiteral("-i") << projectDir;
    }
    arguments << settings.buildArgs;
    arguments << QStringLiteral("-x") << outputFile;
    arguments << relativeEntry();
    return arguments;
}

QString BasicProject::relativeEntry() const
{
    const QString relative =
        QDir(projectDir).relativeFilePath(entryFile);
    if (relative.isEmpty() || relative.startsWith(QLatin1String(".."))) {
        return entryFile;
    }
    return relative;
}

}  // namespace LightCpp::Plugin::Basic
