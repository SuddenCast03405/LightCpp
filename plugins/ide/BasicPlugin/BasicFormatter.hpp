// BasicFormatter — the FreeBASIC command lines `fbformat` supplies.
//
// fbformat reads FreeBASIC from stdin (with --stdin-filepath for config
// discovery) and writes the formatted text to stdout, which is exactly the
// buffer contract the IDE's CodeFormatter expects. In-place formatting uses
// -i.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageSupport.hpp"

namespace LightCpp::Plugin::Basic {

class BasicFormatter final : public DocumentFormatter {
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

    [[nodiscard]] static QString resolveProgram(const FormatOptions& options);
};

}  // namespace LightCpp::Plugin::Basic
