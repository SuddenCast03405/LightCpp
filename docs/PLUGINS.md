<!-- 由 tools/lightcpp_pm.py docs 生成，请勿手工编辑 -->

# 插件清单

共 **67** 个组件：55 个插件，12 个扩展包。

## 核心基础层

### `cpp-base` — C/C++ 基础

整个 C/C++ 插件生态的最底层强依赖：语法高亮、基础编译器支持（libclang / gcc / llvm / msvc 含 clang-cl）；仅当安装调试器插件时提供调试底层能力。

- 依赖：无
- 功能集：`lang.cpp`
- 平台：全平台
- 命令（2）：检查语法、切换断点

## 语言服务器与语言支持

### `asm` — 汇编支持

为 x86 系与 Arm 系汇编提供高亮与编译支持；其他架构不在支持范围内。

- 依赖：无
- 功能集：`lang.asm`
- 平台：全平台
- 命令（2）：格式化汇编文件、汇编当前文件
- 设置（1）：`lightcpp.asm.assemblerPath`

### `ccls` — ccls

另一套 C/C++ LSP 实现，与 clangd 共存，用户可在设置中选择其一作为当前项目的 LSP 引擎。

- 依赖：`cpp-base`
- 功能集：`intel.core`, `intel.nav`
- 平台：全平台
- 设置（1）：`lightcpp.lsp.engine`

### `clang-core` — Clang Core

基于 clangd 的 LSP 引擎，内置 clang-format 与 clang-tidy。单文件格式化优先调用 clangd 内置能力，多文件 / 项目级格式化调用独立 clang-format；打开项目时自动发现 .clang-format / .clang-tidy 并提供轻量设置页。

- 依赖：`cpp-base`
- 功能集：`lang.buildfile`, `clang.format`, `clang.tidy`, `clang.discovery`, `clang.settings`, `intel.core`, `intel.nav`, `analysis.engine`, `analysis.quality`
- 平台：全平台
- 命令（3）：格式化当前文件（clangd）、格式化整个项目（clang-format）、切换 clang-tidy 实时检查
- 设置（4）：`lightcpp.clangCore.tidy.enable`、`lightcpp.clangCore.format.style`、`lightcpp.clangCore.executable.clangd`、`lightcpp.clangCore.executable.clangTidy`

### `css` — CSS / SCSS / Less

CSS 语言生态插件：CSS / SCSS / Less 高亮、Sass / Less / PostCSS 编译、Stylelint 检查、Prettier 格式化与 vscode-css-language-server 语言服务。

- 依赖：`build-core`
- 功能集：`lang.css`, `build.css`, `intel.css`
- 平台：linux, darwin, win32
- 推荐：`git`（建议安装）；`terminal`（建议安装）
- 命令（3）：CSS: 编译、CSS: Stylelint 检查、CSS: 格式化
- 设置（8）：`lightcpp.css.sassPath`、`lightcpp.css.lesscPath`、`lightcpp.css.postcssPath`、`lightcpp.css.stylelintPath`、`lightcpp.css.prettierPath`、`lightcpp.css.entry`、`lightcpp.css.output`、`lightcpp.css.sourceMap`

### `go` — Go

Go 语言生态插件：Go 语法高亮、go.mod / go.work 项目后端与 go build/run/test/vet/generate 构建执行、gopls 语言服务器、gofmt 格式化、go vet 诊断解析、go test 测试适配与 Delve（DAP）调试后端。

- 依赖：`build-core`
- 功能集：`lang.go`, `build.go`, `intel.go`, `test.go`, `debug.go`
- 平台：linux, darwin, win32
- 命令（11）：go build、go run、go test、go test -race、go test -bench、go vet、go generate、go mod tidy、gofmt、go clean、go install
- 设置（12）：`lightcpp.go.executable`、`lightcpp.go.gopls.executable`、`lightcpp.go.gofmt.executable`、`lightcpp.go.delve.executable`、`lightcpp.go.goos`、`lightcpp.go.goarch`、`lightcpp.go.buildTags`、`lightcpp.go.goflags`、`lightcpp.go.toolchain`、`lightcpp.go.buildFlags`、`lightcpp.go.testFlags`、`lightcpp.go.vet.onSave`

