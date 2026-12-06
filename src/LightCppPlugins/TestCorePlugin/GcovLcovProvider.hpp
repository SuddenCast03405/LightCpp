// Coverage as gcc/clang report it: lcov's .info records and gcov's .gcov text.
//
// Both are line-oriented text with a tiny grammar, and both are what a
// gcc/clang build can produce without any extra tooling (`--coverage` for the
// build, `gcov` for the text, `lcov -c -d . -o cov.info` for the records).
// Keeping the parsers in a plugin rather than the host means another format —
// llvm-cov's export, VS's .coveragexml — can be added without touching the
// test explorer.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugin::TestCore {

class GcovLcovProvider final : public CoverageProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QStringList formats() const override;
    [[nodiscard]] bool canParse(const QString& text) const override;
    [[nodiscard]] CoverageReport parse(const QString& text) const override;
};

}  // namespace LightCpp::Plugin::TestCore
