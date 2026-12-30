// CargoSupport — workspace membership, profiles and clippy diagnostics.
//
// The backend already reads the package name, the target kind and the
// feature flags it needs to build. The remaining Cargo knowledge is
// structured the same way:
//
//   * `[workspace] members` — which crates belong to the workspace, so the
//     host can switch between them without scanning the tree;
//   * `[profile.*]` — the named profiles and the settings that change how a
//     build behaves (opt-level, debug, lto);
//   * clippy's `--message-format=json` — one JSON object per diagnostic,
//     already carrying the file, line and column the Problems panel needs.
//
// Parsing TOML fully is not the goal: these are line-oriented keys inside
// known sections, which is all Cargo's own generated files use.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/PluginTypes.hpp"

namespace LightCpp::Plugins::Rust {

struct CargoWorkspace {
    QString root;  ///< directory holding the workspace Cargo.toml
    QStringList members;  ///< absolute crate directories
    QStringList defaultMembers;
    QString packageName;  ///< set for a non-virtual manifest
    bool virtualWorkspace = false;
};

[[nodiscard]] CargoWorkspace readCargoWorkspace(const QString& manifestPath);

struct CargoProfile {
    QString name;
    QString inherits;
    QString optLevel;
    bool debug = false;
    QString lto;  ///< "false" / "true" / "thin" / "fat"
};

[[nodiscard]] QList<CargoProfile> readCargoProfiles(const QString& manifestPath);

/// Diagnostics from `cargo clippy --message-format=json` (or `cargo check`).
/// Non-JSON lines are ignored: the human-readable rendering is already on
/// stderr and must not be duplicated.
[[nodiscard]] QList<LightCpp::Plugin::PluginDiagnostic> parseCargoDiagnostics(
    const QString& text);

}  // namespace LightCpp::Plugins::Rust