### `html` — HTML

HTML 语言生态插件：语法高亮、html-validate 校验、Prettier 格式化、本地静态预览与 vscode-html-language-server 语言服务。

- 依赖：`build-core`
- 功能集：`lang.html`, `build.html`, `intel.html`
- 平台：linux, darwin, win32
- 推荐：`git`（建议安装）；`terminal`（建议安装）
- 命令（3）：HTML: 校验、HTML: 格式化、HTML: 本地预览
- 设置（5）：`lightcpp.html.prettierPath`、`lightcpp.html.validatePath`、`lightcpp.html.serverPath`、`lightcpp.html.previewPort`、`lightcpp.html.previewCommand`

### `ini` — INI / Properties / EditorConfig

INI 配置文件插件：INI / .properties / .editorconfig 高亮与结构校验、内置规范化格式化、EditorConfig 检查与 ini-language-server。

- 依赖：`build-core`
- 功能集：`lang.ini`, `build.ini`, `intel.ini`
- 平台：linux, darwin, win32
- 推荐：`git`（建议安装）；`terminal`（建议安装）
- 命令（2）：INI: 格式化、INI: 结构校验
- 设置（7）：`lightcpp.ini.serverPath`、`lightcpp.ini.separator`、`lightcpp.ini.trimTrailingWhitespace`、`lightcpp.ini.preserveBlankLines`、`lightcpp.ini.encoding`、`lightcpp.ini.lineEnding`、`lightcpp.ini.editorconfigCheckerPath`

### `java` — Java

Java 语言生态插件：Java 语法高亮、pom.xml / build.gradle / build.xml 项目后端、Maven / Gradle / Ant 构建、javac 编译与 --release 版本目标、jdtls 语言服务器、google-java-format 格式化、JUnit 5 测试适配与 JDI / jdb 调试后端。

- 依赖：`build-core`
- 功能集：`lang.java`, `build.java`, `intel.java`, `test.java`, `debug.java`
- 平台：linux, darwin, win32
- 命令（11）：构建项目、javac 编译、运行 main class、运行测试、清理构建产物、打包 jar / war、google-java-format 格式化、JDI 调试、mvn install、gradle build、ant build
- 设置（13）：`lightcpp.java.home`、`lightcpp.java.buildTool`、`lightcpp.java.release`、`lightcpp.java.maven.executable`、`lightcpp.java.gradle.executable`、`lightcpp.java.ant.executable`、`lightcpp.java.jdtls.executable`、`lightcpp.java.formatter.executable`、`lightcpp.java.jdb.executable`、`lightcpp.java.mainClass`、`lightcpp.java.buildArgs`、`lightcpp.java.testArgs`、`lightcpp.java.format.onSave`

### `javascript` — JavaScript

JavaScript 语言生态插件：Node / 浏览器项目识别、npm / pnpm / Yarn / Bun 包管理、Vite / Webpack / esbuild 构建、ESLint、Prettier、typescript-language-server 与 js-debug 调试。

- 依赖：`build-core`
- 功能集：`lang.javascript`, `build.javascript`, `intel.javascript`, `test.javascript`, `debug.javascript`
- 平台：linux, darwin, win32
- 推荐：`git`（建议安装）；`terminal`（建议安装）
- 命令（6）：JavaScript: 安装依赖、JavaScript: 启动开发服务器、JavaScript: 构建、JavaScript: 运行测试、JavaScript: ESLint 检查、JavaScript: 格式化
- 设置（12）：`lightcpp.javascript.nodePath`、`lightcpp.javascript.packageManager`、`lightcpp.javascript.installArgs`、`lightcpp.javascript.devScript`、`lightcpp.javascript.buildScript`、`lightcpp.javascript.testScript`、`lightcpp.javascript.env`、`lightcpp.javascript.nodeOptions`、`lightcpp.javascript.eslintPath`、`lightcpp.javascript.prettierPath`、`lightcpp.javascript.debugServerPath`、`lightcpp.javascript.browser`

