// Theme — the IDE's full-token appearance model.
//
// "Minimal granularity" here means every painted region and every action
// icon is a named token: the menu bar, the toolbar, the status bar, the
// sidebar, the editor, the output panel, the tab bar, dialogs, buttons
// (normal / primary / danger), inputs, selections, borders and accents.
// Values are stored in <config>/theme.json and turned into a stylesheet, so
// the user can change one region without touching the others.

#pragma once

#include <QColor>
#include <QMap>
#include <QString>
#include <QStringList>

class QApplication;
class QWidget;

namespace LightCpp::App::Theme {

struct Tokens {
    QMap<QString, QColor> colors;
    /// Action objectName -> icon file. Empty entries are "no override".
    QMap<QString, QString> actionIcons;
};

/// Every colour token, in the order the settings page shows them.
struct ColorToken {
    QString key;
    QString label;
    QString group;
    /// QPalette role the default is derived from ("window", "base", ...).
    QString paletteRole;
};

[[nodiscard]] const QList<ColorToken>& colorTokens();
[[nodiscard]] Tokens defaults();
[[nodiscard]] Tokens load();
void save(const Tokens& tokens);

/// The generated stylesheet for `tokens`.
[[nodiscard]] QString styleSheet(const Tokens& tokens);

/// Apply colours and per-action icon overrides to the running application.
void apply(QApplication* app, const Tokens& tokens);

/// Load, apply and return the stored theme. Call once at start-up.
Tokens applyStored(QApplication* app);

/// A settings page that edits the tokens and applies them live. Changes are
/// written to theme.json immediately so a preview survives a restart.
QWidget* createSettingsPage(QWidget* parent);

}  // namespace LightCpp::App::Theme
