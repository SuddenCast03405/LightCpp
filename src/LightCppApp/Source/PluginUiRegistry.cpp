#include "LightCpp/App/PluginUiRegistry.hpp"

#include <QFileInfo>

namespace LightCpp::App
{

void PluginUiRegistry::add(QList<Entry>* list, const QString& pluginName,
                           void* provider)
{
    if (list == nullptr || provider == nullptr)
    {
        return;
    }
    Entry entry;
    entry.pluginName = pluginName;
    entry.order = nextOrder_++;
    entry.provider = provider;
    list->append(entry);
}

void PluginUiRegistry::registerStartupPage(
    const QString& pluginName, LightCpp::Plugin::StartupPageProvider* provider)
{
    add(&startupPages_, pluginName, provider);
}

void PluginUiRegistry::registerEditor(
    const QString& pluginName, LightCpp::Plugin::EditorProvider* provider)
{
    add(&editors_, pluginName, provider);
}

void PluginUiRegistry::registerFileDialog(
    const QString& pluginName, LightCpp::Plugin::FileDialogProvider* provider)
{
    add(&fileDialogs_, pluginName, provider);
}

void PluginUiRegistry::registerProjectTemplate(
    const QString& pluginName,
    LightCpp::Plugin::ProjectTemplateProvider* provider)
{
    add(&projectTemplates_, pluginName, provider);
}

void PluginUiRegistry::registerSettingsPage(
    const QString& pluginName, LightCpp::Plugin::SettingsPageProvider* provider)
{
    add(&settingsPages_, pluginName, provider);
}

void PluginUiRegistry::registerSideBar(
    const QString& pluginName, LightCpp::Plugin::SideBarProvider* provider)
{
    add(&sideBars_, pluginName, provider);
}

void PluginUiRegistry::registerTitleBar(
    const QString& pluginName, LightCpp::Plugin::TitleBarProvider* provider)
{
    add(&titleBars_, pluginName, provider);
}

void PluginUiRegistry::removePlugin(const QString& pluginName)
{
    const auto drop = [&pluginName](QList<Entry>* list)
    {
        list->erase(std::remove_if(list->begin(), list->end(),
                                   [&pluginName](const Entry& entry)
                                   { return entry.pluginName == pluginName; }),
                    list->end());
    };
    drop(&startupPages_);
    drop(&editors_);
    drop(&fileDialogs_);
    drop(&projectTemplates_);
    drop(&settingsPages_);
    drop(&sideBars_);
    drop(&titleBars_);
}

LightCpp::Plugin::StartupPageProvider* PluginUiRegistry::startupPage() const
{
    const Entry* best = nullptr;
    for (const Entry& entry : startupPages_)
    {
        const auto* provider = as<LightCpp::Plugin::StartupPageProvider>(entry);
        if (provider == nullptr)
        {
            continue;
        }
        if (best == nullptr)
        {
            best = &entry;
            continue;
        }
        const auto* current = as<LightCpp::Plugin::StartupPageProvider>(*best);
        if (provider->priority() > current->priority())
        {
            best = &entry;
        }
    }
    return best == nullptr ? nullptr
                           : as<LightCpp::Plugin::StartupPageProvider>(*best);
}

LightCpp::Plugin::EditorProvider*
PluginUiRegistry::editorFor(const QString& filePath) const
{
    const Entry* best = nullptr;
    for (const Entry& entry : editors_)
    {
        const auto* provider = as<LightCpp::Plugin::EditorProvider>(entry);
        if (provider == nullptr)
        {
            continue;
        }
        bool claims = false;
        for (const QString& pattern : provider->filePatterns())
        {
            if (matchesPattern(filePath, pattern))
            {
                claims = true;
                break;
            }
        }
        if (!claims)
        {
            continue;
        }
        if (best == nullptr)
        {
            best = &entry;
            continue;
        }
        const auto* current = as<LightCpp::Plugin::EditorProvider>(*best);
        if (provider->priority() > current->priority())
        {
            best = &entry;
        }
    }
    return best == nullptr ? nullptr
                           : as<LightCpp::Plugin::EditorProvider>(*best);
}

LightCpp::Plugin::FileDialogProvider* PluginUiRegistry::fileDialog() const
{
    // FileDialogProvider has no priority(): the last registration wins, which
    // lets a plugin override one the host installed earlier.
    if (fileDialogs_.isEmpty())
    {
        return nullptr;
    }
    return as<LightCpp::Plugin::FileDialogProvider>(fileDialogs_.last());
}

QList<LightCpp::Plugin::ProjectTemplateProvider*>
PluginUiRegistry::projectTemplates() const
{
    QList<Entry> sorted = projectTemplates_;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Entry& a, const Entry& b)
                     {
                         const auto* pa =
                             as<LightCpp::Plugin::ProjectTemplateProvider>(a);
                         const auto* pb =
                             as<LightCpp::Plugin::ProjectTemplateProvider>(b);
                         if (pa->priority() != pb->priority())
                         {
                             return pa->priority() > pb->priority();
                         }
                         return a.order < b.order;
                     });
    QList<LightCpp::Plugin::ProjectTemplateProvider*> out;
    for (const Entry& entry : sorted)
    {
        out.append(as<LightCpp::Plugin::ProjectTemplateProvider>(entry));
    }
    return out;
}

