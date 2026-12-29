# 所有权地图：改哪块功能要碰哪些文件

> 面向"我知道要改什么，但不知道该打开哪个文件"的人。
> 想知道**为什么**这样分层，先看 [ide-architecture.md](ide-architecture.md)。
> 想知道新增一项插件能力的**具体步骤**，看 [adding-a-capability.md](adding-a-capability.md)。
>
> 仓库根目录的 `.github/CODEOWNERS` 已经按同样的分区做了路径 → owner 映射
> （目前所有条目都指向同一个账号，是给未来多维护者用的）。本文档是它的**语义版**：
> CODEOWNERS 告诉你"谁批"，本文档告诉你"改这里意味着什么、还会连带改到哪"。

---

## 1. 主表

### 1.1 IDE 侧模块（`src/`）

| 路径 | 负责哪块功能 | 改这里通常意味着什么 |
| --- | --- | --- |
| `src/LightCppCore/` | Qt-free 纯算法：括号匹配、折叠模型、`ReadyGate`、UTF-8 读写、词出现扫描、`Result<T>` | 改动会波及 Text / Project / App / CLI 四处（它们都直接或传递依赖 Core）。因为零依赖、无 Qt，**加单测最容易**（`tests/LightCppCoreTests/`）。新增算法优先放这里而不是塞进 App。 |
| `src/LightCppText/` | 编码探测与转换（UTF-8 / BOM / GBK / Big5 / …）、`TextFile` | 公开头里包含 `LightCpp/Core/Result.hpp`，所以 Core 是 `PUBLIC` 依赖。Linux/macOS 上额外 `PRIVATE` 链接 Iconv。改探测规则会同时影响项目描述文件读取（Project）和 CLI `lightcpp-enc`。 |
| `src/LightCppProject/` | "IDE 对磁盘上项目的全部认知"：构建配置、CMake / Dev-C++ / MSVC / DSP 项目模型、git status 解析、编译器诊断、目录识别 | 全部 Qt Core only（无 widget），可无显示环境单测。**`.dev` / `.vcxproj` 的解析在这里，但"打开它"的后端壳在 `plugins/ide/{DevCpp,Msvc}Plugin/`** —— 改格式解析要同时看这两处。`.cpp` 里 `PRIVATE` 依赖 Text（Dev-C++ 用机器 ANSI 页写文件）。 |
| `src/LightCppTesting/` | 测试域：框架探测（gtest / Catch2 / Boost.Test / CTest）、四种输出解析、运行计划、lcov/gcov 覆盖率 | 公开头（`TestModel.hpp` / `TestRunner.hpp` / `CoverageReport.hpp`）在 `Include/LightCpp/Testing/`，**已跟踪**。UI 侧在 `src/LightCppApp/Source/TestExplorerPanel.cpp`。 |
| `src/LightCppWorkbench/` | 19 个"读工具输出 → 判定 → 展示"的纯文本域：静态分析报告、Git 模型/三方合并/diff、Markdown+RST 渲染、Qt 工程文件与预览、LSP 数据模型、编辑器工具、调试符号、包管理器、hex/log 查看器、终端模拟器、PTY、shell 集成、外部工具、文档目录 | 最大的非 App 模块（13459 行），但**零跨模块依赖**（只 Qt Core + Xml），是 App 层"把逻辑挪出来以便单测"的主要去处。新增一个"解析某工具输出"的功能，先问能不能放这里。 |
| `src/LightCppSettings/` | 配置模型：`<exe dir>/config/` 下的 JSON 文档（toolchain 注册表、kit、默认值、偏好设置）+ workspace 覆盖层的合并规则 | **`IdeServices::setting*` 五个虚函数读写的正是这个模块的 `preferences()` 序列化结果**（`LightCpp::Settings::toJson(settings_->preferences())`）。加一个新的偏好项 = 改 `SettingsTypes.hpp` + `SettingsJson.cpp` + App 的 `applyPreferences()` + 可能还要动 `ide.settings` 的可写路径白名单。 |
| `src/LightCppPlugin/` | **插件框架**：`Plugin` 基类、**`IdeServices` 白名单接口**、`ProjectBackend` 扩展点、`PluginManager`（`QPluginLoader` + 热卸载）、`PluginPaths`、`PluginTypes` | **这是插件能力面的"宪法"。** `IdeServices` 里声明的每个虚函数就是插件被允许做的全部。改这里会同时要求改 `MainWindow`（实现）和 `LuaPluginHost`（Lua 绑定）。加纯虚函数会让所有 stub host 编译不过（见 adding-a-capability.md）。`PluginTypes` 刻意放在这里而不是 Project/App，是为了让插件 dll 只链 `LightCppPlugin` + Qt Core。 |
| `src/LightCppLua/` | 沙箱化 Lua 5.4 宿主：`LuaSandbox`（分配器 + 预算 + 标准库白名单）、`LuaPluginHost`（`*.lua` → `Plugin` 适配、LuaBridge3 绑定 `ide.*`、**撤销日志 `UiTextUndo`**） | **插件能力面的"Lua 侧 + 撤销侧"。** 新增一项会改 IDE 状态的能力，必须在这里同时加 `addFunction` 和 `UiTextUndo` 记录，否则禁用插件后 IDE 回不到原状。`LuaPluginHost.hpp` 顶部那段 `ide.*` 清单注释是 Lua 插件作者唯一的 API 文档，**改绑定就要同步改它**。 |
| `src/LightCppApp/` | **IDE 本体**，唯一用 Qt Widgets 的模块，唯一实现 `IdeServices` 的地方 | 见下面 1.2 的细分。 |
| `plugins/ide/` | 随 IDE 分发的**内置插件实现**：10 个 `ProjectBackend` dll（`DevCpp` / `Msvc` 仅 Windows；`CMake` / `Go` / `Rust` / `Python` / `Zig` / `QtCpp` / `WxWidgets` / `BuildSystems` 全平台；`BuildSystems` 覆盖 Maven、Gradle、Ant、npm 系、Vite、Webpack、TypeScript、SWC、HTML、Make、Meson、Ninja、Bazel、Xcode）（简体中文界面翻译现已统一使用 `src/LightCppApp/translations/lightcpp_zh_CN.{ts,qm}`） | 每个插件一个目录：`XxxBackend.cpp` + `metadata.json` + `CMakeLists.txt`。`metadata.json` 只有 `name` / `version` / `publisher` / `description`（`PluginManager` 从 `QPluginLoader::metaData().MetaData.publisher` 读 publisher）。**注意：仓库根的 `plugins/` 是内核的插件树（清单 + 原生实现），跟这里无关**（ide-architecture.md 第 4 节）。 |

