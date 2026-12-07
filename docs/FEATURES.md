<!-- 由 tools/lightcpp_pm.py docs 生成，请勿手工编辑 -->

# 功能目录

规划中的每一条能力都登记在此，并用 `plugins` / `except` 标注归属，`tools/lightcpp_pm.py validate` 会强制要求所有 `required` 功能有归属。

## 语言与编辑器基础

| 功能 ID                      | 说明                                                                                                              | 状态 | 归属插件                                                          |
|------------------------------|-------------------------------------------------------------------------------------------------------------------|------|-------------------------------------------------------------------|
| `lang.cpp.highlight`         | C/C++ 语法高亮                                                                                                    | 目标 | `cpp-base`                                                        |
| `lang.asm.highlight`         | 汇编语法高亮（x86 / Arm）                                                                                         | 目标 | `asm`                                                             |
| `lang.asm.compile`           | 汇编文件编译与目标文件产出                                                                                        | 目标 | `asm`                                                             |
| `lang.asm.limit`             | 非 x86/Arm 架构不提供汇编支持（规划约束）                                                                         | 目标 | `asm`                                                             |
| `lang.buildfile.highlight`   | 构建描述文件高亮（CMakeLists.txt / *.cmake / Makefile / *.ninja / meson.build / BUILD / .clangd / .clang-format） | 目标 | `cmake`, `meson`, `make`, `ninja`, `bazel`, `qmake`, `clang-core` |
| `lang.rust.highlight`        | Rust 语法高亮                                                                                                     | 目标 | `rust`                                                            |
| `lang.rust.snippets`         | Rust 代码片段与模板                                                                                               | 目标 | `rust`                                                            |
| `lang.rust.outline`          | Rust 代码大纲                                                                                                     | 目标 | `rust`                                                            |
| `lang.rust.doc`              | rustdoc 注释与文档提示                                                                                            | 目标 | `rust`                                                            |
| `lang.go.highlight`          | Go 语法高亮                                                                                                       | 目标 | `go`                                                              |
| `lang.go.snippets`           | Go 代码片段与模板                                                                                                 | 目标 | `go`                                                              |
| `lang.go.outline`            | Go 代码大纲                                                                                                       | 目标 | `go`                                                              |
| `lang.go.doc`                | godoc 注释与文档提示                                                                                              | 目标 | `go`                                                              |
| `lang.python.highlight`      | Python 语法高亮                                                                                                   | 目标 | `python`                                                          |
| `lang.python.snippets`       | Python 代码片段与模板                                                                                             | 目标 | `python`                                                          |
| `lang.python.outline`        | Python 代码大纲                                                                                                   | 目标 | `python`                                                          |
| `lang.python.doc`            | docstring 注释与文档提示                                                                                          | 目标 | `python`                                                          |
| `lang.zig.highlight`         | Zig 语法高亮                                                                                                      | 目标 | `zig`                                                             |
| `lang.zig.snippets`          | Zig 代码片段与模板                                                                                                | 目标 | `zig`                                                             |
| `lang.zig.outline`           | Zig 代码大纲                                                                                                      | 目标 | `zig`                                                             |
| `lang.zig.doc`               | 文档注释与文档提示                                                                                                | 目标 | `zig`                                                             |
| `lang.java.highlight`        | Java 语法高亮                                                                                                     | 目标 | `java`                                                            |
| `lang.java.snippets`         | Java 代码片段与模板                                                                                               | 目标 | `java`                                                            |
| `lang.java.outline`          | Java 代码大纲                                                                                                     | 目标 | `java`                                                            |
| `lang.java.doc`              | Javadoc 注释与文档提示                                                                                            | 目标 | `java`                                                            |
| `lang.html.highlight`        | HTML 语法高亮                                                                                                     | 目标 | `html`                                                            |
| `lang.html.nesting`          | 标签嵌套与自动闭合                                                                                                | 目标 | `html`                                                            |
| `lang.css.highlight`         | CSS 语法高亮                                                                                                      | 目标 | `css`                                                             |
| `lang.css.scss`              | SCSS 语法支持                                                                                                     | 目标 | `css`                                                             |
| `lang.css.less`              | Less 语法支持                                                                                                     | 目标 | `css`                                                             |
| `lang.javascript.highlight`  | JavaScript 语法高亮                                                                                               | 目标 | `javascript`                                                      |
| `lang.javascript.jsx`        | JSX / TSX 高亮                                                                                                    | 目标 | `javascript`                                                      |
| `lang.javascript.modules`    | ESM / CommonJS 识别                                                                                               | 目标 | `javascript`                                                      |
| `lang.javascript.snippets`   | 常用代码片段                                                                                                      | 目标 | `javascript`                                                      |
| `lang.typescript.highlight`  | TypeScript 语法高亮                                                                                               | 目标 | `typescript`                                                      |
| `lang.typescript.tsx`        | TSX 支持                                                                                                          | 目标 | `typescript`                                                      |
| `lang.typescript.modules`    | ESM / CommonJS 与类型模块                                                                                         | 目标 | `typescript`                                                      |
| `lang.typescript.decorators` | 装饰器语法                                                                                                        | 目标 | `typescript`                                                      |
| `lang.typescript.docs`       | JSDoc / TSDoc 支持                                                                                                | 目标 | `typescript`                                                      |
| `lang.json.highlight`        | JSON 语法高亮                                                                                                     | 目标 | `json`                                                            |
| `lang.json.jsonc`            | JSONC 注释与尾逗号                                                                                                | 目标 | `json`                                                            |
| `lang.json.jsonl`            | JSONL / NDJSON 逐行识别                                                                                           | 目标 | `json`                                                            |
| `lang.yaml.highlight`        | YAML 语法高亮                                                                                                     | 目标 | `yaml`                                                            |
| `lang.yaml.anchors`          | 锚点与别名                                                                                                        | 目标 | `yaml`                                                            |
| `lang.yaml.multi-doc`        | 多文档分隔                                                                                                        | 目标 | `yaml`                                                            |
| `lang.ini.highlight`         | INI 语法高亮                                                                                                      | 目标 | `ini`                                                             |
| `lang.ini.properties`        | .properties 支持                                                                                                  | 目标 | `ini`                                                             |
| `lang.ini.editorconfig`      | .editorconfig 支持                                                                                                | 目标 | `ini`                                                             |
| `lang.ini.sections`          | 节与键值结构                                                                                                      | 目标 | `ini`                                                             |
| `lang.ini.comments`          | 注释与转义                                                                                                        | 目标 | `ini`                                                             |

## 项目与文件管理

