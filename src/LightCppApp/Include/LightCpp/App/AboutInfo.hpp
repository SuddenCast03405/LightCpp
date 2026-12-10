// AboutInfo — what the About box shows, and the HTML it is rendered into.
//
// Split out of MainWindow for two reasons: the text is worth a unit test (the
// compiler / ABI / version rows are a documented requirement, not cosmetic),
// and the values come from three different places — the application, Qt's own
// build, and whatever toolchain plugin is loaded — which is easier to see when
// they are gathered into one struct first.
//
// One rule holds throughout: the core never invents a compiler fact. Name,
// version, ABI and target come from a ToolchainProvider::describeCompiler()
// answer; when no plugin answers, the box says so instead of guessing from a
// file name.

#pragma once

#include <QString>

namespace LightCpp::App {

/// The ABI the *running Qt libraries* were built with, e.g.
/// "Itanium C++ ABI (libstdc++) · 64 位". Unlike the compiler rows this is a
/// property of this binary, so the core can answer it from its own
/// compile-time macros.
[[nodiscard]] QString qtAbiDescription();

struct AboutInfo {
    QString appVersion;

    QString qtVersion;
    /// See qtAbiDescription(); filled in by the caller so the struct stays a
    /// plain data holder.
    QString qtAbi;

    /// True when a compiler is configured for the active kit *and* a plugin
    /// could say something about it (even if only its path).
    bool hasCompiler = false;
    QString compilerName;
    QString compilerVersion;
    QString compilerAbi;
    QString compilerTarget;
    QString compilerPath;

    /// Name of the active kit, when there is one.
    QString kitName;
    /// True when at least one ToolchainProvider plugin is loaded. With none,
    /// the box explains that rather than showing empty compiler rows.
    bool hasToolchainPlugin = false;
};

/// Render `info` as the About box's HTML body.
[[nodiscard]] QString aboutHtml(const AboutInfo& info);

}  // namespace LightCpp::App
