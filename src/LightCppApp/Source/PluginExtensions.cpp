#include "LightCpp/App/PluginExtensions.hpp"

#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace LightCpp::App {

bool PluginExtensions::patternMatches(const QString& pattern,
                                      const QString& path)
{
    if (pattern.isEmpty()) {
        return false;
    }
    if (pattern == QLatin1String("*")) {
        return true;
    }
    // A wildcard is translated to a regular expression once per query: the
    // factory lists are short and a cache would only have to be invalidated.
    QString regex = QRegularExpression::escape(pattern);
    regex.replace(QLatin1String("\\*"), QLatin1String(".*"));
    regex.replace(QLatin1String("\\?"), QLatin1String("."));
    const QRegularExpression re(QStringLiteral("^%1$").arg(regex),
                                QRegularExpression::CaseInsensitiveOption);
    const QString name = QFileInfo(path).fileName();
    return re.match(name).hasMatch();
}

void PluginExtensions::setStartupPageFactory(
    const QString& plugin, std::function<QWidget*()> factory)
{
    if (!factory) {
        clearStartupPageFactory(plugin);
        return;
    }
    startupFactory_ = std::move(factory);
    startupPlugin_ = plugin;
}

void PluginExtensions::clearStartupPageFactory(const QString& plugin)
{
    if (startupPlugin_ == plugin) {
        startupFactory_ = nullptr;
        startupPlugin_.clear();
    }
}

bool PluginExtensions::hasStartupPageFactory() const
{
    return static_cast<bool>(startupFactory_);
}

QWidget* PluginExtensions::createStartupPage() const
{
    return startupFactory_ ? startupFactory_() : nullptr;
}

void PluginExtensions::registerEditorFactory(
    const QString& plugin, const QString& pattern,
    std::function<QWidget*(const QString& path, const QString& text)>
        factory)
{
    if (pattern.isEmpty() || !factory) {
        return;
    }
    editors_.append({plugin, pattern, std::move(factory)});
}

void PluginExtensions::removeEditorFactories(const QString& plugin)
{
    editors_.removeIf([&plugin](const EditorFactory& entry) {
        return entry.plugin == plugin;
    });
}

QWidget* PluginExtensions::createEditor(const QString& path,
                                        const QString& text) const
{
    for (const EditorFactory& entry : editors_) {
        if (!patternMatches(entry.pattern, path)) {
            continue;
        }
        if (QWidget* widget = entry.create(path, text)) {
            return widget;
        }
    }
    return nullptr;
}

void PluginExtensions::setFileDialogProvider(
    const QString& plugin,
    std::function<QStringList(LightCpp::Plugin::FileDialogKind kind,
                              const QString& title, const QString& directory,
                              const QString& filter)>
        provider)
{
    if (!provider) {
        clearFileDialogProvider(plugin);
        return;
    }
    // One replacement at a time: the newest one wins, regardless of which
    // plugin installed it, so two providers cannot fight over every dialog.
    dialogs_.clear();
    dialogs_.append({plugin, std::move(provider)});
}

void PluginExtensions::clearFileDialogProvider(const QString& plugin)
{
    dialogs_.removeIf([&plugin](const DialogProvider& entry) {
        return entry.plugin == plugin;
    });
}

bool PluginExtensions::hasFileDialogProvider() const
{
    return !dialogs_.isEmpty();
}

QStringList PluginExtensions::requestFileDialog(
    LightCpp::Plugin::FileDialogKind kind, const QString& title,
    const QString& directory, const QString& filter) const
{
    if (dialogs_.isEmpty()) {
        return {};
    }
    return dialogs_.last().provider(kind, title, directory, filter);
}

void PluginExtensions::registerProjectTemplate(
    const QString& plugin,
    const LightCpp::Plugin::ProjectTemplate& projectTemplate)
{
    if (projectTemplate.id.isEmpty() || !projectTemplate.create) {
        return;
    }
    // Same plugin + same id replaces in place, so a reload does not stack
    // duplicate entries in File > New Project.
    for (ProjectTemplateEntry& entry : templates_) {
        if (entry.plugin == plugin && entry.spec.id == projectTemplate.id) {
            entry.spec = projectTemplate;
            return;
        }
    }
    templates_.append({plugin, projectTemplate});
}

void PluginExtensions::removeProjectTemplates(const QString& plugin)
{
    templates_.removeIf([&plugin](const ProjectTemplateEntry& entry) {
        return entry.plugin == plugin;
    });
}

QList<PluginExtensions::ProjectTemplateEntry>
PluginExtensions::projectTemplates() const
{
    return templates_;
}

void PluginExtensions::registerSettingsPage(
    const QString& plugin, const LightCpp::Plugin::SettingsPageSpec& page)
{
    if (page.id.isEmpty() || !page.create) {
        return;
    }
    for (SettingsPageEntry& entry : settingsPages_) {
        if (entry.plugin == plugin && entry.spec.id == page.id) {
            entry.spec = page;
            return;
        }
    }
    settingsPages_.append({plugin, page});
}

void PluginExtensions::removeSettingsPages(const QString& plugin)
{
    settingsPages_.removeIf([&plugin](const SettingsPageEntry& entry) {
        return entry.plugin == plugin;
    });
}

QList<PluginExtensions::SettingsPageEntry>
PluginExtensions::settingsPages() const
{
    return settingsPages_;
}

}  // namespace LightCpp::App
