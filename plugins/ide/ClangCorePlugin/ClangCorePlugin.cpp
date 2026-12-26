#include "ClangCorePlugin.hpp"

namespace LightCpp::Plugin::ClangCore {

ClangCorePlugin::ClangCorePlugin(QObject* parent) : QObject(parent) {}

ClangCorePlugin::~ClangCorePlugin() = default;

QString ClangCorePlugin::name() const
{
    return QStringLiteral("Clang Core");
}

QString ClangCorePlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString ClangCorePlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool ClangCorePlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        const bool haveFormatter = formatter_.isAvailable(FormatOptions{});
        services_->log(
            haveFormatter
                ? QStringLiteral("Clang Core: clang-format found")
                : QStringLiteral("Clang Core: clang-format not found; "
                                 "formatting commands stay unavailable"));
        // Say which half is missing rather than one combined line: a machine
        // can easily have clang-format without clangd, and the user needs to
        // know which install to fix.
        services_->log(
            server_.isAvailable()
                ? QStringLiteral("Clang Core: clangd found; running as the "
                                 "C/C++ language server")
                : QStringLiteral("Clang Core: clangd not found; syntax "
                                 "checking and completion stay unavailable"));
    }
    return true;
}

void ClangCorePlugin::shutdown()
{
    services_ = nullptr;
}

QString ClangCorePlugin::languageId() const
{
    return formatter_.languageId();
}

QStringList ClangCorePlugin::filePatterns() const
{
    return formatter_.filePatterns();
}

bool ClangCorePlugin::isAvailable(const FormatOptions& options) const
{
    return formatter_.isAvailable(options);
}

FormatCommand
ClangCorePlugin::commandForBuffer(const QString& filePath,
                                  const FormatOptions& options) const
{
    return formatter_.commandForBuffer(filePath, options);
}

FormatCommand
ClangCorePlugin::commandForFile(const QString& filePath,
                                const FormatOptions& options) const
{
    return formatter_.commandForFile(filePath, options);
}

FormatCommand
ClangCorePlugin::commandForRange(const QString& filePath,
                                 const FormatRange& range,
                                 const FormatOptions& options) const
{
    return formatter_.commandForRange(filePath, range, options);
}

FormatConfigInfo
ClangCorePlugin::discoverConfig(const QString& filePath) const
{
    return formatter_.discoverConfig(filePath);
}

bool ClangCorePlugin::supportsFormatOnSave() const
{
    return formatter_.supportsFormatOnSave();
}

QString ClangCorePlugin::id() const
{
    return server_.id();
}

int ClangCorePlugin::priority() const
{
    return server_.priority();
}

bool ClangCorePlugin::isAvailable() const
{
    return server_.isAvailable();
}

LanguageServerLaunch
ClangCorePlugin::launch(const LanguageServerContext& context) const
{
    return server_.launch(context);
}

}  // namespace LightCpp::Plugin::ClangCore
