// LegacyLanguageService — moving the old preferences block into the plugin.
//
// Up to 0.2.0 the IDE kept the language-service switches in
// preferences.json's "languageService" object: whether clangd starts, which
// completion backend answers, whether the formatter runs on save, which
// fallback style it uses. Those are C/C++ facts, and the requirement is that
// they live in the C/C++ plugin's own file — so the first run after the move
// copies them across and takes them out of the preferences document.
//
// The two halves are pure functions over JSON on purpose: which value maps to
// which semantic slot is the kind of table that silently rots, and it can be
// checked without a window, a plugin or a disk.

#pragma once

#include <QHash>
#include <QJsonObject>
#include <QString>

namespace LightCpp::App {

/// The old block's values, keyed by semantic slot (LightCpp::Plugin::
/// Semantics). Booleans become "on"/"off", the plugin schema's enum spelling,
/// so the receiving field needs no special case. Keys absent from the block
/// are absent from the result.
[[nodiscard]] QHash<QString, QString> legacyLanguageServiceValues(
    const QJsonObject& preferences);

/// `preferences` with every key that legacyLanguageServiceValues() can carry
/// removed. An emptied "languageService" object is removed too, so a migrated
/// document does not keep a hollow block that looks like a bug.
/// `changed` is set when anything was actually removed.
[[nodiscard]] QJsonObject withoutLegacyLanguageService(
    const QJsonObject& preferences, bool* changed);

}  // namespace LightCpp::App