### 1.2 `src/LightCppApp/` 内部细分

`LightCppApp` 有 90 个文件，是最容易"不知道该开哪个"的地方。

| 路径 | 功能 | 备注 |
| --- | --- | --- |
| `Source/MainWindow.cpp` + `Include/.../MainWindow.hpp` | **窗口骨架 + `IdeServices` 的全部实现** | **15670 行 / 1709 行。跨模块改动热点，见第 2 节。** |
| `Source/CodeEditor.cpp` / `CppTokenScan.cpp` / `CompletionPopup.cpp` / `FindBar.cpp` / `FindScan.cpp`（语法高亮在 `plugins/ide/CppBasePlugin/CppSyntaxHighlighter.cpp`） | 编辑器本体、语法高亮（8 个配色角色）、补全弹窗、查找栏 | `CppTokenScan` 被单独拆出来是因为它是纯字符串行走（Qt Core only），能被 `tests/LightCppAppTests` 编译；实际编译的高亮器位于 `plugins/ide/CppBasePlugin/CppSyntaxHighlighter.cpp`（`defaultColors()` 含 8 个角色：`keyword` / `type` / `string` / `comment` / `preprocessor` / `number` / `function` / `todo`）。 |
| `Source/LanguageServerClient.cpp` / `LspResponse.cpp` / `LibClangCompleter.cpp` / `LspLocationsDialog.cpp` | LSP 客户端（clangd / ccls）、libclang 补全、位置跳转对话框 | `LibClangCompleter` 用 libclang 的稳定 C API，运行时解析动态库；构建期需要 `clang-c/Index.h`（找不到直接 `FATAL_ERROR`）。 |
| `Source/DebuggerController.cpp` + `Source/Debug/*` + `Source/DebugViewsPanel.cpp` | 调试器：三后端（gdb / lldb / cdb）控制器、GDB/MI 文法、8 类断点、8 页签检查视图 | `Debug/` 下的四个文件是"把方言解析成统一 shape"的纯逻辑，被 `LightCppAppTests` 直接编译。 |
| `Source/GitClient.cpp` / `GitCommandPolicy.cpp` / `GitBranchDialog.cpp` / `Source/Git*.cpp` | Git 面板、分支/标签/远程/stash 对话框、命令队列与策略 | `GitClient` 是"没有工作目录就拒绝跑 git"的队列；`GitCommandPolicy` 是命令白名单。两者 Qt Core only，有单测。 |
| `Source/CodeFormatter.cpp` / `BatchFormatter.cpp` / `Source/CompileDatabase.cpp` | clang-format 单文件/批量格式化、compile_commands 解析 | `CodeFormatter` 是 QProcess 上的状态机，有单测。 |
| `Source/OutputPanel.cpp` | 输出面板（Build / Plugins / Server / Ccls / LibClang 等通道） | **`IdeServices::log()` 的落点就是 `outputPanel_->appendPluginOutput()`。** |
| `Source/SettingsDialog.cpp` + `DefaultSettings.cpp` | 设置对话框、默认值 | 简体中文翻译现由 `src/LightCppApp/translations/lightcpp_zh_CN.{ts,qm}` 统一维护（原 `plugins/ide/lua/zh-cn.lua` 已移除；`ide.ui.setWidgetTexts(map)` 仍保留供第三方 Lua 语言包使用）。 |
| `Source/TestExplorerPanel.cpp` / `AnalysisPanel.cpp` / `FileExplorer.cpp` / `StartupPage.cpp` / `CommandPalette.cpp` / `MarkdownPreviewDialog.cpp` / `TerminalWidget.cpp` / `TerminalLaunch.cpp` | 测试浏览器、静态分析面板、文件浏览器、启动页、命令面板、Markdown/RST 预览、终端 | `TerminalLaunch` 是"往内嵌终端里打哪一行"的小逻辑，被单独拆出来单测。 |
| `Source/ProcessTree*.cpp` / `ProcessShutdown.cpp` | 进程树（Windows / POSIX 双后端）与关闭策略 | 平台源文件由顶层 `CMakeLists.txt` 的 `LIGHTCPP_PROCESS_TREE_PLATFORM_SOURCE` 统一选择，**App 和它的测试编译的是同一份实现**。 |
| `Source/ToolchainPaths.cpp` / `MsvcToolchain.cpp` / `MsvcNames.cpp` / `KitToolchainOptions.cpp` | 工具链路径、MSVC 探测、kit 选项 | MSVC 相关只对 MSVC kit 生效。 |
| `Source/main.cpp` | 入口 | 极小。 |