| 功能 ID            | 说明                              | 状态 | 归属插件     |
|--------------------|-----------------------------------|------|--------------|
| `project.create`   | 新建项目 / 打开项目 / 项目模板    | 目标 | `build-core` |
| `project.tree`     | 项目树 / 文件树 / 目录监视        | 目标 | `build-core` |
| `project.file.ops` | 添加文件 / 删除文件 / 重命名文件  | 目标 | `build-core` |
| `project.targets`  | 项目依赖关系 / 目标 (Target) 管理 | 目标 | `build-core` |

## 构建配置与执行

| 功能 ID                           | 说明                                                         | 状态   | 归属插件     |
|-----------------------------------|--------------------------------------------------------------|--------|--------------|
| `build.config.configuration`      | 项目配置 / 多构建配置 (Debug / Release / RelWithDebInfo)     | 目标   | `build-core` |
| `build.config.platform`           | 多目标平台支持                                               | 目标   | `build-core` |
| `build.config.runtime`            | 环境变量 / 工作目录 / 命令行参数配置                         | 目标   | `build-core` |
| `build.toolchain.cross`           | 交叉编译配置 / 交叉编译工具链配置                            | 目标   | `build-core` |
| `build.toolchain.detect`          | 工具链检测 / 编译器检测                                      | 目标   | `build-core` |
| `build.toolchain.standard`        | 标准选择 (C / C++ Standard)                                  | 目标   | `build-core` |
| `build.toolchain.defines`         | 宏定义管理                                                   | 目标   | `build-core` |
| `build.toolchain.includes`        | Include 路径管理                                             | 目标   | `build-core` |
| `build.toolchain.libs`            | 链接库管理                                                   | 目标   | `build-core` |
| `build.toolchain.flags`           | 编译选项管理                                                 | 目标   | `build-core` |
| `build.exec.build`                | 本地构建                                                     | 目标   | `build-core` |
| `build.exec.compile`              | 编译                                                         | 目标   | `build-core` |
| `build.exec.rebuild`              | 重新编译                                                     | 目标   | `build-core` |
| `build.exec.clean`                | 清理                                                         | 目标   | `build-core` |
| `build.exec.install`              | 安装 (Install)                                               | 目标   | `build-core` |
| `build.exec.package`              | 打包 (Package)                                               | 目标   | `build-core` |
| `build.exec.target`               | 构建指定 target                                              | 目标   | `build-core` |
| `build.exec.parallel`             | 并行构建                                                     | 目标   | `build-core` |
| `build.exec.incremental`          | 增量构建                                                     | 目标   | `build-core` |
| `build.exec.remote`               | 远程构建                                                     | 规划中 | `build-core` |
| `build.diagnostics.output`        | 构建输出窗口                                                 | 目标   | `build-core` |
| `build.diagnostics.log`           | 构建日志保存                                                 | 目标   | `build-core` |
| `build.diagnostics.error`         | 编译错误解析                                                 | 目标   | `build-core` |
| `build.diagnostics.warning`       | 编译警告解析                                                 | 目标   | `build-core` |
| `build.diagnostics.jump`          | 点击错误 / 警告跳转至对应文件及行号                          | 目标   | `build-core` |
| `build.diagnostics.commandline`   | 编译命令查看（具体执行的编译命令行）                         | 目标   | `build-core` |
| `build.advanced.cache`            | 构建缓存支持 / CCache 支持                                   | 目标   | `build-core` |
| `build.advanced.compile_commands` | 生成 / 管理编译数据库 (compile_commands.json)                | 目标   | `build-core` |
| `build.rust.project`              | Cargo.toml 项目识别                                          | 目标   | `rust`       |
| `build.rust.workspace`            | Cargo workspace 多包管理                                     | 目标   | `rust`       |
| `build.rust.build`                | cargo build                                                  | 目标   | `rust`       |
| `build.rust.check`                | cargo check                                                  | 目标   | `rust`       |
| `build.rust.run`                  | cargo run                                                    | 目标   | `rust`       |
| `build.rust.test`                 | cargo test                                                   | 目标   | `rust`       |
| `build.rust.bench`                | cargo bench                                                  | 目标   | `rust`       |
| `build.rust.clean`                | cargo clean                                                  | 目标   | `rust`       |
| `build.rust.doc`                  | cargo doc                                                    | 目标   | `rust`       |
| `build.rust.clippy`               | cargo clippy                                                 | 目标   | `rust`       |
| `build.rust.fmt`                  | cargo fmt                                                    | 目标   | `rust`       |
| `build.rust.profile`              | Debug / Release 构建配置                                     | 目标   | `rust`       |
| `build.rust.features`             | features 与 --no-default-features                            | 目标   | `rust`       |
| `build.rust.cross`                | --target 交叉编译                                            | 目标   | `rust`       |
| `build.rust.target`               | target 目录与产物定位                                        | 目标   | `rust`       |
| `build.rust.toolchain`            | Rust 工具链选择（rustup / rust-toolchain.toml）              | 目标   | `rust`       |
| `build.rust.settings`             | cargo / rustc / rust-analyzer / rustfmt 路径与默认参数设置   | 目标   | `rust`       |
| `build.go.project`                | go.mod 项目识别                                              | 目标   | `go`         |
| `build.go.workspace`              | go.work 工作区                                               | 目标   | `go`         |
| `build.go.build`                  | go build                                                     | 目标   | `go`         |
| `build.go.run`                    | go run                                                       | 目标   | `go`         |
| `build.go.test`                   | go test                                                      | 目标   | `go`         |
| `build.go.bench`                  | go test -bench                                               | 目标   | `go`         |
| `build.go.clean`                  | go clean                                                     | 目标   | `go`         |
| `build.go.install`                | go install                                                   | 目标   | `go`         |
| `build.go.vet`                    | go vet                                                       | 目标   | `go`         |
| `build.go.mod`                    | go mod tidy / download / vendor                              | 目标   | `go`         |
| `build.go.generate`               | go generate                                                  | 目标   | `go`         |
| `build.go.fmt`                    | gofmt / go fmt                                               | 目标   | `go`         |
| `build.go.cross`                  | GOOS / GOARCH 交叉编译                                       | 目标   | `go`         |
| `build.go.tags`                   | build tags                                                   | 目标   | `go`         |
| `build.go.env`                    | GOFLAGS / 环境变量配置                                       | 目标   | `go`         |
| `build.go.toolchain`              | Go 工具链选择（GOTOOLCHAIN）                                 | 目标   | `go`         |
| `build.go.settings`               | go / gopls / gofmt / dlv 路径与 GOFLAGS / GOOS / GOARCH 设置 | 目标   | `go`         |
| `build.python.project`            | pyproject.toml / setup.py / requirements.txt 项目识别        | 目标   | `python`     |
| `build.python.venv`               | 虚拟环境创建与切换（venv / uv）                              | 目标   | `python`     |
| `build.python.deps`               | 依赖安装（pip / requirements）                               | 目标   | `python`     |
| `build.python.pyproject`          | pyproject.toml 解析                                          | 目标   | `python`     |
| `build.python.build`              | 构建 wheel / sdist                                           | 目标   | `python`     |
| `build.python.run`                | 运行 Python 脚本 / 模块                                      | 目标   | `python`     |
| `build.python.lint`               | ruff / flake8 静态检查                                       | 目标   | `python`     |
| `build.python.format`             | ruff format / black 格式化                                   | 目标   | `python`     |
| `build.python.typecheck`          | mypy / pyright 类型检查                                      | 目标   | `python`     |
| `build.python.settings`           | 解释器、包管理器与工具路径设置                               | 目标   | `python`     |
| `build.python.toolchain`          | pip / poetry / uv 包管理器选择                               | 目标   | `python`     |
| `build.zig.project`               | build.zig / build.zig.zon 项目识别                           | 目标   | `zig`        |
| `build.zig.build`                 | zig build                                                    | 目标   | `zig`        |
| `build.zig.run`                   | zig build run                                                | 目标   | `zig`        |
| `build.zig.test`                  | zig build test                                               | 目标   | `zig`        |
| `build.zig.install`               | zig build install                                            | 目标   | `zig`        |
| `build.zig.fmt`                   | zig fmt                                                      | 目标   | `zig`        |
| `build.zig.optimize`              | Debug / ReleaseSafe / ReleaseFast / ReleaseSmall 优化模式    | 目标   | `zig`        |
| `build.zig.cross`                 | -Dtarget 交叉编译                                            | 目标   | `zig`        |
| `build.zig.artifacts`             | zig-out 产物定位                                             | 目标   | `zig`        |
| `build.zig.deps`                  | build.zig.zon 依赖管理                                       | 目标   | `zig`        |
| `build.zig.toolchain`             | Zig 工具链选择与版本切换                                     | 目标   | `zig`        |
| `build.zig.settings`              | zig / zls 路径与默认构建参数设置                             | 目标   | `zig`        |
| `build.java.project`              | pom.xml / build.gradle / build.xml 项目识别                  | 目标   | `java`       |
| `build.java.maven`                | Maven 生命周期（compile / test / package / install）         | 目标   | `java`       |
| `build.java.gradle`               | Gradle 任务（build / test / run / clean）                    | 目标   | `java`       |
| `build.java.ant`                  | Ant target 执行                                              | 目标   | `java`       |
| `build.java.compile`              | javac 编译                                                   | 目标   | `java`       |
| `build.java.run`                  | 运行 main class / jar                                        | 目标   | `java`       |
| `build.java.test`                 | 测试执行                                                     | 目标   | `java`       |
| `build.java.clean`                | 清理构建产物                                                 | 目标   | `java`       |
| `build.java.package`              | 打包 jar / war                                               | 目标   | `java`       |
| `build.java.release`              | javac --release 版本目标                                     | 目标   | `java`       |
| `build.java.classpath`            | 依赖与 classpath / modulepath 管理                           | 目标   | `java`       |
| `build.java.settings`             | JDK / Maven / Gradle 路径与参数设置                          | 目标   | `java`       |
| `build.html.validate`             | html-validate 校验                                           | 目标   | `html`       |
| `build.html.format`               | Prettier 格式化                                              | 目标   | `html`       |
| `build.html.preview`              | 本地静态预览                                                 | 目标   | `html`       |
| `build.html.settings`             | HTML 工具链设置                                              | 目标   | `html`       |
| `build.css.sass`                  | Sass / SCSS 编译                                             | 目标   | `css`        |
| `build.css.less`                  | Less 编译                                                    | 目标   | `css`        |
| `build.css.postcss`               | PostCSS 处理                                                 | 目标   | `css`        |
| `build.css.lint`                  | Stylelint 检查                                               | 目标   | `css`        |
| `build.css.format`                | Prettier 格式化                                              | 目标   | `css`        |
| `build.css.sourcemap`             | Source Map 输出                                              | 目标   | `css`        |
| `build.css.settings`              | CSS 工具链设置                                               | 目标   | `css`        |
| `build.javascript.detect`         | package.json / 锁文件识别                                    | 目标   | `javascript` |
| `build.javascript.npm`            | npm 支持                                                     | 目标   | `javascript` |
| `build.javascript.pnpm`           | pnpm 支持                                                    | 目标   | `javascript` |
| `build.javascript.yarn`           | Yarn 支持                                                    | 目标   | `javascript` |
| `build.javascript.bun`            | Bun 支持                                                     | 目标   | `javascript` |
| `build.javascript.install`        | 依赖安装                                                     | 目标   | `javascript` |
| `build.javascript.scripts`        | package.json scripts 执行                                    | 目标   | `javascript` |
| `build.javascript.dev`            | 开发服务器                                                   | 目标   | `javascript` |
| `build.javascript.build`          | 生产构建                                                     | 目标   | `javascript` |
| `build.javascript.preview`        | 构建产物预览                                                 | 目标   | `javascript` |
| `build.javascript.env`            | 环境变量与 NODE_OPTIONS                                      | 目标   | `javascript` |
| `build.javascript.node-version`   | Node 版本与版本管理器                                        | 目标   | `javascript` |
| `build.javascript.bundler`        | Vite / Webpack / esbuild 适配                                | 目标   | `javascript` |
| `build.javascript.lint`           | ESLint 检查                                                  | 目标   | `javascript` |
| `build.javascript.format`         | Prettier / ESLint --fix 格式化                               | 目标   | `javascript` |
| `build.javascript.clean`          | 清理 node_modules 与产物                                     | 目标   | `javascript` |
| `build.typescript.detect`         | tsconfig.json 识别                                           | 目标   | `typescript` |
| `build.typescript.install`        | 依赖安装                                                     | 目标   | `typescript` |
| `build.typescript.tsc`            | tsc 构建                                                     | 目标   | `typescript` |
| `build.typescript.typecheck`      | tsc --noEmit 类型检查                                        | 目标   | `typescript` |
| `build.typescript.watch`          | watch / incremental                                          | 目标   | `typescript` |
| `build.typescript.swc`            | SWC 转译                                                     | 目标   | `typescript` |
| `build.typescript.bundler`        | Vite / Webpack / esbuild 集成                                | 目标   | `typescript` |
| `build.typescript.scripts`        | package.json scripts                                         | 目标   | `typescript` |
| `build.typescript.sourcemaps`     | Source Map 输出                                              | 目标   | `typescript` |
| `build.typescript.lint`           | ESLint 检查                                                  | 目标   | `typescript` |
| `build.typescript.format`         | Prettier 格式化                                              | 目标   | `typescript` |
| `build.typescript.settings`       | TypeScript 工具链设置                                        | 目标   | `typescript` |
| `build.typescript.clean`          | 清理产物                                                     | 目标   | `typescript` |
| `build.json.schema`               | JSON Schema 校验                                             | 目标   | `json`       |
| `build.json.format`               | Prettier 格式化                                              | 目标   | `json`       |
| `build.json.jsonl-format`         | JSONL 逐行格式化与校验                                       | 目标   | `json`       |
| `build.json.query`                | jq 查询                                                      | 目标   | `json`       |
| `build.json.convert`              | JSON / JSONL 互转                                            | 目标   | `json`       |
| `build.json.diagnostics`          | 语法错误诊断                                                 | 目标   | `json`       |
| `build.json.settings`             | Schema 关联与格式化设置                                      | 目标   | `json`       |
| `build.yaml.format`               | Prettier 格式化                                              | 目标   | `yaml`       |
| `build.yaml.lint`                 | yamllint 检查                                                | 目标   | `yaml`       |
| `build.yaml.query`                | yq 查询                                                      | 目标   | `yaml`       |
| `build.yaml.convert`              | YAML / JSON 互转                                             | 目标   | `yaml`       |
| `build.yaml.schema`               | Schema 校验                                                  | 目标   | `yaml`       |
| `build.yaml.settings`             | YAML 工具链设置                                              | 目标   | `yaml`       |
| `build.ini.format`                | INI 规范化格式化                                             | 目标   | `ini`        |
| `build.ini.validate`              | INI 结构校验                                                 | 目标   | `ini`        |
| `build.ini.editorconfig-check`    | EditorConfig 检查                                            | 目标   | `ini`        |
| `build.ini.encoding`              | 编码与换行设置                                               | 目标   | `ini`        |
| `build.ini.diagnostics`           | 重复键 / 非法节诊断                                          | 目标   | `ini`        |
| `build.ini.settings`              | 格式化设置                                                   | 目标   | `ini`        |

