# 项目格式支持矩阵

仓库里有两套互不共用代码的插件系统，项目格式的"承诺"也因此有两层：

| 层 | 清单 / 元数据 | 谁读取 | 作用 |
|----|---------------|--------|------|
| 插件生态内核 | `manifests/<id>/plugin.json` 的 `contributes.buildSystems` | `core/`、`lightcpp-pm` | 声明生态里存在哪些构建系统，供安装、依赖和校验使用 |
| IDE 项目后端 | `plugins/ide/*/metadata.json` + 实现 `ProjectBackend` 的 DLL | `src/LightCppPlugin`、`MainWindow` | 真正让"打开项目 / 构建项目"可用的代码 |

**只有第二层能让 IDE 打开一个项目。** 清单里的 `buildSystems` 是内核的声明，不会自动变成 IDE 的打开能力；两者不一致时，以本页的 IDE 矩阵为准。

## IDE 实际支持的项目描述文件

| 后端插件 | 描述文件 | 构建工具 | 平台 |
|----------|----------|----------|------|
| CMakePlugin | `CMakeLists.txt` | CMake + Ninja/Make | 全平台 |
| DevCppPlugin | `*.dev` | mingw32-make | Windows |
| MsvcPlugin | `*.sln` / `*.vcxproj` / `*.vcproj` / `*.dsp` / `*.dsw` | MSBuild | Windows |
| GoPlugin | `go.mod` / `go.work` | `go build` | 全平台 |
| RustPlugin | `Cargo.toml` | `cargo build` | 全平台 |
| PythonPlugin | `pyproject.toml` / `setup.py` / `setup.cfg` / `requirements.txt` / `Pipfile` / `poetry.lock` / `uv.lock` | `python -m compileall` | 全平台 |
| BasicPlugin | `*.bas` / `*.fbas` | `fbc` | 全平台 |
| PascalPlugin | `*.lpi` / `*.lpr` / `*.dpr` / `*.dpk` / `*.pas` / `*.pp` | `lazbuild`（`.lpi`）或 `fpc` | 全平台 |
| ZigPlugin | `build.zig` / `build.zig.zon` | `zig build` | 全平台 |
| QtCppPlugin | `*.pro`（递归展开 `include(*.pri)`） | qmake + make | 全平台 |
| WxWidgetsPlugin | `*.cbp` | Code::Blocks (`codeblocks`) + wx-config | 全平台 |
| CompileCommandsPlugin | `compile_commands.json` | 生成：CMake 或 Ninja (`compileCommands.generate`) | 全平台 |
| CustomCommandPlugin | 无固定描述文件（自定义 Shell / 批处理命令） | 用户配置的命令 (`customCommand.run`) | 全平台 |
| BuildSystemsPlugin | `pom.xml` | Maven (`mvn` / `mvnw`) | 全平台 |
| BuildSystemsPlugin | `build.gradle` / `build.gradle.kts` / `settings.gradle*` | Gradle (`gradle` / `gradlew`) | 全平台 |
| BuildSystemsPlugin | `build.xml` | Ant | 全平台 |
| BuildSystemsPlugin | `package.json` / `package-lock.json` / `pnpm-lock.yaml` / `pnpm-workspace.yaml` / `yarn.lock` / `bun.lock*` | npm / pnpm / Yarn / Bun（按 lockfile 选择） | 全平台 |
| BuildSystemsPlugin | `vite.config.js` / `.ts` / `.mjs` | `npx vite build` | 全平台 |
| BuildSystemsPlugin | `webpack.config.js` / `.ts` | `npx webpack` | 全平台 |
| BuildSystemsPlugin | `tsconfig.json` | `npx tsc -p .` | 全平台 |
| BuildSystemsPlugin | `.swcrc` | `npx swc . -d dist` | 全平台 |
| BuildSystemsPlugin | `index.html` | `html-validate index.html` | 全平台 |
| BuildSystemsPlugin | `Makefile` / `makefile` / `GNUmakefile` | make | 全平台 |
| BuildSystemsPlugin | `meson.build` | `meson setup` + `meson compile` | 全平台 |
| BuildSystemsPlugin | `build.ninja` | ninja | 全平台 |
| BuildSystemsPlugin | `BUILD` / `BUILD.bazel` / `WORKSPACE*` / `MODULE.bazel` | `bazel build //...` | 全平台 |
| BuildSystemsPlugin | `project.pbxproj` | xcodebuild | 全平台（工具本身仅 macOS） |

