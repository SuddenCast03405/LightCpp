// DebuggerSettings — the bridge between the Debugger settings page and a
// debug session.
//
// The settings model stores three opaque string lists per backend (arguments,
// symbol paths, environment). Turning those into what a session consumes —
// QProcessEnvironment entries, the symbol layer's SymbolSettings — is a
// mapping with rules of its own (drop malformed environment lines, cdb has no
// pretty-printer, a DAP adapter must not inherit gdb's environment), so it
// lives here as pure functions instead of inside the controller or the dialog.

#pragma once

#include "LightCpp/App/DebuggerController.hpp"
#include "LightCpp/Settings/SettingsTypes.hpp"
#include "LightCpp/Workbench/DebugSymbols.hpp"

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

namespace LightCpp::App::Debug {

/// "NAME=VALUE" -> {NAME, VALUE}. Splits at the first '=', because a value
/// may legitimately contain one (a connection string, a path list separator
/// is not a problem). Anything without a '=' or with an empty name yields an
/// empty pair.
[[nodiscard]] QPair<QString, QString> splitEnvironmentAssignment(
    const QString& text);

/// The usable entries of `assignments`, in order, trimmed. Malformed lines are
/// dropped: handing them to QProcessEnvironment would silently ignore them
/// anyway, and a test can see the difference.
[[nodiscard]] QList<QPair<QString, QString>> parseEnvironment(
    const QStringList& assignments);

/// The symbol-layer settings for one backend block.
///
/// cdb is the odd one: it has natvis instead of pretty-printers, so the flag
/// must not turn into a command there. Everything else (the extra symbol
/// directories) means the same thing to all three backends.
[[nodiscard]] LightCpp::Workbench::Debug::SymbolSettings symbolSettingsFor(
    LightCpp::Workbench::Debug::Backend backend,
    const LightCpp::Settings::DebuggerBackendSettings& settings);

/// Apply the block for the controller's current backend.
///
/// An unknown or DAP backend clears the values: a Python adapter must not
/// inherit the environment a gdb session was configured with, and there is no
/// console command batch to put symbol switches into.
void applyDebuggerSettings(const LightCpp::Settings::DebuggerService& service,
                           DebuggerController& controller);

}  // namespace LightCpp::App::Debug