### 1.3 测试（`tests/`）

| 路径 | 测什么 | 备注 |
| --- | --- | --- |
| `tests/LightCppCoreTests/` | Core | |
| `tests/LightCppTextTests/` | Text | Linux 上有 6 个 GBK/Big5 用例因无 CJK locale 而 skip（预期行为） |
| `tests/LightCppProjectTests/` | Project | |
| `tests/LightCppTestingTests/` | Testing | `CMakeLists.txt` 里 `PRIVATE` 加了 `src/LightCppTesting/Include` |
| `tests/LightCppWorkbenchTests/` | Workbench | |
| `tests/LightCppSettingsTests/` | Settings | |
| `tests/LightCppPluginTests/` | `PluginManager` / `PluginPaths` / `ProjectPlugin` | |
| **`tests/LightCppLuaTests/LuaPluginHostTests.cpp`** | **Lua 宿主：`ide.*` 全部能力、撤销回滚、沙箱预算** | **插件能力面的第 4 处改动点。** 里面的 `StubServices` 是"照真实契约做的迷你 host"（自己实现了 dot path / JSON 文本 / 双层合并），**新能力的 stub 必须照这个标准写，不能简化**。文件约 1,026 行 / 20 个 `TEST`（快照）。 |
| `tests/LightCppLuaTests/LuaSandboxTests.cpp` | 沙箱本身（内存上限、指令预算、时间预算、库白名单、栈深度守恒） | |
| `tests/LightCppAppTests/` | **App 层里 Qt6::Core-only 的那部分** | `CMakeLists.txt` 直接把 App 的 `.cpp` 列进测试目标（`CodeFormatter.cpp` / `GitClient.cpp` / `DebuggerController.cpp` / `LanguageServerClient.cpp` / `Debug/*.cpp` …），**不链接 `lightcpp`**。所以一个 App 逻辑能不能单测，取决于它是否被 widget 依赖。 |
| `tests/test_pm.py` | **内核**的 Python 参考实现 | 属于内核，不属于 IDE |