### `json` — JSON / JSONC / JSONL

JSON 配置文件插件：JSON / JSONC / JSONL 高亮、JSON Schema 校验、Prettier 与 jq 格式化、jq 查询与 JSON / JSONL 互转、vscode-json-language-server。

- 依赖：`build-core`
- 功能集：`lang.json`, `build.json`, `intel.json`
- 平台：linux, darwin, win32
- 推荐：`git`（建议安装）；`terminal`（建议安装）
- 命令（4）：JSON: 格式化、JSON: 校验、JSON: jq 查询、JSON: JSON / JSONL 互转
- 设置（9）：`lightcpp.json.prettierPath`、`lightcpp.json.ajvPath`、`lightcpp.json.jqPath`、`lightcpp.json.schemaPath`、`lightcpp.json.schemaAssociations`、`lightcpp.json.allowComments`、`lightcpp.json.allowTrailingComma`、`lightcpp.json.formatJsonl`、`lightcpp.json.maxFileSize`

### `python` — Python

Python 语言生态插件：Python 语法高亮、pyproject.toml / setup.py / requirements.txt 项目后端、虚拟环境与 pip/poetry/uv 依赖管理、Python 构建运行、pyright 语言服务器、ruff/black 格式化、mypy 类型检查、pytest/unittest 测试适配与 debugpy（DAP）调试后端。

- 依赖：`build-core`
- 功能集：`lang.python`, `build.python`, `intel.python`, `test.python`, `debug.python`
- 平台：linux, darwin, win32
- 命令（11）：运行当前 Python 文件、pytest 运行全部、pytest 运行当前文件、安装依赖、以可编辑模式安装当前项目、创建虚拟环境、构建 wheel / sdist、ruff / flake8 检查、ruff format / black、mypy 类型检查、debugpy 调试当前文件
- 设置（12）：`lightcpp.python.interpreter`、`lightcpp.python.packageManager`、`lightcpp.python.venv`、`lightcpp.python.pyright.executable`、`lightcpp.python.ruff.executable`、`lightcpp.python.black.executable`、`lightcpp.python.mypy.executable`、`lightcpp.python.debugpy.module`、`lightcpp.python.extraArgs`、`lightcpp.python.testFlags`、`lightcpp.python.lint.onSave`、`lightcpp.python.format.onSave`

### `qt-cpp-core` — Qt C++ Core

Qt C++ 项目核心支持，内含 QMake 构建能力。

- 依赖：`cpp-base`, `qmake`, `build-core`
- 功能集：`qt.build`
- 平台：全平台
- 命令（4）：配置项目、构建项目、运行项目、关闭项目

### `qt-qml` — Qt QML

QML / JavaScript 语言支持与 Qt Quick 诊断。

- 依赖：`cpp-base`
- 功能集：`lang.qml`
- 平台：全平台
- 命令（3）：预览 QML、格式化 QML、QML 诊断

### `qt-ui` — Qt UI

.ui 设计文件预览与 .qrc 资源管理。

- 依赖：`cpp-base`
- 功能集：`lang.ui`
- 平台：全平台
- 命令（2）：预览 .ui 设计、管理 .qrc 资源

### `rust` — Rust

Rust 语言生态插件：Rust 语法高亮、Cargo.toml 项目后端与 cargo build/check/run/test/bench/clippy/fmt 构建执行、rust-analyzer 语言服务器、rustfmt 格式化、rustc/cargo 诊断解析与 cargo test 测试适配；调试复用 LLDB/GDB 调试器插件。