## Clang 工具链集成

| 功能 ID                 | 说明                                                                  | 状态 | 归属插件     |
|-------------------------|-----------------------------------------------------------------------|------|--------------|
| `clang.format.single`   | 单文件格式化优先调用 clangd 内置能力                                  | 目标 | `clang-core` |
| `clang.format.project`  | 多文件 / 项目级格式化调用独立 clang-format 可执行文件                 | 目标 | `clang-core` |
| `clang.tidy.realtime`   | clang-tidy 实时检查（可关闭以保证大项目性能）                         | 目标 | `clang-core` |
| `clang.discovery.scan`  | 打开项目时扫描项目根目录及父目录的 .clang-format / .clang-tidy        | 目标 | `clang-core` |
| `clang.discovery.apply` | 存在配置时自动应用规则，无需手动配置                                  | 目标 | `clang-core` |
| `clang.settings.tidy`   | 开关 clang-tidy 实时检查                                              | 目标 | `clang-core` |
| `clang.settings.style`  | 默认 clang-format 风格（LLVM / Google / Chromium / Mozilla / WebKit） | 目标 | `clang-core` |
| `clang.settings.path`   | 自定义 clangd / clang-tidy 可执行文件路径                             | 目标 | `clang-core` |

## 调试器

| 功能 ID                        | 说明                                       | 状态 | 归属插件                            |
|--------------------------------|--------------------------------------------|------|-------------------------------------|
| `debug.bp.line`                | 断点                                       | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.bp.conditional`         | 条件断点                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.bp.logpoint`            | 日志断点                                   | 目标 | `gdb`, `lldb`                       |
| `debug.bp.hitcount`            | 忽略次数断点                               | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.bp.temporary`           | 临时断点                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.bp.function`            | 函数断点                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.bp.address`             | 地址断点                                   | 目标 | `gdb`, `lldb`, `cdb`                |
| `debug.bp.memory`              | 内存断点                                   | 目标 | `gdb`, `lldb`, `cdb`                |
| `debug.control.step_in`        | 单步进入                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.control.step_over`      | 单步跳过                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.control.step_out`       | 单步跳出                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.control.continue`       | 继续运行                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.control.pause`          | 暂停                                       | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.control.stop`           | 停止                                       | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.locals`            | 局部变量查看                               | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.watch`             | 监视变量                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.evaluate`          | 表达式求值                                 | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.callstack`         | 调用栈                                     | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.threads`           | 线程列表                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.registers`         | 寄存器视图                                 | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.memory`            | 内存视图                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.disassembly`       | 反汇编视图                                 | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.view.console`           | 控制台输入输出                             | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.attach.process`         | 进程附加                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.attach.core`            | core 文件加载                              | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.attach.remote`          | 远程调试                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.symbol.load`            | 符号加载                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.symbol.sourcemap`       | 源码映射                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.symbol.pretty`          | pretty-printer                             | 目标 | `gdb`, `lldb`                       |
| `debug.symbol.stl`             | STL 容器展开                               | 目标 | `gdb`, `lldb`                       |
| `debug.symbol.smartptr`        | 智能指针展开                               | 目标 | `gdb`, `lldb`                       |
| `debug.symbol.enum`            | 枚举显示                                   | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.symbol.natvis`          | natvis 可视化器                            | 目标 | `cdb`, `vs-debugger`                |
| `debug.log.window`             | 调试日志窗口                               | 目标 | `gdb`, `lldb`, `cdb`, `vs-debugger` |
| `debug.go.delve`               | Delve 调试后端（DAP）                      | 目标 | `go`                                |
| `debug.go.breakpoint`          | 断点                                       | 目标 | `go`                                |
| `debug.go.variables`           | 变量与调用栈                               | 目标 | `go`                                |
| `debug.go.goroutines`          | Goroutine 视图                             | 目标 | `go`                                |
| `debug.go.attach`              | 进程附加                                   | 目标 | `go`                                |
| `debug.go.stack`               | 调用栈与栈帧切换                           | 目标 | `go`                                |
| `debug.go.evaluate`            | 表达式求值                                 | 目标 | `go`                                |
| `debug.go.threads`             | 线程视图                                   | 目标 | `go`                                |
| `debug.go.memory`              | 内存查看                                   | 目标 | `go`                                |
| `debug.go.registers`           | 寄存器视图                                 | 目标 | `go`                                |
| `debug.go.disassembly`         | 反汇编视图                                 | 目标 | `go`                                |
| `debug.rust.launch`            | Rust 调试启动（cargo 构建产物 + LLDB/GDB） | 目标 | `rust`                              |
| `debug.rust.breakpoint`        | 断点与条件断点（经 LLDB/GDB）              | 目标 | `lldb`, `gdb`                       |
| `debug.rust.variables`         | 变量、调用栈与表达式求值（经 LLDB/GDB）    | 目标 | `lldb`, `gdb`                       |
| `debug.rust.memory`            | 内存 / 寄存器 / 反汇编视图（经 LLDB/GDB）  | 目标 | `lldb`, `gdb`                       |
| `debug.python.debugpy`         | debugpy 调试后端（DAP）                    | 目标 | `python`                            |
| `debug.python.breakpoint`      | 断点与条件断点                             | 目标 | `python`                            |
| `debug.python.variables`       | 变量与调用栈                               | 目标 | `python`                            |
| `debug.python.evaluate`        | 表达式求值                                 | 目标 | `python`                            |
| `debug.python.threads`         | 线程视图                                   | 目标 | `python`                            |
| `debug.python.attach`          | 进程附加 / 远程调试                        | 目标 | `python`                            |
| `debug.zig.launch`             | Zig 调试启动（zig-out 产物 + LLDB/GDB）    | 目标 | `zig`                               |
| `debug.zig.breakpoint`         | 断点与条件断点（经 LLDB/GDB）              | 目标 | `lldb`, `gdb`                       |
| `debug.zig.variables`          | 变量、调用栈与表达式求值（经 LLDB/GDB）    | 目标 | `lldb`, `gdb`                       |
| `debug.zig.memory`             | 内存 / 寄存器 / 反汇编视图（经 LLDB/GDB）  | 目标 | `lldb`, `gdb`                       |
| `debug.java.jdi`               | JDI / jdb 调试后端                         | 目标 | `java`                              |
| `debug.java.breakpoint`        | 断点与条件断点                             | 目标 | `java`                              |
| `debug.java.variables`         | 变量与调用栈                               | 目标 | `java`                              |
| `debug.java.evaluate`          | 表达式求值                                 | 目标 | `java`                              |
| `debug.java.threads`           | 线程视图                                   | 目标 | `java`                              |
| `debug.java.attach`            | 进程附加 / 远程调试                        | 目标 | `java`                              |
| `debug.javascript.launch`      | Node / Chrome 启动调试                     | 目标 | `javascript`                        |
| `debug.javascript.attach`      | 进程附加                                   | 目标 | `javascript`                        |
| `debug.javascript.breakpoints` | 断点                                       | 目标 | `javascript`                        |
| `debug.javascript.variables`   | 变量与作用域                               | 目标 | `javascript`                        |
| `debug.javascript.stack`       | 调用栈                                     | 目标 | `javascript`                        |
| `debug.javascript.sourcemaps`  | Source Map 映射                            | 目标 | `javascript`                        |
| `debug.javascript.threads`     | 线程 / Worker 视图                         | 目标 | `javascript`                        |
| `debug.javascript.settings`    | 调试器设置                                 | 目标 | `javascript`                        |
| `debug.typescript.launch`      | Node / Chrome 启动调试                     | 目标 | `typescript`                        |
| `debug.typescript.attach`      | 进程附加                                   | 目标 | `typescript`                        |
| `debug.typescript.sourcemaps`  | Source Map 映射                            | 目标 | `typescript`                        |
| `debug.typescript.settings`    | 调试器设置                                 | 目标 | `typescript`                        |

