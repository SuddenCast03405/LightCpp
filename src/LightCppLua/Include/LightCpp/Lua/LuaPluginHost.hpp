// LuaPluginHost — runs Lua scripts as first-class plugins.
//
// Each *.lua under <exe dir>/plugins/lua gets its own sandboxed Lua 5.4
// state (see LuaSandbox) and is adapted to the same Plugin interface the
// C++ plugins implement, so the PluginManager treats scripts and DLLs
// identically. The IDE's whitelisted surface is exposed as the global `ide`
// namespace, registered with LuaBridge 3 from free functions on LuaBridge
// namespaces — that is what makes the dot form below work; the colon form
// (`ide.ui:setMenuTitle(...)`) is not supported and fails as an argument
// error. Arguments are converted by LuaBridge, so strings and numbers are
// both accepted where a string is expected, while a table or nil is a script
// error. A member that does not exist reads as nil (scripts feature-detect
// that way); writing to one raises a script error.
//
//   -- logging ---------------------------------------------------------
//   ide.log(message, ...)            write a line to the Plugins channel
//
//   -- the active editor ----------------------------------------------
//   ide.editor.activePath()          the active tab's file path ("" if untitled)
//   ide.editor.text()                the whole buffer text
//   ide.editor.setText(text)         replace the buffer (marks it modified)
//   ide.editor.insert(text)          insert at the caret
//   ide.editor.gotoLine(line)        jump (0-based line)
//   ide.editor.fontFamily() / ide.editor.fontSize()
//   ide.editor.setFont(family, size) every open editor; empty/0 = default
//   ide.editor.background() / ide.editor.foreground()
//   ide.editor.setColors(bg, fg)     "paper and ink"; "#rrggbb" each
//   ide.editor.optionNames()         array of the display-switch names
//   ide.editor.option(name)          bool: is that switch on
//   ide.editor.setOption(name, bool) every open editor
//
//   -- menus, actions, panels, theme ----------------------------------
//   ide.ui.actionIds()               array of the action ids the IDE exposes
//   ide.ui.menuIds()                 array of the menu ids
//   ide.ui.panelIds()                array of panel ids
//   ide.ui.actionText(id) / ide.ui.setActionText(id, text)
//   ide.ui.menuTitle(id) / ide.ui.setMenuTitle(id, title)
//   ide.ui.actionShortcut(id) / ide.ui.setActionShortcut(id, sequence)
//   ide.ui.actionToolTip(id) / ide.ui.setActionToolTip(id, text)
//   ide.ui.setActionIcon(id, file)   file relative to the script's directory
//   ide.ui.restoreActionIcon(id)     put back the icon from before the script
//   ide.ui.setActionVisible(id, bool) / ide.ui.actionVisible(id)
//   ide.ui.panelVisible(id) / ide.ui.setPanelVisible(id, bool)
//   -- structural UI (new objects, removed on unload) ------------------
//   ide.ui.addMenu(id, parentMenuId, title)   returns the full menu id
//   ide.ui.addMenuItem(menuId, id, label, shortcut, fn)
//   ide.ui.addToolBarAction(id, label, iconFile, fn)
//   ide.ui.addTextPanel(id, title, text)      returns the full panel id
//   ide.ui.setTextPanelText(panelId, text)
//   ide.ui.addDialogText(dialogId, text)      label appended next time
//   ide.ui.removeWidgetTexts()                withdraw dialog translations now
//   ide.ui.menuBarIds()              the menus ON THE BAR, in bar order
//   ide.ui.setMenuBarOrder({...})    named ids first, the rest keep their order
//   ide.ui.toolBarActionIds()        the main tool bar's named actions, in order
//   ide.ui.setToolBarActionOrder({...})   separators and host widgets stay put
//                                    Both setters refuse the whole call on an
//                                    unknown or repeated id. menuBarIds() does
//                                    NOT list nested submenus; menuIds() does.
//   ide.ui.setWidgetTexts({ english = translated, ... })
//                                    register dialog translations; returns
//                                    false on an empty map or a protected key
//                                    ("(built-in default)" is a value, not a
//                                    label). Applied when the host next builds
//                                    a dialog, and withdrawn on unload.
//   ide.ui.syntaxColors()            table: role -> "#rrggbb"
//   ide.ui.setSyntaxColors(table)    recolour roles; unknown ones are ignored
//
//   -- data views (read-only snapshots) --------------------------------
//   ide.view.projectTree() / outline() / classBrowser()   JSON text
//   ide.view.tabTitles() / setTabTitle(index, title) / moveTab(from, to)
//   ide.view.completion() / debugger()                    JSON text
//   ide.view.findBarVisible() / findQuery() / setFindQuery(query)
//   ide.view.breadcrumbs()           outermost-first symbol chain
//   ide.view.encoding() / setEncoding(name)
//   ide.view.lineEnding() / setLineEnding(name)
//
//   -- output channels (the plugin's own) -----------------------------
//   ide.output.channelIds()          array of "<plugin>.<id>" keys
//   ide.output.openChannel(id, title)  create it; false if it already exists
//   ide.output.append(id, text)      write to it (opens nothing: no-op if absent)
//   ide.output.clearChannel(id) / ide.output.showChannel(id)
//   ide.output.closeChannel(id)      removes the channel for good
//
//   -- preferences (dot paths, JSON values) ---------------------------
//   ide.settings.keys()              array of the leaf paths that are stated
//   ide.settings.get(path)           native Lua value, or nil if not stated
//   ide.settings.set(path, value)    any JSON-able value; nil writes JSON null
//   ide.settings.clear(path)         drop the plugin's own statement
//   ide.settings.isSet(path)         bool: does the effective view state it
//
//   -- layout ----------------------------------------------------------
//   ide.layout.ids()                 array of the splitter ids
//   ide.layout.sizes(id)             array of the current sizes
//   ide.layout.setSizes(id, {...})   proportional request; Qt rescales to fit
//   ide.layout.tabPosition()         side-panel tab position, as text
//   ide.layout.setTabPosition(text)  "north"/"south"/"west"/"east"
//
//   -- status bar ------------------------------------------------------
//   ide.status.itemIds()             array of the built-in item ids
//   ide.status.itemText(id) / ide.status.setItemText(id, text)
//   ide.status.itemVisible(id) / ide.status.setItemVisible(id, bool)
//   ide.status.barVisible() / ide.status.setBarVisible(bool)
//   ide.status.message()             the current transient message
//   ide.status.show(text[, ms])      ms = 0 keeps it until cleared
//   ide.status.clear()               clears the line unconditionally
//   ide.status.addItem(id, text[, permanent])
//                                    returns the namespaced "<plugin>.<id>"
//                                    you must keep to address it later, or
//                                    nil when the host refused
//   ide.status.removeItem(id)        takes that namespaced id, or the bare one
//
// Every id in ide.status and ide.output is accepted in both forms — the bare
// id you passed in, and the namespaced one the host handed back — so
// `removeItem(addItem(...))` and `closeChannel(channelIds()[1])` work.
//
//   -- commands and snippets ------------------------------------------
//   ide.commands.register(id, label, function)        menu entry
//   ide.commands.registerShortcut(shortcut, id, label, function)
//   ide.snippets.register(id, body)  a command inserting `body` at the caret
//
// Anything a script changes through these is journaled and put back when the
// plugin is unloaded — with two exceptions worth knowing: the editor's text
// (`setText` / `insert` / `gotoLine`) is not journaled, and text already
// written into an output channel survives the channel being closed.
//
// Script contract: the file defines a `plugin` table (name/version) and
// optional lifecycle hooks `plugin.onInit()` / `plugin.onShutdown()`; the
// global `ide` is present from load time. Everything the script does —
// including load-time execution and every callback — runs inside the
// sandbox budgets.