- 依赖：`build-core`
- 功能集：`lang.rust`, `build.rust`, `intel.rust`, `test.rust`, `debug.rust`
- 平台：linux, darwin, win32
- 推荐：`lldb`（自动安装）
- 命令（9）：cargo build、cargo check、cargo run、cargo test、cargo bench、cargo clippy、cargo fmt、cargo doc、cargo clean
- 设置（10）：`lightcpp.rust.cargo.executable`、`lightcpp.rust.rustc.executable`、`lightcpp.rust.rustAnalyzer.executable`、`lightcpp.rust.rustfmt.executable`、`lightcpp.rust.cargo.target`、`lightcpp.rust.cargo.features`、`lightcpp.rust.cargo.noDefaultFeatures`、`lightcpp.rust.toolchain`、`lightcpp.rust.cargo.extraArgs`、`lightcpp.rust.clippy.onSave`

### `typescript` — TypeScript

TypeScript 语言生态插件：tsconfig.json 项目识别、tsc / SWC / ts-node 编译、类型检查、ESLint、Prettier、typescript-language-server 与 Source Map 调试。

- 依赖：`build-core`
- 功能集：`lang.typescript`, `build.typescript`, `intel.typescript`, `test.typescript`, `debug.typescript`
- 平台：linux, darwin, win32
- 推荐：`javascript`（自动安装）；`git`（建议安装）；`terminal`（建议安装）
- 命令（7）：TypeScript: 安装依赖、TypeScript: 构建、TypeScript: 类型检查、TypeScript: 监听编译、TypeScript: 运行测试、TypeScript: ESLint 检查、TypeScript: 格式化
- 设置（10）：`lightcpp.typescript.tscPath`、`lightcpp.typescript.tsconfig`、`lightcpp.typescript.tscArgs`、`lightcpp.typescript.noEmit`、`lightcpp.typescript.swcPath`、`lightcpp.typescript.packageManager`、`lightcpp.typescript.eslintPath`、`lightcpp.typescript.prettierPath`、`lightcpp.typescript.debugServerPath`、`lightcpp.typescript.strict`

### `yaml` — YAML

YAML 配置文件插件：YAML 高亮、锚点与多文档、yaml-language-server、Schema Store、yamllint、Prettier 与 yq 查询 / 转换。

- 依赖：`build-core`
- 功能集：`lang.yaml`, `build.yaml`, `intel.yaml`
- 平台：linux, darwin, win32
- 推荐：`git`（建议安装）；`terminal`（建议安装）
- 命令（4）：YAML: 格式化、YAML: yamllint 检查、YAML: yq 查询、YAML: 转换为 JSON
- 设置（9）：`lightcpp.yaml.serverPath`、`lightcpp.yaml.yamllintPath`、`lightcpp.yaml.yqPath`、`lightcpp.yaml.prettierPath`、`lightcpp.yaml.schemaStore`、`lightcpp.yaml.schemas`、`lightcpp.yaml.yamllintConfig`、`lightcpp.yaml.multiDoc`、`lightcpp.yaml.anchors`

### `zig` — Zig

Zig 语言生态插件：Zig 语法高亮、build.zig / build.zig.zon 项目后端、zig build/run/test/install/fmt/cc、优化模式与 -Dtarget 交叉编译、zls 语言服务器、zig fmt 格式化与 zig test 测试适配；调试复用 LLDB/GDB 调试器插件。

- 依赖：`build-core`
- 功能集：`lang.zig`, `build.zig`, `intel.zig`, `test.zig`, `debug.zig`
- 平台：linux, darwin, win32
- 推荐：`lldb`（自动安装）
- 命令（7）：zig build、zig build -Doptimize=ReleaseFast、zig build run、zig build test、zig build install、zig fmt、zig cc 交叉编译
- 设置（8）：`lightcpp.zig.executable`、`lightcpp.zig.zls.executable`、`lightcpp.zig.optimize`、`lightcpp.zig.target`、`lightcpp.zig.jobs`、`lightcpp.zig.buildFlags`、`lightcpp.zig.testFlags`、`lightcpp.zig.fmt.onSave`

## 项目与构建系统核心框架

### `build-core` — 项目与构建系统核心

所有具体构建系统插件的前置核心框架：提供统一的项目管理接口、构建任务调度引擎，并向下分发项目/配置/工具链/执行/诊断/高级特性等标准化构建能力。

