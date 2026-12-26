// PascalFormatter — the Pascal formatter command lines.
//
// Three tools are common in this ecosystem and none covers both halves of the
// interface equally:
//   * ptop ships with Free Pascal and can read `/dev/stdin` on POSIX;
//   * JCF and pasfmt format a file in place.
// The provider therefore uses ptop for the in-memory buffer where it can and
// JCF/pasfmt for in-place file formatting. A configured path is honoured for
// whichever half it supports.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageSupport.hpp"

namespace LightCpp::Plugin::Pascal {

class PascalFormatter final : public DocumentFormatter {
public:
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] bool isAvailable(const FormatOptions& options) const override;

    [[nodiscard]] FormatCommand
    commandForBuffer(const QString& filePath,
                     const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForFile(const QString& filePath,
                   const FormatOptions& options) const override;

private:
    [[nodiscard]] static QString resolveBufferProgram(
        const FormatOptions& options);
    [[nodiscard]] static QString resolveFileProgram(
        const FormatOptions& options);
};

}  // namespace LightCpp::Plugin::Pascal
