// UiExtension — the widget-level extension points a plugin can register with
// the IDE through IdeServices.
//
// These interfaces deliberately forward-declare QWidget instead of including
// QtWidgets: the plugin framework itself stays Core-only, and a plugin that
// wants to contribute UI already links Qt Widgets on its own. The provider
// objects are owned by the plugin; the IDE only keeps raw pointers and drops
// them again in removePluginUiExtensions().

#pragma once

#include <QString>
#include <QStringList>

class QWidget;

namespace LightCpp::Plugin
{

/// Where a plugin-contributed panel is shown. Left is the activity bar that
/// already carries Explorer/Git/Debug/Tests/Outline/Plugins; Right and
/// Bottom are created on demand the first time a plugin uses them.
enum class SideBarSide
{
    Left,
    Right,
    Bottom
};

/// Replaces (or supplements) the built-in Start Page tab.
///
/// The host picks the provider with the highest priority; ties go to the one
/// registered first. Returning nullptr from createPage() means "decline" and
/// the built-in page is used instead.
class StartupPageProvider
{
public:
    virtual ~StartupPageProvider() = default;

    [[nodiscard]] virtual QString title() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Ownership of the returned widget passes to the IDE.
    virtual QWidget* createPage(QWidget* parent) = 0;
};

/// Supplies the editor widget for the file patterns it claims.
///
/// This is the widget-level counterpart of SyntaxHighlighterProvider: the
/// latter only colours a CodeEditor, while this one replaces the editor
/// altogether. Returning nullptr from createEditor() declines the file and
/// the host falls back to its own CodeEditor.
class EditorProvider
{
public:
    virtual ~EditorProvider() = default;

    /// Glob patterns, e.g. {"*.md", "*.json"}, matched against the absolute
    /// path (and the bare file name). "*" claims everything.
    [[nodiscard]] virtual QStringList filePatterns() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Create the editor for `filePath`. Ownership passes to the IDE.
    virtual QWidget* createEditor(const QString& filePath, QWidget* parent) = 0;
    /// Persist the widget's content to `filePath`. The host has already
    /// resolved the path (Save As included), created parent directories is
    /// NOT implied. An error string is shown to the user on failure.
    virtual bool saveEditor(QWidget* editor, const QString& filePath,
                            QString* error) = 0;
    /// Whether the editor holds unsaved changes; drives the tab dot and the
    /// close/quit prompt.
    [[nodiscard]] virtual bool isModified(const QWidget* editor) const = 0;
};

/// Replaces the native file dialogs used by Open, Save As and folder pickers.
///
/// A provider that returns an empty string/list cancels the operation, which
/// is exactly what the native dialog's Cancel does.
class FileDialogProvider
{
public:
    virtual ~FileDialogProvider() = default;

    virtual QStringList openFiles(QWidget* parent, const QString& title,
                                  const QString& directory,
                                  const QString& filter) = 0;
    virtual QString saveFile(QWidget* parent, const QString& title,
                             const QString& directory,
                             const QString& filter) = 0;
    virtual QString directory(QWidget* parent, const QString& title,
                              const QString& directory) = 0;
};

/// Adds a "New Project..." entry (or replaces the built-in one).
///
/// The plugin owns the whole flow — template picker, directory chooser and
/// file creation. The host only supplies the parent widget and re-reads the
/// settings afterwards so a freshly written config is picked up.
class ProjectTemplateProvider
{
public:
    virtual ~ProjectTemplateProvider() = default;

    [[nodiscard]] virtual QString label() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    virtual bool createProject(QWidget* parent, QString* error) = 0;
};

/// Adds a page to the Settings dialog.
///
/// `pageId` "general", "toolchains" or "kits" replaces that built-in page;
/// any other id appends a new one. The highest priority provider wins when
/// several claim the same id.
class SettingsPageProvider
{
public:
    virtual ~SettingsPageProvider() = default;

    [[nodiscard]] virtual QString pageId() const = 0;
    [[nodiscard]] virtual QString title() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Ownership of the returned widget passes to the dialog.
    virtual QWidget* createPage(QWidget* parent) = 0;
};

/// Adds (or replaces) a panel in a side bar.
///
/// panelId "explorer", "git", "debug", "tests", "outline" or "plugins"
/// replaces that built-in left-side page; any other id appends a page.
class SideBarProvider
{
public:
    virtual ~SideBarProvider() = default;

    [[nodiscard]] virtual QString panelId() const = 0;
    [[nodiscard]] virtual QString title() const = 0;
    [[nodiscard]] virtual SideBarSide side() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Ownership of the returned widget passes to the IDE.
    virtual QWidget* createPanel(QWidget* parent) = 0;
};

/// Adds a custom title-bar strip to the window.
///
/// The widget is installed in a full-width row above the editor shell and
/// below the native chrome, which keeps the OS window controls and resizing
/// intact. Dragging the strip moves the window and double-clicking maximizes
/// it, so the widget can focus on drawing its own content. Returning nullptr
/// removes the strip.
class TitleBarProvider
{
public:
    virtual ~TitleBarProvider() = default;

    [[nodiscard]] virtual int priority() const { return 0; }
    /// Ownership of the returned widget passes to the IDE.
    virtual QWidget* createTitleBar(QWidget* parent) = 0;
};

} // namespace LightCpp::Plugin