### 1.4 内核侧（`core/`、`plugins/`、`catalog/`、`schemas/`、`tools/`）

| 路径 | 功能 | 改这里意味着什么 |
| --- | --- | --- |
| `core/src/*.cpp` + `core/include/lightcpp/*.h` | 内核实现：json / version / fs / text / manifest / validator / resolver / docgen / host / cli_main | **C++17**，自己的 `project()`、自己的警告 target。`plugin_api.h` 是 **C ABI**（`lightcpp_plugin_entry`），跟 IDE 的 `IdeServices` 毫无关系。 |
| `plugins/kernel/<Name>Plugin/*` | 内核原生插件：`BuildSystemCore`、`CppBasePlugin`、`ClangCorePlugin`、`GdbPlugin`、`TestCorePlugin`、各语言插件、`CMake`/`Make`/`Meson`/`Ninja` 等，以及共用 `plugins/kernel/RegistrationPlugin.cpp` 的纯注册插件 | 只放实现代码（`CMakeLists.txt` + `*.cpp`）；清单统一在 `manifests/<id>/plugin.json`。整个 `plugins/` 可脱离内核与 IDE 独立构建（见 `docs/PROJECT-LAYOUT.md`）。 |
| `core/tests/` | 内核单测（自研 `test_framework.h`，不用 GTest） | |
| `core/cmake/LightCppPlugins.cmake` | 内核插件的构建辅助 | |
| `manifests/<id>/plugin.json` | **61 个清单**，只放清单，实现代码在 `plugins/` | 清单是契约，改动后必须跑 `python tools/lightcpp_pm.py docs` 重新生成 `docs/PLUGINS.md` 和 `docs/FEATURES.md`。目录里除清单之外不要放无关文件（validator 会把没有 `plugin.json` 的目录报成残缺插件）。 |
| `catalog/features.json` | 189 条功能条目 / 功能集 | **先登记功能，再写插件**（`PLUGIN-AUTHORING.md` 明确要求）。 |
| `catalog/invariants.json` | 规划不变量（`devcpp-requires-make`、`cmake-pulls-ninja`、`cpp-pack-members` …） | 任何一条不满足 → `validate` 报 `E100`–`E105`。 |
| `schemas/plugin.schema.json` | 清单的 JSON Schema（结构层） | 语义校验不在这里，在 `tools/lightcpp_pm.py`。 |
| `tools/lightcpp_pm.py` | **Python 参考实现**（`validate` / `docs` / `resolve` / `host`） | **与 C++ 的 `lightcpp-pm` 输出必须逐字节一致**（`scripts/cli_parity.sh` 在 POSIX CI 上对拍）。改一处必须改两处。 |