## 代码智能

| 功能 ID                             | 说明                                  | 状态 | 归属插件             |
|-------------------------------------|---------------------------------------|------|----------------------|
| `intel.completion`                  | 代码补全                              | 目标 | `clang-core`, `ccls` |
| `intel.highlight.semantic`          | 语义高亮                              | 目标 | `clang-core`, `ccls` |
| `intel.diagnostics`                 | 诊断错误                              | 目标 | `clang-core`, `ccls` |
| `intel.quickfix`                    | 快速修复                              | 目标 | `clang-core`, `ccls` |
| `intel.hover`                       | 悬停提示                              | 目标 | `clang-core`, `ccls` |
| `intel.signature`                   | 函数签名提示                          | 目标 | `clang-core`, `ccls` |
| `intel.goto.definition`             | 转到定义                              | 目标 | `clang-core`, `ccls` |
| `intel.find.references`             | 查找引用                              | 目标 | `clang-core`, `ccls` |
| `intel.symbol.search`               | 符号搜索                              | 目标 | `clang-core`, `ccls` |
| `intel.rename`                      | 重命名                                | 目标 | `clang-core`, `ccls` |
| `intel.format`                      | 代码格式化                            | 目标 | `clang-core`, `ccls` |
| `intel.include.completion`          | Include 补全                          | 目标 | `clang-core`, `ccls` |
| `intel.include.sort`                | Include 排序                          | 目标 | `clang-core`, `ccls` |
| `intel.macro.expand`                | 宏展开                                | 目标 | `clang-core`, `ccls` |
| `intel.type.hint`                   | 类型推导提示                          | 目标 | `clang-core`, `ccls` |
| `intel.nav.code`                    | 代码导航                              | 目标 | `clang-core`, `ccls` |
| `intel.nav.call.hierarchy`          | 调用层级                              | 目标 | `clang-core`, `ccls` |
| `intel.nav.type.hierarchy`          | 类型层级                              | 目标 | `clang-core`, `ccls` |
| `intel.nav.inheritance`             | 继承关系                              | 目标 | `clang-core`, `ccls` |
| `intel.nav.class`                   | 类视图                                | 目标 | `clang-core`, `ccls` |
| `intel.nav.callgraph`               | 函数调用图                            | 目标 | `clang-core`, `ccls` |
| `intel.nav.outline`                 | 代码大纲                              | 目标 | `clang-core`, `ccls` |
| `intel.nav.doc`                     | 文档注释预览                          | 目标 | `clang-core`, `ccls` |
| `intel.rust.lsp`                    | rust-analyzer 语言服务器（stdio）     | 目标 | `rust`               |
| `intel.rust.completion`             | 代码补全                              | 目标 | `rust`               |
| `intel.rust.hover`                  | 悬停提示与类型信息                    | 目标 | `rust`               |
| `intel.rust.goto`                   | 转到定义 / 实现                       | 目标 | `rust`               |
| `intel.rust.references`             | 查找引用                              | 目标 | `rust`               |
| `intel.rust.diagnostics`            | 实时诊断                              | 目标 | `rust`               |
| `intel.rust.rename`                 | 重命名                                | 目标 | `rust`               |
| `intel.rust.codeaction`             | 快速修复                              | 目标 | `rust`               |
| `intel.rust.symbol`                 | 工作区符号搜索                        | 目标 | `rust`               |
| `intel.rust.inlay`                  | inlay hints                           | 目标 | `rust`               |
| `intel.rust.macro`                  | 宏展开                                | 目标 | `rust`               |
| `intel.rust.format`                 | rustfmt 格式化                        | 目标 | `rust`               |
| `intel.go.lsp`                      | gopls 语言服务器（stdio）             | 目标 | `go`                 |
| `intel.go.completion`               | 代码补全                              | 目标 | `go`                 |
| `intel.go.hover`                    | 悬停提示与类型信息                    | 目标 | `go`                 |
| `intel.go.goto`                     | 转到定义 / 实现                       | 目标 | `go`                 |
| `intel.go.references`               | 查找引用                              | 目标 | `go`                 |
| `intel.go.diagnostics`              | 实时诊断                              | 目标 | `go`                 |
| `intel.go.rename`                   | 重命名                                | 目标 | `go`                 |
| `intel.go.codeaction`               | 快速修复                              | 目标 | `go`                 |
| `intel.go.symbol`                   | 工作区符号搜索                        | 目标 | `go`                 |
| `intel.go.inlay`                    | inlay hints                           | 目标 | `go`                 |
| `intel.go.format`                   | gofmt 格式化                          | 目标 | `go`                 |
| `intel.python.lsp`                  | pyright 语言服务器（stdio）           | 目标 | `python`             |
| `intel.python.completion`           | 代码补全                              | 目标 | `python`             |
| `intel.python.hover`                | 悬停提示与类型信息                    | 目标 | `python`             |
| `intel.python.goto`                 | 转到定义 / 实现                       | 目标 | `python`             |
| `intel.python.references`           | 查找引用                              | 目标 | `python`             |
| `intel.python.diagnostics`          | 实时诊断                              | 目标 | `python`             |
| `intel.python.rename`               | 重命名                                | 目标 | `python`             |
| `intel.python.codeaction`           | 快速修复                              | 目标 | `python`             |
| `intel.python.symbol`               | 工作区符号搜索                        | 目标 | `python`             |
| `intel.python.inlay`                | inlay hints                           | 目标 | `python`             |
| `intel.python.format`               | ruff / black 格式化                   | 目标 | `python`             |
| `intel.zig.lsp`                     | zls 语言服务器（stdio）               | 目标 | `zig`                |
| `intel.zig.completion`              | 代码补全                              | 目标 | `zig`                |
| `intel.zig.hover`                   | 悬停提示与类型信息                    | 目标 | `zig`                |
| `intel.zig.goto`                    | 转到定义 / 实现                       | 目标 | `zig`                |
| `intel.zig.references`              | 查找引用                              | 目标 | `zig`                |
| `intel.zig.diagnostics`             | 实时诊断                              | 目标 | `zig`                |
| `intel.zig.rename`                  | 重命名                                | 目标 | `zig`                |
| `intel.zig.codeaction`              | 快速修复                              | 目标 | `zig`                |
| `intel.zig.symbol`                  | 工作区符号搜索                        | 目标 | `zig`                |
| `intel.zig.inlay`                   | inlay hints                           | 目标 | `zig`                |
| `intel.zig.format`                  | zig fmt 格式化                        | 目标 | `zig`                |
| `intel.java.lsp`                    | Eclipse JDT Language Server（jdtls）  | 目标 | `java`               |
| `intel.java.completion`             | 代码补全                              | 目标 | `java`               |
| `intel.java.hover`                  | 悬停提示与类型信息                    | 目标 | `java`               |
| `intel.java.goto`                   | 转到定义 / 实现                       | 目标 | `java`               |
| `intel.java.references`             | 查找引用                              | 目标 | `java`               |
| `intel.java.diagnostics`            | 实时诊断                              | 目标 | `java`               |
| `intel.java.rename`                 | 重命名                                | 目标 | `java`               |
| `intel.java.codeaction`             | 快速修复                              | 目标 | `java`               |
| `intel.java.symbol`                 | 工作区符号搜索                        | 目标 | `java`               |
| `intel.java.inlay`                  | inlay hints                           | 目标 | `java`               |
| `intel.java.format`                 | google-java-format 格式化             | 目标 | `java`               |
| `intel.html.server`                 | vscode-html-language-server           | 目标 | `html`               |
| `intel.html.completion`             | 标签 / 属性补全                       | 目标 | `html`               |
| `intel.html.validation`             | 结构校验诊断                          | 目标 | `html`               |
| `intel.html.hover`                  | 标签与属性悬停说明                    | 目标 | `html`               |
| `intel.html.links`                  | 文档与资源跳转                        | 目标 | `html`               |
| `intel.css.server`                  | vscode-css-language-server            | 目标 | `css`                |
| `intel.css.completion`              | 选择器 / 属性补全                     | 目标 | `css`                |
| `intel.css.validation`              | CSS 校验诊断                          | 目标 | `css`                |
| `intel.css.hover`                   | 属性与选择器悬停说明                  | 目标 | `css`                |
| `intel.javascript.server`           | typescript-language-server            | 目标 | `javascript`         |
| `intel.javascript.completion`       | 智能补全                              | 目标 | `javascript`         |
| `intel.javascript.diagnostics`      | 语法与类型诊断                        | 目标 | `javascript`         |
| `intel.javascript.eslint`           | ESLint 诊断集成                       | 目标 | `javascript`         |
| `intel.javascript.hover`            | 悬停信息                              | 目标 | `javascript`         |
| `intel.javascript.definition`       | 跳转定义                              | 目标 | `javascript`         |
| `intel.javascript.references`       | 查找引用                              | 目标 | `javascript`         |
| `intel.javascript.rename`           | 重命名符号                            | 目标 | `javascript`         |
| `intel.javascript.symbols`          | 文档 / 工作区符号                     | 目标 | `javascript`         |
| `intel.javascript.imports`          | 自动导入                              | 目标 | `javascript`         |
| `intel.javascript.signature`        | 函数签名帮助                          | 目标 | `javascript`         |
| `intel.javascript.settings`         | 语言服务设置                          | 目标 | `javascript`         |
| `intel.typescript.server`           | tsserver / typescript-language-server | 目标 | `typescript`         |
| `intel.typescript.completion`       | 类型感知补全                          | 目标 | `typescript`         |
| `intel.typescript.diagnostics`      | 类型诊断                              | 目标 | `typescript`         |
| `intel.typescript.hover`            | 类型悬停信息                          | 目标 | `typescript`         |
| `intel.typescript.definition`       | 跳转定义 / 类型定义                   | 目标 | `typescript`         |
| `intel.typescript.references`       | 查找引用                              | 目标 | `typescript`         |
| `intel.typescript.rename`           | 重命名符号                            | 目标 | `typescript`         |
| `intel.typescript.organize-imports` | 整理导入                              | 目标 | `typescript`         |
| `intel.typescript.symbols`          | 文档 / 工作区符号                     | 目标 | `typescript`         |
| `intel.typescript.settings`         | 语言服务设置                          | 目标 | `typescript`         |
| `intel.json.server`                 | vscode-json-language-server           | 目标 | `json`               |
| `intel.json.completion`             | 键与值补全                            | 目标 | `json`               |
| `intel.json.validation`             | Schema 校验诊断                       | 目标 | `json`               |
| `intel.json.hover`                  | Schema 悬停说明                       | 目标 | `json`               |
| `intel.json.schema`                 | 本地 / 远程 Schema 关联               | 目标 | `json`               |
| `intel.json.references`             | 键引用查找                            | 目标 | `json`               |
| `intel.json.settings`               | 语言服务设置                          | 目标 | `json`               |
| `intel.yaml.server`                 | yaml-language-server                  | 目标 | `yaml`               |
| `intel.yaml.completion`             | 键与值补全                            | 目标 | `yaml`               |
| `intel.yaml.validation`             | Schema 校验诊断                       | 目标 | `yaml`               |
| `intel.yaml.hover`                  | Schema 悬停说明                       | 目标 | `yaml`               |
| `intel.yaml.schema`                 | Schema Store / 自定义 Schema          | 目标 | `yaml`               |
| `intel.yaml.settings`               | 语言服务设置                          | 目标 | `yaml`               |
| `intel.ini.server`                  | ini-language-server                   | 目标 | `ini`                |
| `intel.ini.completion`              | 节与键补全                            | 目标 | `ini`                |
| `intel.ini.validation`              | 结构校验诊断                          | 目标 | `ini`                |
| `intel.ini.hover`                   | 键说明                                | 目标 | `ini`                |
| `intel.ini.settings`                | 语言服务设置                          | 目标 | `ini`                |