QList<LightCpp::Plugin::SettingsPageProvider*>
PluginUiRegistry::settingsPages() const
{
    QList<Entry> sorted = settingsPages_;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Entry& a, const Entry& b)
                     {
                         const auto* pa =
                             as<LightCpp::Plugin::SettingsPageProvider>(a);
                         const auto* pb =
                             as<LightCpp::Plugin::SettingsPageProvider>(b);
                         if (pa->priority() != pb->priority())
                         {
                             return pa->priority() > pb->priority();
                         }
                         return a.order < b.order;
                     });
    QList<LightCpp::Plugin::SettingsPageProvider*> out;
    for (const Entry& entry : sorted)
    {
        out.append(as<LightCpp::Plugin::SettingsPageProvider>(entry));
    }
    return out;
}

LightCpp::Plugin::SettingsPageProvider*
PluginUiRegistry::settingsPageForId(const QString& pageId) const
{
    LightCpp::Plugin::SettingsPageProvider* best = nullptr;
    for (const Entry& entry : settingsPages_)
    {
        auto* provider = as<LightCpp::Plugin::SettingsPageProvider>(entry);
        if (provider == nullptr || provider->pageId() != pageId)
        {
            continue;
        }
        if (best == nullptr || provider->priority() > best->priority())
        {
            best = provider;
        }
    }
    return best;
}

QList<LightCpp::Plugin::SideBarProvider*>
PluginUiRegistry::sideBarPanels(LightCpp::Plugin::SideBarSide side) const
{
    QList<Entry> sorted;
    for (const Entry& entry : sideBars_)
    {
        const auto* provider = as<LightCpp::Plugin::SideBarProvider>(entry);
        if (provider != nullptr && provider->side() == side)
        {
            sorted.append(entry);
        }
    }
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Entry& a, const Entry& b)
                     {
                         const auto* pa =
                             as<LightCpp::Plugin::SideBarProvider>(a);
                         const auto* pb =
                             as<LightCpp::Plugin::SideBarProvider>(b);
                         if (pa->priority() != pb->priority())
                         {
                             return pa->priority() > pb->priority();
                         }
                         return a.order < b.order;
                     });
    QList<LightCpp::Plugin::SideBarProvider*> out;
    for (const Entry& entry : sorted)
    {
        out.append(as<LightCpp::Plugin::SideBarProvider>(entry));
    }
    return out;
}

LightCpp::Plugin::TitleBarProvider* PluginUiRegistry::titleBar() const
{
    const Entry* best = nullptr;
    for (const Entry& entry : titleBars_)
    {
        const auto* provider = as<LightCpp::Plugin::TitleBarProvider>(entry);
        if (provider == nullptr)
        {
            continue;
        }
        if (best == nullptr)
        {
            best = &entry;
            continue;
        }
        const auto* current = as<LightCpp::Plugin::TitleBarProvider>(*best);
        if (provider->priority() > current->priority())
        {
            best = &entry;
        }
    }
    return best == nullptr ? nullptr
                           : as<LightCpp::Plugin::TitleBarProvider>(*best);
}

int PluginUiRegistry::providerCount() const
{
    return startupPages_.size() + editors_.size() + fileDialogs_.size() +
           projectTemplates_.size() + settingsPages_.size() + sideBars_.size() +
           titleBars_.size();
}

bool PluginUiRegistry::matchesPattern(const QString& filePath,
                                      const QString& pattern)
{
    if (pattern.isEmpty() || filePath.isEmpty())
    {
        return false;
    }
    if (pattern == QLatin1String("*"))
    {
        return true;
    }
    const QRegularExpression expression(
        QRegularExpression::wildcardToRegularExpression(pattern),
        QRegularExpression::CaseInsensitiveOption);
    if (!expression.isValid())
    {
        return false;
    }
    if (expression.match(filePath).hasMatch())
    {
        return true;
    }
    // "*.md" should claim ".../README.md" even though the wildcard does not
    // cross the directory separator.
    return expression.match(QFileInfo(filePath).fileName()).hasMatch();
}

} // namespace LightCpp::App