### 1.5 构建与协作设施

| 路径 | 改这里意味着什么 |
| --- | --- |
| `CMakeLists.txt` | 顶层：全局 C++20、`LIGHTCPP_VERSION_STRING`、`LightCppWarnings`（`-Wall -Wextra -Werror` / `/W4 /WX`）、`NOMINMAX`、Qt 查找、CPM、GoogleTest、平台进程树源文件选择、11 个 `add_subdirectory`、`LIGHTCPP_BUILD_KERNEL`。**新增 `src/` 模块要在这里加一行。** |
| `CMakePresets.json` | 5+ 个 preset（`msys2-ucrt64` / `msys2-ucrt64-coverage` / `ci` / `native` / `msvc2022` / `msvc2026`）。test preset 的 `noTestsAction: "error"` 意味着过滤后零测试算**失败**。 |
| `cmake/_fetch_deps.cmake` | 拉取 Lua 5.4.7 + LuaBridge3 到 `third_party/`。幂等、校验 tarball 大小、多镜像。**每次全新 clone 都要先跑 `cmake -P cmake/_fetch_deps.cmake`。** |
| `cmake/CPM.cmake` | 依赖管理（只有这一个文件）。 |
| `scripts/build_all.sh` / `cli_parity.sh` / `package.sh` | 全量构建、C++/Python 对拍、打包。 |
| `.github/workflows/build.yml` | **只构建 `core/`**（4 平台矩阵 + ASan/UBSan）+ 打包。**不碰 Qt IDE。** |
| `.github/workflows/validate.yml` | Python 参考实现的 `validate --strict` / `docs --check` / unittest。 |
| `.github/workflows/ci.yml` | **目标分支 = `master`** 才跑：Windows MSYS2 全量构建 + ctest + 内核清单严格校验。MSVC / Linux / macOS job 只在手动 `workflow_dispatch` + `full_validation` 时跑。 |
| `.github/workflows/pr-ide.yml` | 所有 PR + `feat/**` / `review/**` push：Linux / Qt 6.8.3 / `native` preset 全量构建 + ctest。 |
| `.github/CODEOWNERS` | 路径 → owner。与本文档分区一致。 |
| `CONTRIBUTING.md`（未提交，新增） | 构建、分支模型、代码风格、提交规范、**能力面改动的固定几处**、已知坑。 |
| `.editorconfig`（未提交，新增） | 4 空格 / LF / UTF-8 无 BOM / 文件末尾一个换行；JSON/YAML 2 空格。 |

---

## 2. 跨模块改动热点

### 2.1 热点一：新增一项插件能力（**固定 5 个文件**）

这是本仓库最频繁、也最容易改漏的跨模块改动。**改漏任何一处，能力就是"声明了但没人能用"
或者"能用但没法撤销"。**

| # | 文件 | 角色 | 改漏的后果 |
| --- | --- | --- | --- |
| 1 | `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp` | **声明**：`class IdeServices` 里加虚函数，**带默认 no-op 实现（不能是 `= 0`）** + 边界语义注释 + getter 加 `[[nodiscard]]` | 能力不存在；或写成纯虚导致 `LuaPluginHostTests.cpp` 里所有 stub host 编译不过 |
| 2 | `src/LightCppApp/Include/LightCpp/App/MainWindow.hpp` | **实现声明**：在 `// --- LightCpp::Plugin::IdeServices` 注释块下加 `override` | 链接错误（`MainWindow` 是抽象类） |
| 3 | `src/LightCppApp/Source/MainWindow.cpp` | **实现**：12398 行的巨型文件，放到同类能力旁边 | 能力对 C++ 插件可用，对 Lua 不可用 |
| 4 | `src/LightCppLua/Source/LuaPluginHost.cpp` | **Lua 绑定**（`registerIdeApi()` 里 `.addFunction`）+ **撤销日志**（`UiTextUndo` 加字段 + `restoreUiTexts()` 加回放） | Lua 插件用不了；或**禁用插件后 IDE 停留在被改过的状态回不去** |
| 4b | `src/LightCppLua/Include/LightCpp/Lua/LuaPluginHost.hpp` | 顶部那段 `ide.*` API 清单注释 —— Lua 插件作者唯一的 API 文档 | 文档漂移（已经漂了：漏了 `settings` / `status` / `layout`） |
| 5 | `tests/LightCppLuaTests/LuaPluginHostTests.cpp` | **测试**：`StubServices` 加 stub + 加 `TEST` | 能力没有回归保护；stub 简化了契约会让错误转换蒙混过关 |