## 静态分析与代码质量

| 功能 ID                      | 说明                  | 状态 | 归属插件     |
|------------------------------|-----------------------|------|--------------|
| `analysis.cppcheck`          | Cppcheck              | 目标 | `clang-core` |
| `analysis.clang_sa`          | Clang Static Analyzer | 目标 | `clang-core` |
| `analysis.pvs`               | PVS-Studio 集成       | 目标 | `clang-core` |
| `analysis.coverity`          | Coverity 集成         | 目标 | `clang-core` |
| `analysis.compiler_warnings` | 编译器警告分析        | 目标 | `clang-core` |
| `analysis.style`             | 代码规范检查          | 目标 | `clang-core` |
| `analysis.complexity`        | 复杂度分析            | 目标 | `clang-core` |
| `analysis.unused`            | 未使用变量检查        | 目标 | `clang-core` |
| `analysis.leak`              | 内存泄漏检查          | 目标 | `clang-core` |
| `analysis.nullptr`           | 空指针检查            | 目标 | `clang-core` |
| `analysis.bounds`            | 数组越界检查          | 目标 | `clang-core` |
| `analysis.coding_standard`   | 编码规范检查          | 目标 | `clang-core` |
| `analysis.security`          | 安全漏洞检查          | 目标 | `clang-core` |

