// UiExtensions — the extension points through which a plugin contributes or
// replaces pieces of the IDE's own shell.
//
// The IDE core owns the window: tab management, the status bar, the settings
// store and the process machinery stay in the host. What is *not* the same
// between ecosystems is what those pieces show: a Rust plugin wants a
// Cargo-flavoured start page, a C++ template for "New Project", an extra
// settings page for its toolchain, and so on. Those answers live in plugins;
// the host only asks for them and lays them out.
//
// Every interface here is deliberately data-first and widget-returning: a
// plugin builds a QWidget it owns, and the host parents it into the shell.
// Nothing in this header makes the host link a plugin's code, and a missing
// provider degrades to the built-in behaviour.

#pragma once

#include <QList>
#include <QObject>  // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

class QMenu;
class QWidget;

namespace LightCpp::Plugin {

class IdeServices;

/// Where a plugin-supplied side panel lives. The host owns the splitter and
/// adds the panel as a tab on the matching edge, so a plugin never has to
/// know how the shell is arranged.
enum class SidebarArea { Left, Right, Bottom };

/// Replaces the built-in start page (the "Untitled" tab shown at launch).
///
/// The returned widget is parented into the editor tab stack and is the only
/// page shown while it is open — the built-in StartupPage is not created at
/// all when a provider answers. The provider can call IdeServices methods
/// (openFile / openFolder / createProject) from its buttons; the host connects
/// nothing on its behalf.
class StartupPageProvider {
public:
    virtual ~StartupPageProvider() = default;

    [[nodiscard]] virtual int priority() const { return 0; }
    /// Build the page. Ownership passes to the caller (parent it to `parent`).
    [[nodiscard]] virtual QWidget* createStartupPage(QWidget* parent) = 0;
};

/// The host-facing half of a plugin-created editor.
///
/// The plugin's widget remains its own; this handle is what the host uses for
/// the operations every tab must support (save, dirty state, go-to-line). The
/// handle may outlive the widget only if the plugin says so, so the host
/// destroys it with the tab.
class EditorHandle {
public:
    virtual ~EditorHandle() = default;

    [[nodiscard]] virtual QWidget* widget() = 0;
    [[nodiscard]] virtual QString text() const = 0;
    virtual void setText(const QString& text) = 0;
    [[nodiscard]] virtual bool isModified() const = 0;
    virtual void setModified(bool modified) = 0;
    virtual void gotoLine(int line) = 0;
    virtual void insertAtCursor(const QString& text) = 0;
};

/// Replaces/extends the editor area for the file types it claims.
///
/// The host asks editorFor(path) when opening a file; a provider that claims
/// the file builds the editor widget and the handle above. A file no provider
/// claims keeps the built-in code editor, which is the normal case for text
/// languages; the extension point exists for documents that are not text
/// (designers, binary viewers, notebooks).
class EditorProvider {
public:
    virtual ~EditorProvider() = default;

    /// Stable id, e.g. "rust-doc". Used in logs and the plugin panel.
    [[nodiscard]] virtual QString id() const = 0;
    /// Glob patterns this provider claims, e.g. {"*.rs"}.
    [[nodiscard]] virtual QStringList filePatterns() const = 0;
    /// Higher wins when several providers claim the same file.
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Create the editor for `filePath`. Ownership of the returned handle
    /// passes to the caller; the widget must be parented to `parent`.
    [[nodiscard]] virtual EditorHandle* createEditor(const QString& filePath,
                                                     QWidget* parent) = 0;
};

/// Replaces the host's file dialogs.
///
/// The host still performs the I/O; only the chooser is replaced. A provider
/// that is not active() is ignored, which lets a plugin keep its custom
/// dialog behind a setting. Every method returns an empty value to mean
/// "cancelled", matching QFileDialog.
class FileDialogProvider {
public:
    virtual ~FileDialogProvider() = default;

    [[nodiscard]] virtual int priority() const { return 0; }
    [[nodiscard]] virtual bool isActive() const { return true; }

    [[nodiscard]] virtual QStringList openFiles(QWidget* parent,
                                                const QString& title,
                                                const QString& filter) = 0;
    [[nodiscard]] virtual QString saveFile(QWidget* parent,
                                           const QString& title,
                                           const QString& suggestedPath,
                                           const QString& filter) = 0;
    [[nodiscard]] virtual QString openDirectory(QWidget* parent,
                                                const QString& title,
                                                const QString& startDirectory) = 0;
    [[nodiscard]] virtual QString openProjectFile(QWidget* parent,
                                                  const QString& title,
                                                  const QString& filter) = 0;
};

/// One row in the "Create Project" chooser.
struct ProjectTemplate {
    QString id;                  ///< unique within the plugin
    QString name;                ///< what the user reads, e.g. "Rust (Cargo)"
    QString description;         ///< one line under the name
    QString defaultProjectName;  ///< pre-filled in the name field
    QString descriptorFileName;  ///< e.g. "Cargo.toml"
};

/// Creates a new project on disk.
///
/// The host owns the wizard (name + directory), so the plugin never needs a
/// dialog of its own: it receives a target directory and a template id and
/// writes the descriptor plus starter sources. Returning the descriptor path
/// lets the host open the new project immediately.
class ProjectCreator {
public:
    virtual ~ProjectCreator() = default;