- 依赖：`cpp-base`
- 功能集：`project.core`, `build.config`, `build.toolchain`, `build.exec`, `build.diagnostics`, `build.advanced`
- 平台：全平台
- 命令（2）：运行构建任务、取消构建任务

## 具体项目 / 构建系统支持

### `bazel` — Bazel

解析 BUILD / WORKSPACE 文件并调用 Bazel 构建。

- 依赖：`cpp-base`, `build-core`
- 功能集：`lang.buildfile`
- 平台：全平台
- 命令（4）：配置项目、构建项目、运行项目、关闭项目
- 设置（1）：`lightcpp.bazel.path`

### `cmake` — CMake

解析 CMakeLists.txt 完成配置与构建；安装时自动连带安装 Ninja 作为默认生成器。

- 依赖：`cpp-base`, `build-core`
- 功能集：`lang.buildfile`
- 平台：全平台
- 推荐：`ninja`（自动安装）
- 命令（4）：配置 (CMake)、构建 (CMake)、清理 (CMake)、安装 (CMake)
- 设置（1）：`lightcpp.cmake.generator`

### `compile-commands` — compile_commands.json 导入

选择一个现成的 compile_commands.json，以「无构建系统」方式打开、配置并索引 C/C++ 项目。

- 依赖：`cpp-base`, `build-core`
- 平台：全平台
- 命令（1）：导入 compile_commands.json

### `custom-command` — 自定义命令

脱离标准构建系统，自定义编译/构建的 Shell 或批处理命令。

- 依赖：`cpp-base`, `build-core`
- 平台：全平台
- 命令（1）：运行自定义构建命令

### `devcpp` — Dev-C++ Project

解析 .dev 工程文件并构建；额外强依赖 Make & Makefile 插件。

- 依赖：`cpp-base`, `build-core`, `make`
- 平台：win32
- 命令（4）：配置项目、构建项目、运行项目、关闭项目
- 设置（1）：`lightcpp.devcpp.makePath`

### `make` — Make & Makefile

解析传统 Makefile 并执行构建；GNU 扩展包与 Dev-C++ 项目的必备依赖。

- 依赖：`cpp-base`, `build-core`
- 功能集：`lang.buildfile`
- 平台：全平台
- 命令（2）：构建 (make)、清理 (make)

### `meson` — Meson

解析 meson.build 完成配置与构建；安装时自动连带安装 Ninja 作为默认后端。

- 依赖：`cpp-base`, `build-core`
- 功能集：`lang.buildfile`
- 平台：全平台
- 推荐：`ninja`（自动安装）
- 命令（2）：配置 (Meson)、构建 (Meson)

### `ninja` — Ninja

直接读取并构建已有的 build.ninja。CMake / Meson 安装时自动连带安装，扩展包安装时一并安装，并作为推荐后端被联动调用。

- 依赖：`cpp-base`, `build-core`
- 功能集：`lang.buildfile`
- 平台：全平台
- 命令（4）：配置项目、构建项目、运行项目、关闭项目
- 设置（1）：`lightcpp.ninja.path`

### `qmake` — Qt QMake

解析 .pro / .pri 工程文件并驱动 qmake 构建，是 Qt C++ Core 的构建基础。

- 依赖：`cpp-base`, `build-core`
- 功能集：`lang.buildfile`
- 平台：全平台
- 命令（4）：配置项目、构建项目、运行项目、关闭项目
- 设置（1）：`lightcpp.qmake.path`

### `qt-cmake` — Qt CMake

Qt 6 的 CMake 集成（qt_add_executable / qt_add_library 识别）。

- 依赖：`cpp-base`, `build-core`, `cmake`
- 功能集：`qt.cmake`
- 平台：全平台
- 命令（4）：配置项目、构建项目、运行项目、关闭项目

### `vs-project` — Visual Studio Project

解析 .vcxproj / .sln 并通过 MSBuild 构建，支持 Windows 平台目标。

- 依赖：`cpp-base`, `build-core`
- 平台：win32
- 命令（4）：配置项目、构建项目、运行项目、关闭项目
- 设置（1）：`lightcpp.msbuild.path`

