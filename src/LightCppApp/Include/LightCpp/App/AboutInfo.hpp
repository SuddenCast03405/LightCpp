// AboutInfo — what the About box shows, and the HTML it is rendered into.
//
// Split out of MainWindow because the text is worth a unit test (the compiler
// / ABI / version rows are a documented requirement, not cosmetic) and the
// values come from two different places — the running Qt build and the
// compiler that compiled this executable — which is easier to see when they
// are gathered into one struct first.
//
// The compiler rows describe the *build* compiler, not the kit selected in
// the IDE. CMake bakes its path and identity into BuildInfo.hpp, and the box
// runs the compiler once to show the complete version banner (`-v`, or bare
// `cl` for MSVC). The active kit is shown separately and never substitutes
// for that answer.

#pragma once

#include <QString>

namespace LightCpp::App {

/// The ABI the *running Qt libraries* were built with, e.g.
/// "Itanium C++ ABI (libstdc++) · 64 位". Unlike the compiler rows this is a
/// property of this binary, so the core can answer it from its own
/// compile-time macros.
[[nodiscard]] QString qtAbiDescription();

/// The ABI of the compiler that compiled this executable. Same macro source
/// as qtAbiDescription(), kept separate because the two are different facts:
/// Qt may be built with another standard library than the compiler used now.
[[nodiscard]] QString compilerAbiDescription();

struct AboutInfo {
    QString appVersion;

    QString qtVersion;
    /// See qtAbiDescription(); filled in by the caller so the struct stays a
    /// plain data holder.
    QString qtAbi;

    /// True when CMake recorded a compiler for this build.
    bool hasCompiler = false;
    QString compilerName;
    QString compilerVersion;
    QString compilerAbi;
    QString compilerTarget;
    QString compilerPath;
    /// Heading for the captured probe output ("编译器 -v 输出" or
    /// "编译器输出" for MSVC).
    QString compilerProbeTitle;
    /// Complete output of the build compiler's version probe.
    QString compilerVerboseOutput;

    /// Name of the active kit, when there is one. Displayed separately; it
    /// does not replace the build-compiler rows.
    QString kitName;
};

/// Fill the build-compiler fields from BuildInfo.hpp and probe the compiler
/// once. The returned struct has no application or Qt fields set.
[[nodiscard]] AboutInfo buildCompilerInfo();

/// Render `info` as the About box's HTML body.
[[nodiscard]] QString aboutHtml(const AboutInfo& info);

}  // namespace LightCpp::App