#pragma once

#include "LightCpp/Lua/LuaSandbox.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

#include <QString>
#include <QStringList>

#include <memory>

namespace LightCpp::Plugin {
class PluginManager;
}

namespace LightCpp::Lua {

/// One Lua script loaded as a plugin. Construction executes the script
/// (with budgets); initialize() runs plugin.onInit(), shutdown() runs
/// plugin.onShutdown() and then closes the state.
class LuaPlugin final : public ::LightCpp::Plugin::Plugin {
public:
    /// Defined in the cpp: the sandbox plus the `ide` binding objects.
    class Impl;

    ~LuaPlugin() override;

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(::LightCpp::Plugin::IdeServices* services) override;
    void shutdown() override;

private:
    friend class LuaPluginHost;
    explicit LuaPlugin(std::unique_ptr<Impl> impl);

    std::unique_ptr<Impl> impl_;
    QString name_;
    QString version_;
    QString publisher_;
};

class LuaPluginHost {
public:
    struct LoadResult {
        std::unique_ptr<LuaPlugin> plugin;
        QString error;
    };

    /// Load one script: create its sandbox, register the `ide` API and
    /// execute the file. The plugin object is constructed even when
    /// initialize() later fails, so the manager can drop it uniformly.
    static LoadResult loadPlugin(const QString& filePath,
                                 ::LightCpp::Plugin::IdeServices* services,
                                 const SandboxLimits& limits = {});

    /// Load every *.lua in `directory` (sorted by file name) and register
    /// the successful ones with `manager`. Scripts whose bare file name is
    /// listed in `disabledFileNames` are skipped. Returns one error string
    /// per failed script.
    static QStringList loadPluginsFromDirectory(
        const QString& directory, ::LightCpp::Plugin::IdeServices* services,
        ::LightCpp::Plugin::PluginManager* manager,
        const SandboxLimits& limits = {},
        const QStringList& disabledFileNames = {});
};

}  // namespace LightCpp::Lua