### `xcodebuild` — xcodebuild

解析 Xcode 工程并调用 xcodebuild 构建，仅 macOS。

- 依赖：`cpp-base`, `build-core`
- 平台：darwin
- 命令（4）：配置项目、构建项目、运行项目、关闭项目
- 设置（1）：`lightcpp.xcodebuild.path`

## 调试器

### `cdb` — Windows Debugger (CDB / WinDbg)

Windows 原生调试后端，基于 CDB / WinDbg 引擎，使用 natvis 可视化类型。

- 依赖：`cpp-base`
- 功能集：`debug.breakpoint`, `debug.control`, `debug.inspect`, `debug.attach`, `debug.symbols`, `debug.log`
- 平台：win32
- 命令（5）：启动调试、停止调试、继续执行、暂停执行、切换断点
- 设置（1）：`lightcpp.cdb.path`

### `gdb` — GDB

Linux / MinGW 场景的调试器后端，支持 core 文件、远程调试与 pretty-printer。

- 依赖：`cpp-base`
- 功能集：`debug.breakpoint`, `debug.control`, `debug.inspect`, `debug.attach`, `debug.symbols`, `debug.log`
- 平台：linux, win32
- 命令（5）：启动调试、停止调试、继续执行、暂停执行、切换断点
- 设置（1）：`lightcpp.gdb.path`

### `lldb` — LLDB

LLVM 生态调试器后端，支持 core 文件、远程调试与 pretty-printer。

- 依赖：`cpp-base`
- 功能集：`debug.breakpoint`, `debug.control`, `debug.inspect`, `debug.attach`, `debug.symbols`, `debug.log`
- 平台：linux, darwin, win32
- 命令（5）：启动调试、停止调试、继续执行、暂停执行、切换断点
- 设置（1）：`lightcpp.lldb.path`

### `vs-debugger` — Visual Studio Debugger

复用 Visual Studio 调试引擎，适用于 MSVC 工具链；与 Visual Studio Project 插件配合最佳。

- 依赖：`cpp-base`
- 功能集：`debug.breakpoint`, `debug.control`, `debug.inspect`, `debug.attach`, `debug.symbols`, `debug.log`
- 平台：win32
- 推荐：`vs-project`（建议安装）
- 命令（5）：启动调试、停止调试、继续执行、暂停执行、切换断点

## 工具与集成

### `boost-test` — Boost.Test

Boost.Test 适配器：解析 boost 单元测试输出。

- 依赖：`test-core`
- 功能集：`test.framework`
- 平台：全平台
- 命令（4）：刷新测试列表、运行全部测试、运行选中测试、查看覆盖率

### `catch2` — Catch2

Catch2 适配器：按标签过滤、解析断言失败位置。

- 依赖：`test-core`
- 功能集：`test.framework`
- 平台：全平台
- 命令（4）：刷新测试列表、运行全部测试、运行选中测试、查看覆盖率

### `ctest` — CTest

CTest 适配器：驱动 ctest -N 发现用例并解析测试结果。

- 依赖：`test-core`
- 功能集：`test.framework`
- 平台：全平台
- 命令（4）：刷新测试列表、运行全部测试、运行选中测试、查看覆盖率

### `doc-preview` — 文档预览

Markdown / reStructuredText 实时预览与内置浏览器。

- 依赖：无
- 功能集：`doc.preview`
- 平台：全平台
- 命令（3）：打开文档预览、刷新预览、导出 HTML

### `docs-core` — 文档与帮助

快速帮助、快捷键、插件文档、C/C++ 标准与第三方库文档、Doxygen 注释解析与 API 浏览。

- 依赖：无
- 功能集：`doc.core`
- 平台：全平台
- 命令（3）：打开文档中心、搜索文档、查看快捷键

### `git` — Git

完整的 Git 集成：克隆/打开仓库、分支与历史、合并与变基、冲突解决、子模块与 worktree、签名与认证。

