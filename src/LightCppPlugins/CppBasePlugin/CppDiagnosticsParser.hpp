// CppDiagnosticsParser — the C/C++ build-log grammar behind the
// DiagnosticsParser extension point.
//
// The grammar recognises four shapes, all of them attested in real toolchain
// output (see the .cpp for the reasoning behind each):
//
//   GNU/Clang:  <file>:<line>:<col>: error: <msg>        (col optional)
//   MSVC:       <file>(<line>[,<col>]): error C1234: <msg>
//   Driver:     <program>: error: <msg>                  (no location)
//   Build tool: make: *** ... / ninja: build stopped: ...
//
// Line and column come back 0-based, matching LSP and the IDE's internal
// convention; an empty file means "no source location".

#pragma once

#include <QString>

#include "LightCpp/Plugin/LanguageSupport.hpp"

namespace LightCpp::Plugin::CppBase {

class CppDiagnosticsParser final : public DiagnosticsParser {
public:
    [[nodiscard]] QString languageId() const override;

    /// True when `line` is a diagnostic report. `out` is only touched on a
    /// match, so a caller can reuse one buffer across a whole log.
    bool parseLine(const QString& line, PluginDiagnostic* out) const override;
};

}  // namespace LightCpp::Plugin::CppBase
