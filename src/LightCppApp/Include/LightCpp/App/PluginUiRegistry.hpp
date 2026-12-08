// PluginUiRegistry — the bookkeeping behind every widget-level extension
// point IdeServices exposes.
//
// MainWindow owns one and asks it "who supplies the startup page?", "which
// editor claims this file?" and so on. Keeping the selection rules here (and
// not inline in the window) makes them unit-testable without constructing a
// MainWindow: priority order, tie-breaking by registration order and glob
// matching are all pure functions.

#pragma once

#include "LightCpp/Plugin/UiExtension.hpp"

#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <algorithm>

namespace LightCpp::App
{

class PluginUiRegistry
{
public:
    void registerStartupPage(const QString& pluginName,
                             LightCpp::Plugin::StartupPageProvider* provider);
    void registerEditor(const QString& pluginName,
                        LightCpp::Plugin::EditorProvider* provider);
    void registerFileDialog(const QString& pluginName,
                            LightCpp::Plugin::FileDialogProvider* provider);
    void registerProjectTemplate(
        const QString& pluginName,
        LightCpp::Plugin::ProjectTemplateProvider* provider);
    void registerSettingsPage(const QString& pluginName,
                              LightCpp::Plugin::SettingsPageProvider* provider);
    void registerSideBar(const QString& pluginName,
                         LightCpp::Plugin::SideBarProvider* provider);
    void registerTitleBar(const QString& pluginName,
                          LightCpp::Plugin::TitleBarProvider* provider);

    /// Forget every provider registered under `pluginName`.
    void removePlugin(const QString& pluginName);

    [[nodiscard]] LightCpp::Plugin::StartupPageProvider* startupPage() const;
    /// The highest-priority provider whose patterns claim `filePath`.
    [[nodiscard]] LightCpp::Plugin::EditorProvider*
    editorFor(const QString& filePath) const;
    /// The provider to use for a file dialog, or nullptr for the native one.
    [[nodiscard]] LightCpp::Plugin::FileDialogProvider* fileDialog() const;
    /// Project template providers, best priority first.
    [[nodiscard]] QList<LightCpp::Plugin::ProjectTemplateProvider*>
    projectTemplates() const;
    /// All settings-page providers, best priority first. A provider that
    /// claims a built-in id replaces that page; any other id appends one.
    [[nodiscard]] QList<LightCpp::Plugin::SettingsPageProvider*>
    settingsPages() const;
    /// The best provider claiming `pageId`, or nullptr.
    [[nodiscard]] LightCpp::Plugin::SettingsPageProvider*
    settingsPageForId(const QString& pageId) const;
    /// Panels registered for one side, best priority first.
    [[nodiscard]] QList<LightCpp::Plugin::SideBarProvider*>
    sideBarPanels(LightCpp::Plugin::SideBarSide side) const;
    [[nodiscard]] LightCpp::Plugin::TitleBarProvider* titleBar() const;

    [[nodiscard]] int providerCount() const;

    /// Glob match used by editor providers. `pattern` supports `*` and `?`;
    /// a bare name pattern ("*.md") is matched against the file name as well
    /// as the whole path, so it does not have to spell the directory out.
    [[nodiscard]] static bool matchesPattern(const QString& filePath,
                                             const QString& pattern);

private:
    struct Entry
    {
        QString pluginName;
        int order = 0;
        void* provider = nullptr;
    };

    /// Append `provider`, remembering who owns it and when it arrived.
    void add(QList<Entry>* list, const QString& pluginName, void* provider);

    template <typename T> [[nodiscard]] static T* as(const Entry& entry)
    {
        return static_cast<T*>(entry.provider);
    }

    int nextOrder_ = 0;
    QList<Entry> startupPages_;
    QList<Entry> editors_;
    QList<Entry> fileDialogs_;
    QList<Entry> projectTemplates_;
    QList<Entry> settingsPages_;
    QList<Entry> sideBars_;
    QList<Entry> titleBars_;
};

} // namespace LightCpp::App
