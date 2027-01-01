# LightCpp Plugin Capability Matrix

This document clarifies the boundary between the three plugin trees in this repository.

## 1. `manifests/` (Declarative Kernel Manifests)
- Declarative `plugin.json` descriptors validated by `tools/lightcpp_pm.py validate --strict`.
- Define capability IDs, dependency graphs, contribution points, and semantic versions shared with IDE and kernel implementations.

## 2. `plugins/ide/` (Qt 6 IDE Shared Plugins)
- Loaded dynamically by `LightCpp::Plugin::PluginManager` via `QPluginLoader`.
- Only directories referenced in `plugins/ide/CMakeLists.txt` (plus shared helper `Support/` and Lua scripts `lua/`) may exist.
- Legacy unbuilt directories `CppSupportPlugin` and `CxxLanguagePlugin` were consolidated into `CppBasePlugin` (`cpp-base` capability covering `lang-c`, `lang-cpp`, and `cpp-base`).
- Visual/UI extension points:
  - `ThemeProvider` (`API-01`) — declarative theme descriptors and surface QSS fragments.
  - `SurfaceBackgroundProvider` (`API-02`) — per-role backdrop specs and fault-isolated paint hooks.
  - `IdeUiExtension` (`API-04`) — unified area mounting with `SurfaceContext` (including `Area::BottomBar` and `Area::TitleBar`).
  - `TitleBarContent` (`UI-06`) — title/subtitle and optional frameless title bar accessory widget.
  - `DocumentFormatter` (`API-06`) — full buffer, file, selection range, config discovery, and format-on-save hooks. Implemented by `clang-core` (clang-format), by the language plugins whose manifests declare a `formatters` entry (gofmt, rustfmt, ruff/black, zig fmt, google-java-format, prettier for JSON/YAML/CSS/HTML/JavaScript/TypeScript), and by the BASIC/Pascal plugins. The command lines live in `plugins/ide/Support/LanguageFormatting.hpp`; the host picks the provider by the active file's pattern, so Format Document and format-on-save follow the buffer's language instead of assuming C/C++.
  - `DiagnosticsParser` (`API-03`) — one build-log grammar per toolchain, table-driven from `plugins/ide/Support/LanguageDiagnostics.hpp` (go build/vet, rustc/cargo short and block form, pyright/ruff/mypy, zig, javac/Maven, tsc/eslint, fbc, fpc). JSON, YAML, CSS, HTML and INI contribute no grammar on purpose: their problems arrive over LSP, so their parsers answer "not a diagnostic" for every line.
  - `DebuggerSupportProvider` (`API-07`) — protocol kind (`GdbMi` / `Dap` / `Console`), capabilities, data visualizers, and optional `DebugProtocolAdapter`. DAP profiles also declare their transport (`Stdio` / `Tcp`), the `{dapPort}` placeholder the host substitutes, and static `launchRequestDefaults` such as `type`/`mode`. The host owns the DAP session; Python (debugpy), Go (Delve) and JavaScript/TypeScript (js-debug) declare Tcp profiles, while the Visual Studio debugger (vsdbg) declares a Stdio profile started with `--interpreter=vscode`. It also answers the adapter's `startDebugging` reverse request, so js-debug's parent/child session model works: the second connection becomes the target session and inspection requests follow it.
  - `TestFrameworkProvider` & `CoverageProvider` (`API-08`) — structured JUnit XML / GoogleTest JSON parsers and line/branch coverage maps.

## 3. `plugins/kernel/` (Headless C++ Kernel Plugins)
- Built as native `MODULE` libraries via `plugins/kernel/CMakeLists.txt` (direct `add_subdirectory` and `foreach(... IN ITEMS ...)` language list).
- Loaded by the `lightcpp-pm` host via `dlopen` / `LoadLibrary` without requiring Qt Widgets.

## Regression Guards
`tests/test_pm.py` enforces:
- `test_no_unbuilt_orphan_ide_plugin_directories`
- `test_no_unbuilt_orphan_kernel_plugin_directories`
- `test_capability_matrix_doc_is_present`