## 版本控制

| 功能 ID               | 说明             | 状态 | 归属插件 |
|-----------------------|------------------|------|----------|
| `git.clone`           | 克隆仓库         | 目标 | `git`    |
| `git.open`            | 打开仓库         | 目标 | `git`    |
| `git.branch.manage`   | 分支管理         | 目标 | `git`    |
| `git.branch.checkout` | 切换分支         | 目标 | `git`    |
| `git.branch.create`   | 创建分支         | 目标 | `git`    |
| `git.merge`           | 合并             | 目标 | `git`    |
| `git.rebase`          | rebase           | 目标 | `git`    |
| `git.cherry_pick`     | cherry-pick      | 目标 | `git`    |
| `git.stash`           | stash            | 目标 | `git`    |
| `git.commit`          | commit           | 目标 | `git`    |
| `git.push`            | push             | 目标 | `git`    |
| `git.pull`            | pull             | 目标 | `git`    |
| `git.fetch`           | fetch            | 目标 | `git`    |
| `git.history.log`     | 查看历史         | 目标 | `git`    |
| `git.history.blame`   | 查看 blame       | 目标 | `git`    |
| `git.history.diff`    | 查看 diff        | 目标 | `git`    |
| `git.conflict`        | 解决冲突         | 目标 | `git`    |
| `git.submodule`       | 子模块支持       | 目标 | `git`    |
| `git.worktree`        | worktree 支持    | 目标 | `git`    |
| `git.tag`             | tag 管理         | 目标 | `git`    |
| `git.remote`          | remote 管理      | 目标 | `git`    |
| `git.status`          | 文件状态显示     | 目标 | `git`    |
| `git.inline`          | 行内修改标记     | 目标 | `git`    |
| `git.commit.template` | 提交模板         | 目标 | `git`    |
| `git.commit.gpg`      | GPG 签名         | 目标 | `git`    |
| `git.auth.ssh_https`  | SSH / HTTPS 认证 | 目标 | `git`    |

