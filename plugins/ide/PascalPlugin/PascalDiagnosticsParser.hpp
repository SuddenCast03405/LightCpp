// PascalDiagnosticsParser — the Free Pascal compiler (fpc / lazbuild) grammar.
//
// FPC prints `unit.pas(12,5) Error: message`; the column is optional and
// Fatal/Note/Hint are distinct severities. Driver-level messages such as
// `Fatal: Compilation aborted` carry no source location.

#pragma once

#include <QString>

#include "LightCpp/Plugin/LanguageSupport.hpp"

namespace LightCpp::Plugin::Pascal {

class PascalDiagnosticsParser final : public DiagnosticsParser {
public:
    [[nodiscard]] QString languageId() const override;
    bool parseLine(const QString& line, PluginDiagnostic* out) const override;
};

}  // namespace LightCpp::Plugin::Pascal