**`MainWindow.cpp` 里 `IdeServices` 实现的分布**（快照，会漂）：

| 行区间 | 内容 |
| --- | --- |
| ~2106–2149 | `log` / `activeEditorPath` / `editorText` / `setEditorText` / `insertAtCursor` / `gotoLine` |
| ~2151–2273 | action / menu：`actionIds` / `actionText` / `setActionText` / `menuIds` / `menuTitle` / `setMenuTitle` / `setActionIcon` / `restoreActionIcon` / `setActionVisible` |
| ~2275–2379 | appearance：`syntaxColors` / `setSyntaxColors` / `editorFont*` / `setEditorFont` / `editorBackground` / `editorForeground` / `setEditorColors` |
| ~2381–2466 | panels：`panelIds` / `panelVisible` / `setPanelVisible` |
| ~2468–2840 | **settings**：匿名 namespace 里的 `compactJson` / `parseJsonValue` / `splitSettingPath` / `valueAtPath` / `setAtPath` / `removeAtPath` / `collectSettingKeys` / `isWritableSettingPath`，然后 `settingKeys` / `settingValue` / `settingIsSet` / `setSettingValue` / `clearSettingValue` / `readOwnPreferencesDocument` / `writeOwnPreferencesDocument` |
| ~2842–2895 | commands：`registerCommand` / `removePluginCommands` |
| ~2890–3100 | status bar + layout（`statusItemWidget` / `statusItemIsPermanent` / `builtinStatusItem` / `statusBarVisible` / `statusItem*` / `addStatusItem` / `removeStatusItem` / `layoutIds` / `layoutSizes` / `setLayoutSizes` / `sidePanelTabPosition`） |
| ~3332–3420 | `createActions()` |
| ~7091–7180 | **action id 表**（88 条 `{actXxx_, "actionXxx"}`）+ `createMenuBar()`（~7215 行起，10 个固定 `addMenu` 菜单） |

**插件相关的 `MainWindow` 成员**（`MainWindow.hpp` ~1170–1300）：

| 成员 | 作用 |
| --- | --- |
| `pluginIconSnapshot_` `QHash<QString,QIcon>` | action id → 插件第一次改图标前的 `QIcon`。**`QIcon` 无法从路径反推，所以撤销只能靠这个快照**；`restoreActionIcon()` 用完即删。 |
| `statusItemsHidden_` `QSet<QString>` | 插件隐藏了哪些状态栏项。`removeWidget()` 不改变 parent，所以"是否还在栏里"只能靠这个集合判断，否则恢复时会重复插入。 |
| `pluginStatusItems_` `QHash<QString,QLabel*>` | 插件加的状态栏标签，key 是 `"<plugin>.<id>"`。 |
| `pluginStatusItemPermanent_` `QHash<QString,bool>` | 插件项加在哪一侧，隐藏/恢复时放回原位。 |
| `syntaxColors_` `QHash<QString,QColor>` | 插件装的主题。空 = 用高亮器内置表。**存这里而不只存在编辑器里，是为了之后新开的标签页也能继承。** |
| `editorBackground_` / `editorForeground_` `QColor` | 同上，无效 = 内置调色板。 |
| `editorFont_` `QFont` | 插件装的编辑器字体。 |
| `pluginManager_` / `pluginDir_` / `pluginsMenu_` | 插件管理器、解析好的插件目录、Plugins 菜单（懒创建）。 |
| `cppReloadPending_` | 有 C++ 插件被禁用但 dll 还在进程里，需要重启才生效。 |

