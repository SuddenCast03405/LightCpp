// LanguageToolSettings — the settings every language plugin declares and
// reads back.
//
// A language page is only useful when the plugin on the other side uses the
// values. This header is both halves of that contract:
//   * the schema helpers describe the fields the IDE draws, and
//   * loadLanguageToolSettings() reads the same keys from the plugin's own
//     <config>/plugins/<id>/settings.json, which is where the IDE stores the
//     page (PluginStorage owns the layout).
//
// Keys are fixed here so a plugin's schema and its reader can never drift:
// the writer (SettingsDialog) stores whatever key the field declares, and the
// reader asks for the same constant.

#pragma once

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/PluginStorage.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QProcess>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Support {

namespace ToolKeys {
inline constexpr char Compiler[] = "tool.compiler";
inline constexpr char Interpreter[] = "tool.interpreter";
inline constexpr char LanguageServer[] = "tool.languageServer";
inline constexpr char Formatter[] = "tool.formatter";
inline constexpr char BuildArgs[] = "build.args";
inline constexpr char BuildTarget[] = "build.target";
inline constexpr char BuildOptimize[] = "build.optimize";
inline constexpr char BuildEnv[] = "build.env";
inline constexpr char BuildFeatures[] = "build.features";
inline constexpr char BuildNoDefaultFeatures[] = "build.noDefaultFeatures";
inline constexpr char BuildStandard[] = "build.standard";
inline constexpr char ServerArgs[] = "server.args";
inline constexpr char ServerEnabled[] = "server.enabled";
inline constexpr char RunArgs[] = "run.args";
}  // namespace ToolKeys

/// The user-edited values one language plugin reads. Empty means "not set,
/// resolve the tool from PATH / follow the build configuration".
struct LanguageToolSettings {
    QString compiler;
    QString interpreter;
    QString languageServer;
    QString formatter;
    /// One argument per line (quotes are kept as typed, so an argument may
    /// contain spaces without any further splitting).
    QStringList buildArgs;
    QString target;
    QString optimize;
    /// "NAME=value" per line, passed to the build process.
    QStringList environment;
    /// Comma-separated feature names (Cargo).
    QStringList features;
    bool noDefaultFeatures = false;
    /// Language standard / edition / release level (for example "2021").
    QString standard;
    /// Extra language-server arguments, one per line.
    QStringList serverArgs;
    /// Whether the plugin should start its language server at all.
    bool serverEnabled = true;
    /// Extra arguments when the project is run, one per line.
    QStringList runArgs;
};

namespace detail {

/// Splits a stored string into trimmed non-empty lines.
[[nodiscard]] inline QStringList trimmedLines(const QJsonValue& value)
{
    QStringList out;
    for (QString line : value.toString().split(QLatin1Char('\n'))) {
        line = line.trimmed();
        if (!line.isEmpty()) {
            out.append(line);
        }
    }
    return out;
}

}  // namespace detail

/// Reads the page values a plugin saved for itself. A missing file or an
/// unset key leaves the matching member empty, which every consumer treats
/// as "resolve it the old way".
[[nodiscard]] inline LanguageToolSettings loadLanguageToolSettings(
    const LightCpp::Plugin::IdeServices* services, const QString& pluginId,
    const QString& fileName = QStringLiteral("settings.json"))
{
    LanguageToolSettings out;
    if (services == nullptr || pluginId.isEmpty()) {
        return out;
    }
    const QString configRoot = services->pluginConfigRoot();
    if (configRoot.isEmpty()) {
        return out;
    }
    const LightCpp::Plugin::PluginStorage storage(
        QDir(configRoot).filePath(QStringLiteral("plugins")), pluginId);
    const QJsonObject values = storage.readJson(fileName);
    if (values.isEmpty()) {
        return out;
    }
    const auto text = [&values](const char* key) {
        return values.value(QLatin1String(key)).toString().trimmed();
    };
    out.compiler = text(ToolKeys::Compiler);
    out.interpreter = text(ToolKeys::Interpreter);
    out.languageServer = text(ToolKeys::LanguageServer);
    out.formatter = text(ToolKeys::Formatter);
    out.target = text(ToolKeys::BuildTarget);
    out.optimize = text(ToolKeys::BuildOptimize);
    out.standard = text(ToolKeys::BuildStandard);
    out.buildArgs = detail::trimmedLines(values.value(QLatin1String(ToolKeys::BuildArgs)));
    out.environment = detail::trimmedLines(values.value(QLatin1String(ToolKeys::BuildEnv)));
    out.serverArgs = detail::trimmedLines(values.value(QLatin1String(ToolKeys::ServerArgs)));
    out.serverEnabled =
        values.value(QLatin1String(ToolKeys::ServerEnabled)).toString()
            .compare(QLatin1String("off"), Qt::CaseInsensitive)
        != 0;
    out.runArgs = detail::trimmedLines(values.value(QLatin1String(ToolKeys::RunArgs)));
    out.noDefaultFeatures =
        values.value(QLatin1String(ToolKeys::BuildNoDefaultFeatures)).toBool(false);
    const QString features = text(ToolKeys::BuildFeatures);
    for (const QString& feature : features.split(QLatin1Char(','))) {
        const QString trimmed = feature.trimmed();
        if (!trimmed.isEmpty()) {
            out.features.append(trimmed);
        }
    }
    return out;
}

/// True when `configured` names a usable executable, or — when it is empty —
/// when one of `names` is found on PATH.
[[nodiscard]] inline bool configuredToolAvailable(
    const QString& configured, const QStringList& names)
{
    if (!configured.isEmpty()) {
        return QFileInfo(configured).isExecutable()
               || !findTool({configured}).isEmpty();
    }
    return !findTool(names).isEmpty();
}

/// The executable a plugin should run: the configured path when set,
/// otherwise the first of `names` on PATH, otherwise empty.
[[nodiscard]] inline QString resolveTool(const QString& configured,
                                         const QStringList& names)
{
    if (!configured.isEmpty()) {
        return configured;
    }
    return findTool(names);
}

// --- schema helpers -------------------------------------------------------

[[nodiscard]] inline LightCpp::Plugin::PluginSettingField pathField(
    const char* key, const QString& label, const QString& tooltip = {},
    const QString& placeholder = {})
{
    LightCpp::Plugin::PluginSettingField field;
    field.key = QLatin1String(key);
    field.label = label;
    field.kind = QStringLiteral("path");
    field.tooltip = tooltip;
    field.placeholder = placeholder;
    return field;
}

[[nodiscard]] inline LightCpp::Plugin::PluginSettingField textField(
    const char* key, const QString& label, const QString& defaultValue = {},
    const QString& tooltip = {}, const QString& placeholder = {})
{
    LightCpp::Plugin::PluginSettingField field;
    field.key = QLatin1String(key);
    field.label = label;
    field.kind = QStringLiteral("text");
    field.defaultValue = defaultValue;
    field.tooltip = tooltip;
    field.placeholder = placeholder;
    return field;
}

[[nodiscard]] inline LightCpp::Plugin::PluginSettingField multilineField(
    const char* key, const QString& label, const QString& defaultValue = {},
    const QString& tooltip = {}, const QString& placeholder = {})
{
    LightCpp::Plugin::PluginSettingField field;
    field.key = QLatin1String(key);
    field.label = label;
    field.kind = QStringLiteral("multiline");
    field.defaultValue = defaultValue;
    field.tooltip = tooltip;
    field.placeholder = placeholder;
    return field;
}

[[nodiscard]] inline LightCpp::Plugin::PluginSettingField choiceField(
    const char* key, const QString& label, const QStringList& options,
    const QString& defaultValue, const QString& tooltip = {})
{
    LightCpp::Plugin::PluginSettingField field;
    field.key = QLatin1String(key);
    field.label = label;
    field.kind = QStringLiteral("enum");
    field.options = options;
    field.defaultValue = defaultValue;
    field.tooltip = tooltip;
    return field;
}

[[nodiscard]] inline LightCpp::Plugin::PluginSettingField boolField(
    const char* key, const QString& label, const QString& tooltip = {})
{
    LightCpp::Plugin::PluginSettingField field;
    field.key = QLatin1String(key);
    field.label = label;
    field.kind = QStringLiteral("bool");
    field.defaultValue = QStringLiteral("false");
    field.tooltip = tooltip;
    return field;
}

/// Whether the build configuration ("Release", "Debug") asks for an
/// optimized build when the page leaves `build.optimize` on "auto".
[[nodiscard]] inline bool configurationIsRelease(const QString& configuration)
{
    return configuration.contains(QLatin1String("release"), Qt::CaseInsensitive);
}

/// Effective release flag: an explicit page choice wins over the selected
/// build configuration.
[[nodiscard]] inline bool wantsRelease(const QString& optimize,
                                       const QString& configuration)
{
    if (optimize.compare(QLatin1String("release"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (optimize.compare(QLatin1String("debug"), Qt::CaseInsensitive) == 0) {
        return false;
    }
    return configurationIsRelease(configuration);
}

}  // namespace LightCpp::Plugins::Support