- 依赖：无
- 功能集：`git.core`, `git.history`, `git.advanced`, `git.ui`, `git.auth`
- 平台：全平台
- 命令（6）：刷新 Git 状态、提交更改、查看提交历史、查看差异、初始化仓库、克隆仓库
- 设置（1）：`lightcpp.git.path`

### `gtest` — GoogleTest

GoogleTest 适配器：发现 TEST/TEST_F 用例并解析 gtest 输出。

- 依赖：`test-core`
- 功能集：`test.framework`
- 平台：全平台
- 命令（4）：刷新测试列表、运行全部测试、运行选中测试、查看覆盖率

### `hex-viewer` — Hex 查看器

二进制文件的十六进制查看与编辑。

- 依赖：无
- 功能集：`tool.runtime`
- 平台：全平台
- 命令（3）：以十六进制打开、跳转到偏移、保存修改
- 设置（1）：`lightcpp.hexViewer.bytesPerRow`

### `log-viewer` — 日志查看器

结构化日志查看、过滤与跟随（tail -f）。

- 依赖：无
- 功能集：`tool.runtime`
- 平台：全平台
- 命令（3）：跟随日志、停止跟随、设置过滤条件
- 设置（1）：`lightcpp.logViewer.maxLines`

### `lua` — Lua 脚本插件宿主

加载 plugins/lua 下的 Lua 脚本插件，提供沙箱、设置页、命令与 UI API，并在脚本保存后热重载。

- 依赖：无
- 功能集：`tool.lua`
- 平台：全平台
- 命令（2）：重新加载 Lua 插件、打开 Lua 插件目录
- 设置（4）：`lightcpp.lua.enabled`、`lightcpp.lua.scriptDirectory`、`lightcpp.lua.sandbox`、`lightcpp.lua.reloadOnSave`

### `media-preview` — 图像 / 资源预览

在编辑器内预览图像、字体与常见资源文件。

- 依赖：无
- 功能集：`tool.runtime`
- 平台：全平台
- 命令（3）：预览资源、放大、缩小

### `pkg-conan` — Conan 集成

集成 Conan 2 的 profile 与依赖解析，生成构建系统可消费的配置。

- 依赖：`build-core`
- 功能集：`tool.pkg`
- 平台：全平台
- 命令（3）：选择 Conan Profile、安装依赖、更新依赖
- 设置（1）：`lightcpp.conan.path`

### `pkg-hunter` — Hunter 集成

基于 CMake 的 Hunter 包管理集成。

- 依赖：`build-core`, `cmake`
- 功能集：`tool.pkg`
- 平台：全平台
- 命令（2）：安装 Hunter 依赖、更新依赖

### `pkg-native` — 系统包管理器

对接 apt / brew / winget 的系统级依赖安装与检测。

- 依赖：`build-core`
- 功能集：`tool.pkg`
- 平台：全平台
- 命令（2）：安装系统依赖、检测已安装依赖

### `pkg-vcpkg` — vcpkg 集成

检测并驱动 vcpkg 清单模式，向构建系统注入工具链文件与依赖信息。

- 依赖：`build-core`
- 功能集：`tool.pkg`
- 平台：全平台
- 命令（3）：安装 vcpkg 依赖、更新依赖、写入工具链文件
- 设置（1）：`lightcpp.vcpkg.path`

### `serial-terminal` — 串口终端

串口连接、收发与日志记录，面向嵌入式场景。

- 依赖：无
- 功能集：`tool.runtime`
- 平台：全平台
- 命令（4）：打开串口、关闭串口、发送数据、开始记录日志
- 设置（1）：`lightcpp.serial.baudRate`

### `terminal` — 终端与工具集成

命令面板、外部工具配置、运行/调试程序入口与 Shell 集成；内置终端在当前版本存在已知问题。

- 依赖：无
- 功能集：`tool.workbench`
- 平台：全平台
- 命令（3）：新建终端、运行任务、启动调试

### `test-core` — 测试核心

测试列表视图、运行/重跑、超时控制、输出解析与覆盖率（gcov / lcov）的统一框架。

