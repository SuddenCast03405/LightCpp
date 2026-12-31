// AboutInfo — what the About box shows, and the HTML it is rendered into.
//
// Split out of MainWindow because the text is worth a unit test (the compiler
// / ABI / version rows are a documented requirement, not cosmetic) and because
// the facts are all captured by CMake at configure time, which is easier to
// see when they are gathered into one struct first.
//
// Everything shown here is captured by CMake when the executable is
// configured: the Qt version, the compiler path/identity, and the compiler's
// complete version banner (`-v`, or bare `cl` for MSVC). Opening Help > About
// runs no process and reads no runtime state; the values are compiled in.

#pragma once

#include <QString>

namespace LightCpp::App {

/// The ABI recorded for the Qt build, e.g.
/// "Itanium C++ ABI (libstdc++) · 64-bit".
[[nodiscard]] QString qtAbiDescription();

/// The ABI recorded for the compiler that compiled this executable.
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
    /// Heading for the captured probe output ("Compiler -v output", or
    /// "Compiler output" for MSVC).
    QString compilerProbeTitle;
    /// Complete output of the build compiler's version probe, captured at
    /// configure time.
    QString compilerVerboseOutput;

    // Where the project is and how it is licensed. Plain data so the renderer
    // stays testable; buildAboutInfo() fills the project's real values.
    QString licenseName;    ///< e.g. "GNU General Public License v3.0"
    QString licenseUrl;     ///< the LICENSE file in the repository
    QString homepageUrl;    ///< project home (repository page)
    QString docsUrl;        ///< documentation directory
    QString releasesUrl;    ///< release list, the "check for updates" target
};

/// The complete About content, compiled in from LightCppBuildInfo.hpp.
[[nodiscard]] AboutInfo buildAboutInfo();

/// Render `info` as the About box's HTML body.
[[nodiscard]] QString aboutHtml(const AboutInfo& info);

}  // namespace LightCpp::App