## 终端与工具集成

| 功能 ID             | 说明                           | 状态     | 归属插件          |
|---------------------|--------------------------------|----------|-------------------|
| `tool.terminal`     | 内置终端                       | 已知问题 | `terminal`        |
| `tool.palette`      | 命令面板                       | 目标     | `terminal`        |
| `tool.external`     | 外部工具配置                   | 目标     | `terminal`        |
| `tool.run`          | 运行程序                       | 目标     | `terminal`        |
| `tool.launch`       | 调试程序（插件）               | 目标     | `terminal`        |
| `tool.shell`        | Shell 集成                     | 目标     | `terminal`        |
| `tool.pkg.vcpkg`    | vcpkg                          | 目标     | `pkg-vcpkg`       |
| `tool.pkg.conan`    | conan                          | 目标     | `pkg-conan`       |
| `tool.pkg.hunter`   | Hunter                         | 目标     | `pkg-hunter`      |
| `tool.pkg.system`   | apt / brew / winget            | 目标     | `pkg-native`      |
| `tool.wsl`          | WSL 集成（插件）               | 目标     | `wsl`             |
| `tool.serial`       | 串口终端                       | 目标     | `serial-terminal` |
| `tool.log`          | 日志查看器                     | 目标     | `log-viewer`      |
| `tool.hex`          | Hex 查看器                     | 目标     | `hex-viewer`      |
| `tool.media`        | 图像 / 资源预览                | 目标     | `media-preview`   |
| `tool.lua.load`     | 加载 plugins/lua 下的脚本插件  | 目标     | `lua`             |
| `tool.lua.sandbox`  | 脚本沙箱（可禁用 io / os）     | 目标     | `lua`             |
| `tool.lua.settings` | 设置页声明与 ide.settings 读写 | 目标     | `lua`             |
| `tool.lua.commands` | 命令注册与执行                 | 目标     | `lua`             |
| `tool.lua.reload`   | 保存后热重载脚本               | 目标     | `lua`             |