- 依赖：无
- 功能集：`test.core`, `test.coverage`
- 平台：全平台
- 命令（4）：刷新测试列表、运行全部测试、运行选中测试、查看覆盖率

### `wsl` — WSL 集成

在 Windows 上以 WSL 发行版作为工具链与运行环境。

- 依赖：`cpp-base`
- 功能集：`tool.runtime`
- 平台：win32
- 命令（2）：在 WSL 中打开终端、选择 WSL 发行版
- 设置（1）：`lightcpp.wsl.distro`

## 扩展包

### `config-pack` — 配置文件扩展包

配置文件扩展包：一次安装 JSON / JSONC / JSONL、YAML、INI / Properties / EditorConfig 及 Git、终端。

- 依赖：`json`, `yaml`, `ini`, `git`, `terminal`
- 平台：linux, darwin, win32

### `cpp-extension-pack` — C/C++ 扩展包

面向现代 C/C++ 开发的一键安装集合，本身无业务逻辑，仅声明依赖。

- 依赖：`cpp-base`, `clang-core`, `ccls`, `build-core`, `cmake`, `make`, `meson`, `bazel`, `ninja`, `compile-commands`, `custom-command`, `asm`
- 平台：全平台

### `gnu-pack` — GNU 拓展包

GNU 工具链组合：C/C++ Core + Make + GDB。

- 依赖：`cpp-base`, `make`, `gdb`
- 平台：全平台

### `go-pack` — Go 扩展包

Go 开发起步集合：语言与构建、gopls、gofmt、go test、Delve 调试、Git 版本控制与终端集成，本身无业务逻辑，仅声明依赖。

- 依赖：`go`, `git`, `terminal`
- 平台：全平台

### `java-pack` — Java 扩展包

Java 开发起步集合：语言与构建、jdtls、google-java-format、JUnit、JDI 调试、Git 版本控制与终端集成，本身无业务逻辑，仅声明依赖。

- 依赖：`java`, `git`, `terminal`
- 平台：全平台

### `llvm-pack` — LLVM 拓展包

LLVM 工具链组合：C/C++ Base + Clang Core + Make + LLDB。

- 依赖：`cpp-base`, `clang-core`, `make`, `lldb`
- 平台：全平台

### `msvc-pack` — 微软 Windows 系统开发拓展包

Windows 原生开发组合：C/C++ Base + Visual Studio Project + CDB/WinDbg + Visual Studio Debugger。

- 依赖：`cpp-base`, `vs-project`, `cdb`, `vs-debugger`
- 平台：全平台

### `python-pack` — Python 扩展包

Python 开发起步集合：语言与构建、pyright、ruff/black、pytest、debugpy 调试、Git 版本控制与终端集成，本身无业务逻辑，仅声明依赖。

- 依赖：`python`, `git`, `terminal`
- 平台：全平台

### `qt-pack` — Qt C++ 扩展包

Qt 生态组合，需用户按需手动安装（不包含在 C/C++ 扩展包内）。

- 依赖：`qt-cpp-core`, `qt-cmake`, `qt-qml`, `qt-ui`
- 平台：全平台

### `rust-pack` — Rust 扩展包

Rust 开发起步集合：语言与构建、LLDB 调试、Git 版本控制与终端集成，本身无业务逻辑，仅声明依赖。

- 依赖：`rust`, `lldb`, `git`, `terminal`
- 平台：全平台

### `web-pack` — Web 开发扩展包

Web 开发扩展包：一次安装 HTML、CSS / SCSS / Less、JavaScript、TypeScript 及 Git、终端。

- 依赖：`html`, `css`, `javascript`, `typescript`, `git`, `terminal`
- 平台：linux, darwin, win32

### `zig-pack` — Zig 扩展包

Zig 开发起步集合：语言与构建、zls、zig fmt、zig test、LLDB 调试、Git 版本控制与终端集成，本身无业务逻辑，仅声明依赖。

- 依赖：`zig`, `lldb`, `git`, `terminal`
- 平台：全平台