### 2.2 热点二：新增一个 `src/` 模块

要碰的地方：`CMakeLists.txt`（加 `add_subdirectory`）→ 新模块的 `CMakeLists.txt` →
`src/LightCppApp/CMakeLists.txt`（**两处**：`target_include_directories` 和
`target_link_libraries`）→ `CMakeLists.txt` 的 `BUILD_TESTING` 块（加
`add_subdirectory(tests/LightCppXxxTests)`）→ `tests/LightCppXxxTests/CMakeLists.txt` →
`.github/CODEOWNERS`（加两段：src 模块 + tests 目录）。

### 2.3 热点三：改一个项目格式（`.dev` / `.vcxproj` / 新格式）

**解析在 `LightCppProject`，"打开它"的后端壳在 `LightCppPlugins/<X>Plugin`**，IDE 核心
本身除了 CMake 不认识任何具体格式。所以：

- 改已有格式的解析：`src/LightCppProject/Source/{DevCppProject,MsvcProject,DspProject}.cpp`
  + 对应 `tests/LightCppProjectTests/` + 可能 `plugins/ide/{DevCpp,Msvc}Plugin/*Backend.cpp`
- 加新格式：`src/LightCppProject/`（模型 + 单测）→ 新建
  `plugins/ide/<X>Plugin/{XBackend.cpp,metadata.json,CMakeLists.txt}` →
  `plugins/ide/CMakeLists.txt`（`add_subdirectory`，Windows-only 的要包在
  `if(WIN32)` 里）→ `tests/LightCppPluginTests/ProjectPluginTests.cpp`

### 2.4 热点四：改一个偏好设置项

`src/LightCppSettings/Include/LightCpp/Settings/SettingsTypes.hpp`（结构体字段）→
`src/LightCppSettings/Source/SettingsJson.cpp`（`toJson` / 反序列化）→
`src/LightCppApp/Source/MainWindow.cpp` 的 `applyPreferences()`（应用）→
`src/LightCppApp/Source/SettingsDialog.cpp`（UI）→
**`src/LightCppApp/translations/lightcpp_zh_CN.ts` 的 `SettingsDialog` 上下文**（source 是
`SettingsDialog.cpp` 里 `tr()` 的英文原文，改文案要同步）→
`tests/LightCppSettingsTests/`。

注意：`ide.settings.*` 是按**点路径**读写的，所以新偏好项**自动**对插件可见，
不需要改 `Plugin.hpp` / `LuaPluginHost.cpp`。但 `MainWindow::isWritableSettingPath()`
只拒绝两类路径：文档头（`type` / `id`）和 `plugins.*` 整块。

### 2.5 热点五：改一个 action / menu 的 id 或文案

- id 在 `MainWindow.cpp` `createActions()` 末尾的 `actionNames` 哈希表（88 条）和
  `createMenuBar()` 里的 `setObjectName(QStringLiteral("menuXxx"))`（10 个固定顶层/子菜单；含动态插件菜单）。**这是插件
  寻址的契约** —— 改 id 等于破坏所有按 id 寻址的插件（第三方 Lua 插件可按 id
  的映射）。
- 文案是 `tr("...")`，由 `src/LightCppApp/translations/lightcpp_zh_CN.{ts,qm}` 翻译。改英文文案
  不会破坏语言包（它按 id 映射），但改 id 会。

### 2.6 热点六：C++ 与 Python 两份内核实现

`core/src/*.cpp`（C++）与 `tools/lightcpp_pm.py`（Python）**输出必须逐字节一致**，
`scripts/cli_parity.sh` 在 POSIX CI 上对拍。改任何一边的 `validate` / `docs` / `resolve` /
`host` 输出格式，必须同时改另一边，否则 `build.yml` 的"对拍"步骤会红。

---

## 3. 不要动的地方