各后端提供声明式设置页（存于 `<config>/plugins/<id>/settings.json`，由插件自行读取）：

- `cmake`：`build.installPrefix`、`build.cacheVariables`（`NAME=VALUE` / `NAME:TYPE=VALUE` → `-D`）、`build.extraArgs`、`presets.enabled`、`presets.configure`、`presets.build`；预设开启时以 `cmake --preset` / `cmake --build --preset` 驱动，install 追加 `--prefix`。
- `devcpp`（Windows）：`tool.compiler`、`tool.make`、`build.extraArgs`，以及打开项目时覆盖的 `.dev` 属性 `project.outputDir`、`project.outputName`、`project.runArguments`。
- `vs-project`（Windows）：`tool.msbuild`、`build.configuration`、`build.platform`、`build.verbosity`、`build.properties`（`NAME=value` → `/p:`）、`build.maxCpu`、`build.extraArgs`。
- `qmake`：`tool.qmake`、`qt.kitPath`、`qt.kit`、`build.extraArgs`、`build.config`（`CONFIG+=`）；提供 `*.pro` / `*.pri` 高亮。
- `wxwidgets`：`tool.wxConfig`、`build.wxConfigArgs`（查询 `--version` / `--cxxflags` / `--libs`，以 `WX_CONFIG` / `WX_CXXFLAGS` / `WX_LIBS` 传入构建步骤），以及覆盖的 `.cbp` 属性 `cbp.target`、`cbp.output`、`cbp.workingDir`。
- `compile-commands`：`database.generator`（`auto` / `cmake` / `ninja`）、`database.buildDir`、`database.output`、`generate.args`；命令 `compileCommands.generate` 生成编译数据库。
- `custom-command`：`command.build`、`command.workingDir`、`command.timeoutSeconds`、`command.env`；命令 `customCommand.run` 通过宿主进程服务执行（POSIX `/bin/sh -c`，Windows `cmd.exe /c`，清单声明 `process.execute`）。

新建项目由 `ProjectTemplateProvider` / `ProjectCreator` 提供：C++、Go、Python、Rust、Zig 的原有模板，加上 `BasicPlugin` 的 FreeBASIC 控制台程序、`PascalPlugin` 的 Free Pascal / Object Pascal 程序，以及 `BuildSystemsPlugin` 的 Maven、Gradle、Ant、npm、TypeScript、Vite、Webpack、HTML、Make、Meson 模板。其余格式可以打开和构建，但不在"新建项目"向导里。

## 清单里已声明、但 IDE 不当作项目描述文件的条目

下列条目在内核清单中存在，却没有对应的 IDE `ProjectBackend`，因为它们的文件不是项目描述文件。它们不会被静默忽略：`MainWindow` 会在 Build Log 和对话框中说明"没有插件能打开这个格式"，并列出当前可用的项目格式。

| 清单 | 描述文件 | 说明 |
|------|----------|------|
| `css` | `style.css` | 源文件，不是项目描述文件；由 CSS 语言插件高亮 |

## 新增一个 IDE 项目后端

1. 在 `plugins/ide/<Name>Plugin/` 放一个实现 `LightCpp::Plugin::ProjectBackend` 的 Qt 插件；
2. 用 `lightcpp_add_project_plugin()` 注册到 `plugins/ide/CMakeLists.txt`；
3. 在 `tests/LightCppPluginTests/ProjectPluginTests.cpp` 里用 `backendFor()` 加载真实 DLL，覆盖 `canOpenProject`、`openProject` 和 `buildSteps`；
4. 如果对应清单的版本或描述发生变化，同步 `metadata.json` 与本页矩阵。

`tests/test_pm.py` 会校验 IDE 插件元数据与清单版本一致，防止面板显示 `0.1.0` 而清单写 `0.2.0` 的漂移。
