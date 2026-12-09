// PluginExtensions — the host-side registry behind the UI extension points on
// LightCpp::Plugin::IdeServices.
//
// The registry holds no widgets of its own: it stores the factories and value
// descriptions a plugin registers, and MainWindow turns them into tabs,
// menus and dialogs. Keeping it separate from the window is what makes the
// extension points testable without constructing the whole IDE.

#pragma once

#include "LightCpp/Plugin/Plugin.hpp"

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

class QWidget;

namespace LightCpp::App {

class PluginExtensions {
public:
    struct EditorFactory {
        QString plugin;
        QString pattern;
        std::function<QWidget*(const QString& path, const QString& text)>
            create;
    };

    struct DialogProvider {
        QString plugin;
        std::function<QStringList(LightCpp::Plugin::FileDialogKind kind,
                                  const QString& title,
                                  const QString& directory,
                                  const QString& filter)>
            provider;
    };

    struct ProjectTemplateEntry {
        QString plugin;
        LightCpp::Plugin::ProjectTemplate spec;
    };

    struct SettingsPageEntry {
        QString plugin;
        LightCpp::Plugin::SettingsPageSpec spec;
    };

    // --- start page ----------------------------------------------------------
    void setStartupPageFactory(const QString& plugin,
                               std::function<QWidget*()> factory);
    void clearStartupPageFactory(const QString& plugin);
    [[nodiscard]] bool hasStartupPageFactory() const;
    [[nodiscard]] QString startupPagePlugin() const { return startupPlugin_; }
    [[nodiscard]] QWidget* createStartupPage() const;

    // --- editors -------------------------------------------------------------
    /// True when `pattern` (a wildcard such as "*.md") claims `path`. "*"
    /// claims everything. Matching is case-insensitive and looks at the
    /// file name only.
    [[nodiscard]] static bool patternMatches(const QString& pattern,
                                             const QString& path);
    void registerEditorFactory(
        const QString& plugin, const QString& pattern,
        std::function<QWidget*(const QString& path, const QString& text)>
            factory);
    void removeEditorFactories(const QString& plugin);
    /// The first factory whose pattern claims `path`, or nullptr. A factory
    /// that returns nullptr for the request declines and the host falls
    /// through to the built-in editor.
    [[nodiscard]] QWidget* createEditor(const QString& path,
                                        const QString& text) const;
    [[nodiscard]] const QList<EditorFactory>& editorFactories() const
    {
        return editors_;
    }

    // --- file dialogs --------------------------------------------------------
    void setFileDialogProvider(
        const QString& plugin,
        std::function<QStringList(LightCpp::Plugin::FileDialogKind kind,
                                  const QString& title,
                                  const QString& directory,
                                  const QString& filter)>
            provider);
    void clearFileDialogProvider(const QString& plugin);
    [[nodiscard]] bool hasFileDialogProvider() const;
    /// Ask the most recently installed replacement. Empty when none is
    /// installed — the caller then opens the native dialog itself.
    [[nodiscard]] QStringList requestFileDialog(
        LightCpp::Plugin::FileDialogKind kind, const QString& title,
        const QString& directory, const QString& filter) const;

    // --- "create project" entries -------------------------------------------
    void registerProjectTemplate(const QString& plugin,
                                 const LightCpp::Plugin::ProjectTemplate&
                                     projectTemplate);
    void removeProjectTemplates(const QString& plugin);
    [[nodiscard]] QList<ProjectTemplateEntry> projectTemplates() const;

    // --- settings pages ------------------------------------------------------
    void registerSettingsPage(const QString& plugin,
                              const LightCpp::Plugin::SettingsPageSpec& page);
    void removeSettingsPages(const QString& plugin);
    [[nodiscard]] QList<SettingsPageEntry> settingsPages() const;

private:
    std::function<QWidget*()> startupFactory_;
    QString startupPlugin_;
    QList<EditorFactory> editors_;
    QList<DialogProvider> dialogs_;
    QList<ProjectTemplateEntry> templates_;
    QList<SettingsPageEntry> settingsPages_;
};

}  // namespace LightCpp::App
