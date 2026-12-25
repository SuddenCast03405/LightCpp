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

QString SimpleLanguage::displayName() const
{
    // Keep the literals visible to lupdate; language names stay unchanged in
    // most locales, but the entries must exist so the UI never falls back to
    // an ambiguous dynamic translation.
    const QString& name = descriptor_.displayName;
    if (name == QLatin1String("JSON")) {
        return tr("JSON");
    }
    if (name == QLatin1String("YAML")) {
        return tr("YAML");
    }
    if (name == QLatin1String("CSS")) {
        return tr("CSS");
    }
    if (name == QLatin1String("HTML")) {
        return tr("HTML");
    }
    if (name == QLatin1String("JavaScript")) {
        return tr("JavaScript");
    }
    if (name == QLatin1String("TypeScript")) {
        return tr("TypeScript");
    }
    if (name == QLatin1String("Java")) {
        return tr("Java");
    }
    if (name == QLatin1String("INI")) {
        return tr("INI");
    }
    if (name == QLatin1String("Python")) {
        return tr("Python");
    }
    if (name == QLatin1String("Go")) {
        return tr("Go");
    }
    if (name == QLatin1String("Rust")) {
        return tr("Rust");
    }
    if (name == QLatin1String("Zig")) {
        return tr("Zig");
    }
    return name;
}

QString SimpleLanguage::displayNameForFile(const QString& path) const
{
    Q_UNUSED(path);
    // Every extension of one language shares its display name; returning an
    // uppercased suffix for secondary extensions made the file-type picker
    // show the same language under several names.
    return displayName();
}

QStringList SimpleLanguage::filePatterns() const
{
    QStringList patterns;
    patterns.reserve(descriptor_.extensions.size());
    for (const QString& extension : descriptor_.extensions) {
        patterns.append(QStringLiteral("*.") + extension);
    }
    patterns.append(descriptor_.extraPatterns);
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
    // Only the C/C++ engines accept a host-configured executable path; every
    // other language resolves its own server. Using context.toolPath here is
    // what let clangd be launched for Python/JSON/YAML files.
    result.program =
        LightCpp::Plugins::Support::findTool({descriptor_.serverProgram});
    result.arguments = descriptor_.serverArguments;
    result.settings = context.settings;
    result.languageId = descriptor_.languageIdForFile
                            ? descriptor_.languageIdForFile(context.filePath)
                            : descriptor_.languageId;
    if (result.languageId.isEmpty()) {
        result.languageId = descriptor_.languageId;
    }

    // Eclipse JDT LS insists on a workspace directory. The host gives every
    // plugin a scratch directory precisely so a server's state does not land
    // in the user's source tree.
    if ((result.id == QStringLiteral("jdtls")
         || descriptor_.serverProgram == QStringLiteral("jdtls"))
        && !context.scratchDirectory.isEmpty()) {
        const QString dataDir =
            QDir(context.scratchDirectory).filePath(QStringLiteral("jdtls-workspace"));
        QDir().mkpath(dataDir);
        result.arguments << QStringLiteral("-data") << dataDir;
    }
    return result;
}

}  // namespace LightCpp::Plugins::Basics
