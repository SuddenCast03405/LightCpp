// CclsLanguageServer — ccls' launch policy.
//
// ccls exists in this IDE as the alternative C/C++ engine, so the interesting
// part is what makes it *different* from clangd rather than what they share.
// Two differences drive this file:
//
//   * ccls rejects clangd's command line outright — "--background-index" is
//     an "Unknown command line argument" and it exits before the handshake.
//     Everything it needs therefore goes into `--init=<json>`, which is also
//     the only place it accepts include paths.
//   * ccls reads a .ccls file from the project root itself. That file is the
//     project's own statement of how to index it, so the plugin does not
//     compete with it: it only supplies what the project could not know —
//     where the compilation database is, and which toolchain the user picked.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageServer.hpp"

namespace LightCpp::Plugin::Ccls {

class CclsLanguageServer final : public LanguageServerProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] int priority() const override;
    [[nodiscard]] bool isAvailable() const override;
    [[nodiscard]] LanguageServerLaunch
    launch(const LanguageServerContext& context) const override;

    [[nodiscard]] static QString resolveProgram(const QString& toolPath);
};

}  // namespace LightCpp::Plugin::Ccls
