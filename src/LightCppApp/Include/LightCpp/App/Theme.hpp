// Theme — the IDE's full-token appearance model.
//
// "Minimal granularity" here means every painted region and every action
// icon is a named token: the menu bar, the toolbar, the status bar, the
// sidebar, the editor, the output panel, the tab bar, dialogs, buttons
// (normal / primary / danger), inputs, selections, borders and accents.
//
// Tokens are grouped into named themes. The list lives in
// <config>/theme.json together with the id of the selected theme; the user
// picks a theme and it is loaded and applied as a whole. A built-in theme
// with the id "default" is always present (first) and always follows the
// system palette — it cannot be deleted, renamed or overridden.

#pragma once

#include "LightCpp/Plugin/SurfaceRole.hpp"

#include <QColor>
#include <QJsonObject>
#include <QList>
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

/// One named theme: an id, a label and the token set it applies.
struct ThemeEntry {
    QString id;
    QString name;
    Tokens tokens;
};

/// The whole theme list plus the selected theme's id.
struct Store {
    QList<ThemeEntry> themes;
    QString currentId;
    /// Window compositing mode; Opaque keeps legacy behavior (UI-02).
    LightCpp::Plugin::WindowRenderMode renderMode =
        LightCpp::Plugin::WindowRenderMode::Opaque;
    double windowOpacity = 1.0;
    /// Optional frameless custom title bar; native OS frame is default (UI-06).
    bool useCustomTitleBar = false;
    /// Best-effort native OS blur hint (Windows DWM Mica/Acrylic) (UI-02).
    bool enableOsBlur = false;
    /// Per-surface background/opacity/tint overrides (UI-04).
    QMap<LightCpp::Plugin::SurfaceRole, LightCpp::Plugin::SurfaceRoleStyle>
        surfaceStyles;

    [[nodiscard]] bool hasVisualOverrides() const
    {
        if (renderMode != LightCpp::Plugin::WindowRenderMode::Opaque
            || windowOpacity < 0.999 || useCustomTitleBar || enableOsBlur) {
            return true;
        }
        for (const auto& style : surfaceStyles) {
            if (style.hasCustomVisuals()) {
                return true;
            }
        }
        return false;
    }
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

/// Read <config>/theme.json. The result always holds the built-in theme with
/// id "default" and name Default (system) at index 0, whose tokens are
/// defaults(); a missing or broken file therefore yields a usable store. A
/// legacy single-token-set file is read as one theme "custom" (named
/// "Custom") and selected. Duplicate ids are normalised to "theme-N".
[[nodiscard]] Store loadStore();

/// Write the store as
/// {"type":"theme","current":"<id>","themes":[{"id","name","colors","actionIcons"}]}.
/// The built-in "default" entry is always written first, with defaults().
void saveStore(const Store& store);

/// Tokens of theme `id`; an unknown id yields defaults(). The built-in
/// "default" always yields defaults(), never stored overrides.
[[nodiscard]] Tokens tokensFor(const Store& store, const QString& id);

/// Tokens of the current theme (compatibility helper).
[[nodiscard]] Tokens load();
/// Write `tokens` into the current theme (compatibility helper). The
/// built-in theme keeps tracking the system palette, so its edits are not
/// persisted.
void save(const Tokens& tokens);

/// The generated stylesheet for `tokens`.
[[nodiscard]] QString styleSheet(const Tokens& tokens);

/// Return all active semantic color tokens as a JSON object (API-05).
[[nodiscard]] QJsonObject tokenJson(const Tokens& tokens);

/// Validate and sanitize an untrusted plugin QSS fragment (UI-08 / API-03).
/// Returns empty string (and sets `reason` when provided) if rejected.
[[nodiscard]] QString sanitizeQssFragment(const QString& qss,
                                          QString* reason = nullptr);

/// Overlay QSS targeting standardized surface objectNames for translucent or
/// themed visual overrides. Empty when store has no visual overrides.
[[nodiscard]] QString surfaceOverlayStyleSheet(const Store& store);

/// Merge base theme QSS, host surface overlay QSS, and sanitized plugin QSS.
[[nodiscard]] QString composeStyleSheet(const QString& baseQss,
                                        const QString& overlayQss,
                                        const QStringList& pluginQssFragments);

/// Apply colours and per-action icon overrides to the running application.
void apply(QApplication* app, const Tokens& tokens);

/// Apply `store`/`id` with optional plugin QSS fragments and safe fallback.
bool applyStoreWithFallback(QApplication* app, const Store& store,
                            const QString& id,
                            const QStringList& pluginQssFragments = {},
                            QString* errorOut = nullptr);

/// Load, apply and return the stored theme. Call once at start-up.
Tokens applyStored(QApplication* app);

/// A settings page that picks, creates and edits themes; picking one applies
/// it live and every change is written to theme.json immediately.
QWidget* createSettingsPage(QWidget* parent);

}  // namespace LightCpp::App::Theme