    /// Stable language id, e.g. "rust".
    [[nodiscard]] virtual QString languageId() const = 0;
    /// The templates this plugin offers. Empty means "cannot create".
    [[nodiscard]] virtual QList<ProjectTemplate> templates() const = 0;
    /// Create the project under `targetDirectory` (which the host has already
    /// created). Returns the absolute descriptor path, or empty on failure
    /// with `error` filled. `projectName` is the user's chosen name.
    [[nodiscard]] virtual QString createProject(const QString& targetDirectory,
                                                const QString& templateId,
                                                const QString& projectName,
                                                QString* error) = 0;
};

/// Adds a page to the Settings dialog.
///
/// The page is appended after the built-in General / Toolchains / Kits pages;
/// the host calls applySettings() when the user presses OK/Apply, after which
/// it re-reads the settings store. A plugin that writes through
/// IdeServices::updateSettingsDocument gets the same reload for free.
class SettingsPageProvider {
public:
    virtual ~SettingsPageProvider() = default;

    [[nodiscard]] virtual QString title() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Build the page. Ownership passes to the caller (parent it to `parent`).
    [[nodiscard]] virtual QWidget* createSettingsPage(QWidget* parent) = 0;
    /// Flush the page's widgets into whatever store the plugin uses.
    virtual void applySettings() {}
};

/// Adds a panel to one of the shell's edges (left activity bar, right dock,
/// or the bottom strip above the output).
///
/// The old shell only had a fixed left tab strip; a panel provider is how a
/// plugin adds, say, a Cargo targets view on the right without the host
/// knowing anything about Cargo.
class SidebarPanelProvider {
public:
    virtual ~SidebarPanelProvider() = default;

    [[nodiscard]] virtual QString title() const = 0;
    [[nodiscard]] virtual SidebarArea area() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Build the panel. Ownership passes to the caller.
    [[nodiscard]] virtual QWidget* createPanel(QWidget* parent) = 0;
};

/// Adds a top-level menu, or replaces the contents of one.
///
/// The host creates the QMenu, inserts it after `beforeMenuId` (empty appends
/// before Help), and calls populateMenu() once. Title replacement of existing
/// menus stays on IdeServices::setMenuTitle; this interface is for menus the
/// IDE does not know about.
class MenuBarProvider {
public:
    virtual ~MenuBarProvider() = default;

    [[nodiscard]] virtual QString menuId() const = 0;
    [[nodiscard]] virtual QString title() const = 0;
    /// Existing menu objectName to insert before; empty means "near the end".
    [[nodiscard]] virtual QString beforeMenuId() const { return {}; }
    [[nodiscard]] virtual int priority() const { return 0; }
    virtual void populateMenu(QMenu* menu, IdeServices* services) = 0;
};

/// Adds a widget directly above the editor tabs.
///
/// The host places the widget in the editor column, between the main toolbar
/// and the tab bar, with no margins of its own — the provider decides its own
/// padding. A judging plugin uses it for the strip that carries its menus,
/// submit buttons and progress text, which must stay attached to the editor
/// rather than floating in a side panel.
class EditorTopBarProvider {
public:
    virtual ~EditorTopBarProvider() = default;

    /// Stable id, used in logs and as the widget's objectName suffix.
    [[nodiscard]] virtual QString id() const = 0;
    /// Ordering hint; providers are laid out in load order.
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Build the bar. Ownership passes to the caller (parent it to `parent`).
    [[nodiscard]] virtual QWidget* createEditorTopBar(QWidget* parent) = 0;
};

/// Which half of the status bar a plugin widget joins.
enum class StatusBarArea { Left, Right };

/// Adds a plugin-owned widget to the IDE's status bar.
///
/// This is where a plugin reports its own state ("OJ: 3/10 passed", "Indexing
/// 42%"). The host owns the status bar; the plugin owns the widget and updates
/// it however it likes.
class StatusBarProvider {
public:
    virtual ~StatusBarProvider() = default;

    [[nodiscard]] virtual QString id() const = 0;
    [[nodiscard]] virtual StatusBarArea area() const
    {
        return StatusBarArea::Right;
    }
    /// Ordering hint; widgets are added in load order.
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Build the widget. Ownership passes to the caller.
    [[nodiscard]] virtual QWidget* createStatusBarWidget(QWidget* parent) = 0;
};

/// One button a plugin wants directly in the menu bar.
///
/// Unlike MenuBarProvider (which adds a dropdown), this is a plain clickable
/// item next to File/Edit/…, which is what "Submit to judge" needs.
struct MenuBarAction {
    QString id;       ///< unique within the plugin
    QString text;     ///< the label the user reads
    QString tooltip;  ///< optional hover text
    bool checkable = false;
    bool checked = false;
};

/// Contributes plain buttons to the menu bar.
class MenuBarActionProvider {
public:
    virtual ~MenuBarActionProvider() = default;

    /// Every button this plugin wants in the menu bar.
    [[nodiscard]] virtual QList<MenuBarAction> menuBarActions() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
    /// Called when one of the buttons is clicked.
    virtual void triggerMenuBarAction(const QString& id) = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::StartupPageProvider,
                    "org.lightcpp.StartupPageProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::EditorProvider,
                    "org.lightcpp.EditorProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::FileDialogProvider,
                    "org.lightcpp.FileDialogProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::ProjectCreator,
                    "org.lightcpp.ProjectCreator/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::SettingsPageProvider,
                    "org.lightcpp.SettingsPageProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::SidebarPanelProvider,
                    "org.lightcpp.SidebarPanelProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::MenuBarProvider,
                    "org.lightcpp.MenuBarProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::EditorTopBarProvider,
                    "org.lightcpp.EditorTopBarProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::StatusBarProvider,
                    "org.lightcpp.StatusBarProvider/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::MenuBarActionProvider,
                    "org.lightcpp.MenuBarActionProvider/1.0")