| 路径 | 为什么 |
| --- | --- |
| `third_party/googletest-1.14.0/` | vendored 的 GoogleTest，**已提交**。改动会让"离线可构建"的保证失效。 |
| `third_party/lua-5.4.7/`、`third_party/LuaBridge3-3.0-rc12/` | 由 `cmake/_fetch_deps.cmake` 拉取的**上游源码**，被 `.gitignore` 忽略（`third_party/*` + 白名单只放行 googletest）。改了会被下次 fetch 覆盖，也进不了提交。`LightCppLuaCore` 编译时用 `-w` / `/w` 关掉了警告 —— 上游 C 代码的警告"不归我们修"。 |
| `docs/PLUGINS.md`、`docs/FEATURES.md` | **生成产物**（`python tools/lightcpp_pm.py docs`）。CI 跑 `docs --check`，手改会红。 |
| `build/`、`build-*/`、`Testing/`、`config/`、`coverage*` | 本地产物 / 运行时目录，已 gitignore。 |
| `LICENSE` | — |
| `plugins/<id>/` 下**既不是清单也不是实现**的文件 | 插件目录只放 `plugin.json`、`CMakeLists.txt` 与实现源码。 |

---

## 4. 读代码时发现的所有权/职责问题

> 第 2、5 条**已修复**。保留原文是为了让人知道那些代码为什么长这样。

1. **`IdeServices` 的实现 100% 集中在 `MainWindow.cpp`（15670 行）。** 插件能力面每增长
   一项，这个文件就长一截，而它已经是仓库里最大的文件。能力实现没有按域拆分到
   `LightCppApp` 的其他文件里（对比：`Debug/`、`GitClient.cpp`、`CodeFormatter.cpp` 这些
   非 widget 逻辑都被拆出去并单测了，但插件能力实现没有）。**这是事实描述，不是"该重构"
   的建议** —— 但新人需要知道"改插件能力 = 改一个 1.3 万行的文件"。
2. ~~**`src/LightCppTesting/Include/` 被 `.gitignore` 整目录吞掉。**~~ **已修复**（`58cdc3f`）：
   三个公开头都已跟踪。
3. **`plugins/ide/` 与 `plugins/kernel/` 都位于 `plugins/` 下但互不共用代码**（前者是 IDE 的
   Qt 动态库/Lua 插件，后者是内核的 C ABI 原生插件；清单统一在 `manifests/`）。
4. ~~**`zh-cn.lua` 在等一个不存在的 `ide.ui.setWidgetTexts(map)`。**~~ **已实现并迁移**：
   `ide.ui.setWidgetTexts(map)` 已在 `LuaPluginHost.cpp` 注册供第三方 Lua 插件使用；内置简体中文翻译已统一迁至原生 Qt `lightcpp_zh_CN.{ts,qm}`，不再随包分发 `plugins/ide/lua/zh-cn.lua`。
5. ~~**`LuaPluginHost.hpp` 顶部的 `ide.*` 清单注释漏了 3 个命名空间。**~~ **已修复**：
   当前 `LuaPluginHost.cpp` 已注册 **16 个命名空间、93 个函数**（以源码 `beginNamespace` / `addFunction` / `addCFunction` 为准）。
6. ~~**`docs/IMPLEMENTATION-STATUS.md` 说语法高亮是"七类"，实际是 8 个角色。**~~ **已修复**：
   已同步为 `plugins/ide/CppBasePlugin/CppSyntaxHighlighter.cpp` 的 8 类格式（含 `todo`）。
7. **两个不相关的库共用 CMake 别名 `LightCpp::Core`**（ide-architecture.md 问题 2）。目前靠
   `core/CMakeLists.txt` 里的 `project()` 边界才不报错。
8. ~~**`docs/architecture.md` 与 `docs/ARCHITECTURE.md` 只差大小写。**~~ **已修复**：
   IDE 侧文档已改名为 `docs/ide-architecture.md`，内核清单层文档保留 `docs/ARCHITECTURE.md`，
   相关链接已同步。Windows/macOS 默认大小写不敏感文件系统上的 checkout 冲突已消除。