## 测试

| 功能 ID                     | 说明                     | 状态 | 归属插件     |
|-----------------------------|--------------------------|------|--------------|
| `test.unit.integration`     | 单元测试集成             | 目标 | `test-core`  |
| `test.explorer`             | 测试列表视图             | 目标 | `test-core`  |
| `test.run.single`           | 运行单个测试             | 目标 | `test-core`  |
| `test.run.all`              | 运行全部测试             | 目标 | `test-core`  |
| `test.failure.jump`         | 测试失败跳转             | 目标 | `test-core`  |
| `test.output.parse`         | 测试输出解析             | 目标 | `test-core`  |
| `test.timeout`              | 测试超时控制             | 目标 | `test-core`  |
| `test.log`                  | 测试日志                 | 目标 | `test-core`  |
| `test.rerun`                | 测试重跑                 | 目标 | `test-core`  |
| `test.coverage.report`      | 覆盖率统计               | 目标 | `test-core`  |
| `test.coverage.gcov_lcov`   | gcov / lcov 集成         | 目标 | `test-core`  |
| `test.fw.gtest`             | GoogleTest 适配          | 目标 | `gtest`      |
| `test.fw.catch2`            | Catch2 适配              | 目标 | `catch2`     |
| `test.fw.boost`             | Boost.Test 适配          | 目标 | `boost-test` |
| `test.fw.ctest`             | CTest 适配               | 目标 | `ctest`      |
| `test.rust.run`             | cargo test 运行          | 目标 | `rust`       |
| `test.rust.filter`          | 单个测试 / 过滤运行      | 目标 | `rust`       |
| `test.rust.doc`             | 文档测试                 | 目标 | `rust`       |
| `test.rust.explorer`        | 测试列表                 | 目标 | `rust`       |
| `test.rust.bench`           | 基准测试                 | 目标 | `rust`       |
| `test.rust.coverage`        | 覆盖率（cargo llvm-cov） | 目标 | `rust`       |
| `test.go.run`               | go test 运行             | 目标 | `go`         |
| `test.go.filter`            | 单个测试 / -run 过滤     | 目标 | `go`         |
| `test.go.explorer`          | 测试列表                 | 目标 | `go`         |
| `test.go.bench`             | 基准测试                 | 目标 | `go`         |
| `test.go.cover`             | 覆盖率                   | 目标 | `go`         |
| `test.go.race`              | 数据竞争检测             | 目标 | `go`         |
| `test.python.run`           | pytest 运行              | 目标 | `python`     |
| `test.python.filter`        | 单个测试 / -k 过滤       | 目标 | `python`     |
| `test.python.unittest`      | unittest 运行            | 目标 | `python`     |
| `test.python.adapter`       | pytest 适配器            | 目标 | `python`     |
| `test.python.explorer`      | 测试列表                 | 目标 | `python`     |
| `test.python.coverage`      | 覆盖率（coverage.py）    | 目标 | `python`     |
| `test.zig.run`              | zig test 运行            | 目标 | `zig`        |
| `test.zig.filter`           | 单个测试 / 过滤运行      | 目标 | `zig`        |
| `test.zig.explorer`         | 测试列表                 | 目标 | `zig`        |
| `test.zig.build`            | zig build test           | 目标 | `zig`        |
| `test.java.run`             | JUnit 运行               | 目标 | `java`       |
| `test.java.filter`          | 单个测试 / 类过滤运行    | 目标 | `java`       |
| `test.java.junit5`          | JUnit 5 适配             | 目标 | `java`       |
| `test.java.explorer`        | 测试列表                 | 目标 | `java`       |
| `test.java.coverage`        | 覆盖率（JaCoCo）         | 目标 | `java`       |
| `test.javascript.jest`      | Jest                     | 目标 | `javascript` |
| `test.javascript.vitest`    | Vitest                   | 目标 | `javascript` |
| `test.javascript.mocha`     | Mocha                    | 目标 | `javascript` |
| `test.javascript.node-test` | node:test                | 目标 | `javascript` |
| `test.javascript.coverage`  | 覆盖率                   | 目标 | `javascript` |
| `test.javascript.watch`     | 监听模式                 | 目标 | `javascript` |
| `test.typescript.vitest`    | Vitest                   | 目标 | `typescript` |
| `test.typescript.jest`      | Jest                     | 目标 | `typescript` |
| `test.typescript.coverage`  | 覆盖率                   | 目标 | `typescript` |
| `test.typescript.watch`     | 监听模式                 | 目标 | `typescript` |

## 文档与帮助

| 功能 ID                | 说明                  | 状态 | 归属插件      |
|------------------------|-----------------------|------|---------------|
| `doc.quickhelp`        | 快速帮助              | 目标 | `docs-core`   |
| `doc.api`              | API 文档浏览          | 目标 | `docs-core`   |
| `doc.doxygen`          | Doxygen 注释解析      | 目标 | `docs-core`   |
| `doc.stdlib`           | C/C++ 标准文档        | 目标 | `docs-core`   |
| `doc.thirdparty`       | 第三方库文档          | 目标 | `docs-core`   |
| `doc.inline`           | 代码提示文档          | 目标 | `docs-core`   |
| `doc.shortcuts`        | 快捷键帮助            | 目标 | `docs-core`   |
| `doc.plugin`           | 插件文档              | 目标 | `docs-core`   |
| `doc.preview.markdown` | Markdown 预览         | 目标 | `doc-preview` |
| `doc.preview.rst`      | reStructuredText 预览 | 目标 | `doc-preview` |
| `doc.preview.browser`  | 内置浏览器            | 目标 | `doc-preview` |

## Qt 生态

| 功能 ID                | 说明                                       | 状态 | 归属插件      |
|------------------------|--------------------------------------------|------|---------------|
| `lang.qml.highlight`   | QML 语法高亮                               | 目标 | `qt-qml`      |
| `lang.qml.diagnostics` | QML 诊断与补全                             | 目标 | `qt-qml`      |
| `lang.ui.preview`      | .ui 文件预览与编辑器                       | 目标 | `qt-ui`       |
| `lang.ui.resource`     | .qrc 资源预览                              | 目标 | `qt-ui`       |
| `qt.project`           | Qt 项目识别与 .pro / .pri 解析             | 目标 | `qt-cpp-core` |
| `qt.qmake.build`       | 基于 qmake 的 Qt 项目构建                  | 目标 | `qt-cpp-core` |
| `qt.cmake.integration` | Qt CMake 目标识别与构建（前置 CMake 插件） | 目标 | `qt-cmake`    |

合计 **552** 条功能。
