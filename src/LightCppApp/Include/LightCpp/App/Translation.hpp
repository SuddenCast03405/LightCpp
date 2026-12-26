// Translation — language selection on top of Qt's own i18n machinery.
//
// The IDE does not invent a language layer: a QTranslator is installed for
// the application's own strings (<exe>/translations/lightcpp_<id>.qm) and a
// second one for Qt's built-in strings (qtbase_<id>.qm from the Qt
// installation). "system" follows the OS locale.

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::App::I18n {

struct Language {
    /// Stored identifier: "system", "en", "zh_CN".
    QString id;
    /// Name shown in the settings combo, in its own language.
    QString nativeName;
};

[[nodiscard]] QList<Language> languages();

/// The language the application is currently displaying.
[[nodiscard]] QString current();

/// Install (or remove) translators for `id`. "system" and "en" remove the
/// application translator and fall back to the source strings. Returns the
/// id that was actually installed. Call this before the first window is
/// built: Qt does not retranslate widgets that already exist, so swapping the
/// translator later leaves an open window half-translated.
QString install(const QString& id);

/// Convenience: the configured language id stored in preferences.
[[nodiscard]] QString configuredId();

}  // namespace LightCpp::App::I18n
