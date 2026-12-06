// ClangdLanguageServer — clangd's launch policy, as a plugin contribution.
//
// The host keeps the LSP client: JSON-RPC framing, the handshake, document
// synchronisation and process lifetime are the same for every server and are
// far too much to re-implement behind a plugin interface. What moves here is
// everything clangd-specific that used to sit inside LanguageServerClient:
//
//   * the "light" flags (no background index, no clang-tidy, PCH in memory),
//   * --fallback-style, from the user's clangd settings,
//   * how the compilation database is found and passed on,
//   * the compile_flags.txt fallback written when the project has no database.
//
// The point is not code motion for its own sake. Once clangd is a plugin,
// ccls can be another one — both claim C/C++ files, and the user's engine
// preference decides which plugin the host asks for a launch. A single
// hard-coded client could never do that.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageServer.hpp"

namespace LightCpp::Plugin::ClangCore {

class ClangdLanguageServer final : public LanguageServerProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] int priority() const override;
    [[nodiscard]] bool isAvailable() const override;
    [[nodiscard]] LanguageServerLaunch
    launch(const LanguageServerContext& context) const override;

    /// The executable a launch would use, given the user's override.
    /// Exposed for the plugin's own tests and for the settings page, which
    /// wants to show what will actually run rather than the raw setting.
    [[nodiscard]] static QString resolveProgram(const QString& toolPath);

    /// The flags clangd is started with, in order. Separated from launch()
    /// so the policy can be tested without touching the filesystem beyond
    /// the flags file that a toolchain actually needs.
    [[nodiscard]] static QStringList
    argumentsFor(const LanguageServerContext& context,
                 const QString& scratchDirectory);
};

}  // namespace LightCpp::Plugin::ClangCore
