// Notification — the IDE's bottom-right prompt surface, as plugins see it.
//
// A plugin that cannot find the tool it needs (a language server, a compiler,
// an interpreter) explains the situation here instead of only logging it.
// Every action either runs a registered plugin command, opens the IDE's
// settings on the plugin's page, shows a plugin-authored HTML page, opens an
// external URL, downloads a portable tool, or starts an installer.
//
// The host is responsible for confirming every external effect with the user:
// a plugin can never launch a program, open a link or write a download
// without the user pressing the action and approving the prompt.

#pragma once

#include <QList>
#include <QString>

namespace LightCpp::Plugin {

struct NotificationAction {
    enum class Kind {
        Command,     ///< run the plugin command named by `payload`
        Settings,    ///< open Settings on the page titled `payload`
        Url,         ///< open `payload` in the browser (after confirmation)
        Html,        ///< show `payload` as a plugin-authored HTML page
        Download,    ///< download `payload` to a user-confirmed path
        RunInstaller ///< run `payload` (after confirmation)
    };

    QString label;
    Kind kind = Kind::Command;
    /// Command id, page title, URL, HTML, download URL or program path.
    QString payload;
    /// Suggested file name for Download actions (e.g. "clangd.zip").
    QString suggestedFileName;
    /// Shown before an external action runs; empty uses a generic text.
    QString confirmation;
};

struct Notification {
    /// Stable id inside the plugin, so repeating the same prompt replaces it
    /// instead of stacking duplicates.
    QString id;
    QString title;
    QString message;
    QList<NotificationAction> actions;
};

}  // namespace LightCpp::Plugin
