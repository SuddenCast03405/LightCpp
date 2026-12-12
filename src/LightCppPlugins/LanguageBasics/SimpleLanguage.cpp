#include "SimpleLanguage.hpp"

#include "PluginSupport.hpp"
#include "SimpleHighlighter.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSyntaxHighlighter>
#include <QTextDocument>

#include <utility>

namespace LightCpp::Plugins::Basics {

SimpleLanguage::SimpleLanguage(LanguageDescriptor descriptor)
    : descriptor_(std::move(descriptor))
{
}

bool SimpleLanguage::initialize(LightCpp::Plugin::IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral("%1 ready (%2).")
                           .arg(descriptor_.displayName,
                                descriptor_.extensions.join(QLatin1Char(' '))));
    }
    return true;
}

QString SimpleLanguage::displayNameForFile(const QString& path) const
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix.isEmpty()) {
        return descriptor_.displayName;
    }
    const QString primary =
        descriptor_.extensions.isEmpty()
            ? QString()
            : descriptor_.extensions.first().toLower();
    if (suffix == primary) {
        return descriptor_.displayName;
    }
    return suffix.toUpper();
}

QStringList SimpleLanguage::filePatterns() const
{
    QStringList patterns;
    patterns.reserve(descriptor_.extensions.size());
    for (const QString& extension : descriptor_.extensions) {
        patterns.append(QStringLiteral("*.") + extension);
    }
    return patterns;
}

QSyntaxHighlighter*
SimpleLanguage::createHighlighter(QTextDocument* document) const
{
    if (document == nullptr || !descriptor_.highlighter) {
        return nullptr;
    }
    return descriptor_.highlighter(document);
}

bool SimpleLanguage::isAvailable() const
{
    return !descriptor_.serverProgram.isEmpty()
           && !LightCpp::Plugins::Support::findTool({descriptor_.serverProgram})
                   .isEmpty();
}

LightCpp::Plugin::LanguageServerLaunch SimpleLanguage::launch(
    const LightCpp::Plugin::LanguageServerContext& context) const
{
    LightCpp::Plugin::LanguageServerLaunch result;
    result.id = id();
    result.program =
        context.toolPath.isEmpty()
            ? LightCpp::Plugins::Support::findTool({descriptor_.serverProgram})
            : context.toolPath;
    result.arguments = descriptor_.serverArguments;
    result.languageId = descriptor_.languageIdForFile
                            ? descriptor_.languageIdForFile(context.filePath)
                            : descriptor_.languageId;
    if (result.languageId.isEmpty()) {
        result.languageId = descriptor_.languageId;
    }

    // Eclipse JDT LS insists on a workspace directory. The host gives every
    // plugin a scratch directory precisely so a server's state does not land
    // in the user's source tree.
    if (result.id == QStringLiteral("jdtls") && !context.scratchDirectory.isEmpty()) {
        const QString dataDir =
            QDir(context.scratchDirectory).filePath(QStringLiteral("jdtls-workspace"));
        QDir().mkpath(dataDir);
        result.arguments << QStringLiteral("-data") << dataDir;
    }
    return result;
}

}  // namespace LightCpp::Plugins::Basics
