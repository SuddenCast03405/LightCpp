// BasicDiagnosticsParser — the FreeBASIC compiler (fbc) grammar.
//
// fbc reports the file and line as `main.bas(12) error 42: ...`; warnings
// carry the warning level in parentheses after the number. Assembler and
// linker output that fbc forwards uses the GCC shape
// (`main.bas:12:5: error: ...`), so both are accepted.

#pragma once

#include <QString>

#include "LightCpp/Plugin/LanguageSupport.hpp"

namespace LightCpp::Plugin::Basic {

class BasicDiagnosticsParser final : public DiagnosticsParser {
public:
    [[nodiscard]] QString languageId() const override;
    bool parseLine(const QString& line, PluginDiagnostic* out) const override;
};

}  // namespace LightCpp::Plugin::Basic
