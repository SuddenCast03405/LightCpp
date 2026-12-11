# 架构与模块地图（Qt IDE 侧）

> **本文档的范围**：`src/`、`apps/`、`tests/` —— 也就是 Qt 6 Widgets 写的那个 C/C++ IDE。
>
> 仓库里还有**第二套完全独立的东西**：插件生态内核（`core/`、`plugins/`、`catalog/`、
> `schemas/`、`tools/`）。它跟 Qt IDE **没有一行代码共用**，只是同仓、同版本号。
> 关于它的"架构"已经在 [ARCHITECTURE.md](ARCHITECTURE.md) 里（那份讲的是**清单层**的
> 分层：core / language / build-framework / build-system / debugger / tooling / pack）。
> 两份文档名字像，内容不重叠 —— 别读错。
>
> 想快速上手（构建、分支、提交规范、能力面改动流程）先看仓库根目录的 `CONTRIBUTING.md`。

本文档里所有依赖方向都来自 **`CMakeLists.txt` 的 `target_link_libraries`** 与
**实际的 `#include "LightCpp/<Module>/..."`**，两者交叉核对过。第 9 节给出自行复核的命令。

---

## 1. 一句话总览

```
                    ┌──────────────────────────────────────────┐
                    │  LightCppApp  (可执行文件 lightcpp)        │  ← 唯一用 Qt Widgets 的模块
                    │  MainWindow 实现 IdeServices              │
                    └──────┬───────┬───────┬───────┬───────────┘
                           │       │       │       │
        ┌──────────────────┘       │       │       └──────────────────┐
        ▼                          ▼       ▼                          ▼
┌───────────────┐        ┌──────────────────┐              ┌───────────────────┐
│ LightCppLua   │        │ LightCppProject  │              │ LightCppWorkbench │
│ (Lua 沙箱宿主) │        │ (项目模型)        │              │ LightCppTesting   │
└───────┬───────┘        └────────┬─────────┘              │ LightCppSettings  │
        │                         │                        │ (各自独立的叶子)   │
        ▼                         ▼                        └───────────────────┘
┌───────────────┐        ┌──────────────────┐
│ LightCppPlugin│        │ LightCppText     │
│ (插件框架)     │        │ (编码探测/转换)   │
└───────────────┘        └────────┬─────────┘
                                  ▼
                         ┌──────────────────┐
                         │ LightCppCore     │  ← 唯一 Qt-free 的模块
                         │ (纯算法叶子)      │
                         └──────────────────┘

   运行时旁路： LightCppPlugins/*  (8 个 QPluginLoader dll，只依赖 LightCppPlugin
                [+ LightCppProject]，由 lightcpp 在启动时加载，不参与静态链接)
```

**结论先说：没有循环依赖，没有反向依赖。** 依赖图是一个 DAG，`LightCppApp` 是唯一的汇聚点。
发现的架构问题（不是依赖方向问题）列在第 8 节。

---

## 2. 模块清单与依赖方向

### 2.1 依赖矩阵

行 = 谁，列 = 依赖谁。`C` = CMake 里 `target_link_libraries` 声明了；`I` = 源码里真的
`#include` 了；`C+I` = 两者都有。空白 = 无。

| 模块 \ 依赖 | Core | Text | Project | Testing | Workbench | Settings | Plugin | Lua | Qt Widgets |
| --- | :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: |
| **LightCppCore** | — | | | | | | | | |
| **LightCppText** | C+I | — | | | | | | | |
| **LightCppProject** | C | C+I | — | | | | | | |
| **LightCppTesting** | | | | — | | | | | |
| **LightCppWorkbench** | | | | | — | | | | |
| **LightCppSettings** | | | | | | — | | | |
| **LightCppPlugin** | | | | | | | — | | |
| **LightCppLua** | | | | | | | C+I | — | |
| **LightCppPlugins**（dll） | | | C+I（仅 2 个） | | | | C+I | | |
| **LightCppApp** | C+I | C+I | C+I | C+I | C+I | C+I | C+I | C+I | ✔ |
| **apps/LightCppEncodingCli** | C | C | | | | | | | |

几个需要解释的格子：

- **Project → Core 只有 `C` 没有 `I`**：`LightCppProject` 在 CMake 里 `PRIVATE` 链接了
  `LightCppCore`，但源码里没有任何 `#include "LightCpp/Core/..."`。这是**传递依赖的显式声明**
  （因为它链接了 Text，而 Text 的公开头 `Converter.hpp` / `TextFile.hpp` 里有
  `#include "LightCpp/Core/Result.hpp"`）。属于"为了链接期正确而写"，不是"用到了"。
- **Project → Text 是 `PRIVATE` 且只出现在 `.cpp` 里**：`DevCppProject.cpp` 与
  `ProjectText.cpp` 包含 `LightCpp/Text/{Converter,Encoding}.hpp`；`Include/` 下的任何
  Project 头都不包含 Text 头。所以 Text **没有**泄漏进 Project 的公开 API —— 这是对的。
- **Text → Core 是 `PUBLIC` 且出现在公开头里**：`Converter.hpp` / `TextFile.hpp` 包含
  `LightCpp/Core/Result.hpp`。CMake 里 `LightCppCore` 是 `PUBLIC` 依赖，方向与实际一致。
- **Testing / Workbench / Settings / Plugin 四个模块互不相干**：它们都只依赖 `Qt6::Core`
  （Workbench 额外 `PRIVATE Qt6::Xml`，Plugin 额外 `PUBLIC Qt6::Gui`），彼此之间零依赖。
- **LightCppPlugins → Project 只发生在 2 个插件**：`MsvcBackend.cpp` 包含
  `LightCpp/Project/{DspProject,MsvcProject}.hpp`，`DevCppBackend.cpp` 包含
  `LightCpp/Project/{BuildConfiguration,DevCppProject}.hpp`；这两个插件的
  `CMakeLists.txt` 各自显式链接了 `LightCppProject`。其余 6 个后端走
  `lightcpp_add_project_plugin()` 辅助函数，**只**链接 `LightCppPlugin` + `Qt6::Core`。

### 2.2 逐模块说明

| 模块 | 类型 / 产物 | 规模 | 职责 | 依赖 | 被谁依赖 |
| --- | --- | --- | --- | --- | --- |
| **LightCppCore** | STATIC 库 `LightCppCore`（别名 `LightCpp::Core`） | 12 文件 / 1178 行 | **唯一 Qt-free 的模块。** 括号匹配、折叠模型、`ReadyGate`、UTF-8 文件读写、词出现扫描、`Result<T>` 错误类型。纯算法。 | 无（只 `PRIVATE LightCppWarnings`） | Text、Project（传递）、App、apps/LightCppEncodingCli |
| **LightCppText** | STATIC 库 | 6 文件 / 1778 行 | 编码探测（UTF-8 / BOM / GBK / Big5 / …）与转换、`TextFile` 读写。 | `PUBLIC Qt6::Core` + `PUBLIC LightCppCore`；`PRIVATE` Iconv（非 Windows） | Project、App、apps/LightCppEncodingCli |
| **LightCppProject** | STATIC 库 | 19 文件 / 4406 行 | "IDE 对磁盘上一个项目的全部认知"：构建配置、CMake / Dev-C++ / MSVC / DSP 项目模型、git status 解析、编译器诊断、目录内容识别。刻意 Qt Core only（无 widget），所以能在无显示环境下单测。 | `PUBLIC Qt6::Core` + `Qt6::Xml`；`PRIVATE` Text + Core | App、DevCppPlugin、MsvcPlugin |
| **LightCppTesting** | STATIC 库 | 4 文件 / 1276 行 | 测试域引擎：框架探测（gtest / Catch2 / Boost.Test / CTest）、四种输出解析、运行计划、lcov/gcov 覆盖率报告。公开头（`TestModel.hpp` / `TestRunner.hpp` / `CoverageReport.hpp`）在 `Include/LightCpp/Testing/`，**已跟踪**（见第 8 节问题 1，已修）。 | `PUBLIC Qt6::Core` | App（`TestExplorerPanel.hpp`）、tests/LightCppTestingTests |
| **LightCppWorkbench** | STATIC 库 | 38 文件 / 13459 行 | 19 个"读工具打印的文本 → 判定 → 展示"的纯文本域：静态分析报告、Git 模型/三方合并/diff、Markdown+RST 渲染、Qt 工程文件与预览、LSP 数据模型、编辑器工具、调试符号层、包管理器、hex/log 查看器、终端模拟器、PTY、shell 集成、外部工具、文档目录。 | `PUBLIC Qt6::Core`；`PRIVATE Qt6::Xml` | App、tests/LightCppAppTests、tests/LightCppWorkbenchTests |
| **LightCppSettings** | STATIC 库 | 7 文件 / 2516 行 | 配置模型：可执行文件旁 `config/` 下的 JSON 文档（toolchain 注册表、kit、默认值、偏好设置），带 workspace 覆盖层。`SettingsStore` / `SettingsJson` / `ToolchainScanner`。 | `PUBLIC Qt6::Core` | App |
| **LightCppPlugin** | STATIC 库（AUTOMOC） | 7 文件 / 893 行 | **插件框架**：`Plugin` 基类、`IdeServices` 纯虚接口、`ProjectBackend` 扩展点、`PluginManager`（`QPluginLoader`）、`PluginPaths`（插件目录解析）、`PluginTypes`（`BuildStep` / `ProjectSummary` / `BuildRequest`）。**Qt Core + Qt Gui**（Gui 只为 `QColor`），不创建任何 widget。 | `PUBLIC Qt6::Core` + `Qt6::Gui` | Lua、LightCppPlugins、App |
| **LightCppLua** | STATIC 库 | 4 文件 / 2418 行 | **沙箱化 Lua 5.4 插件宿主**：`LuaSandbox`（自定义分配器 + 指令/时间预算 + 标准库白名单）与 `LuaPluginHost`（把 `*.lua` 适配成 `Plugin`，用 LuaBridge3 绑定 `ide.*`）。 | `PUBLIC` LightCppLuaCore（vendored Lua 5.4.7）+ LightCppLuaBridge（LuaBridge3，INTERFACE）+ LightCppPlugin + `Qt6::Core` | App（只有 `MainWindow.cpp` 一处 include） |
| **LightCppApp** | 可执行文件 `lightcpp`（AUTOMOC） | 90 文件 / 38543 行 | **IDE 本体。** 菜单/工具栏/标签编辑器/状态栏、LSP 客户端、libclang 补全、调试器控制器与 8 页签视图、测试浏览器、分析面板、Git 面板与对话框、Markdown 预览、终端、设置对话框、命令面板，以及 **`IdeServices` 的唯一实现（`MainWindow`）**。 | 全部 8 个库 + `Qt6::Widgets` | —（顶层） |
| **LightCppPlugins** | 8 个 `MODULE`（dll/so） | 9 文件 / 2947 行 | 随 IDE 分发的**内置插件实现**：`DevCpp`（仅 Windows）、`Msvc`（仅 Windows）、`Go`、`Rust`、`Python`、`Zig`、`QtCpp`、`WxWidgets` —— 全是 `ProjectBackend` 实现；外加 `lua/zh-cn.lua`（简体中文语言包）。 | `LightCppPlugin` + `Qt6::Core`（DevCpp/Msvc 另加 `LightCppProject`） | 运行时由 `lightcpp` 加载 |
| **apps/LightCppEncodingCli** | 可执行文件 `lightcpp-enc` | 2 文件 | 编码探测 / UTF-8 转换的命令行工具。 | `Qt6::Core` + Text + Core | — |

### 2.3 分层结论

| 层 | 模块 | 说明 |
| --- | --- | --- |
| **L0（Qt-free 叶子）** | `LightCppCore` | 零依赖。可在任何无 Qt 环境复用。 |
| **L1（Qt Core 叶子）** | `LightCppPlugin`、`LightCppSettings`、`LightCppTesting`、`LightCppWorkbench` | 彼此零依赖，只依赖 `Qt6::Core`（± Xml/Gui）。可独立单测。 |
| **L2** | `LightCppText` → Core | 编码域。 |
| **L3** | `LightCppProject` → Text → Core | 项目域。 |
| **L4** | `LightCppLua` → Plugin | 插件宿主。 |
| **L5（App）** | `LightCppApp` → 全部 | 唯一用 Widgets、唯一实现 `IdeServices` 的地方。 |
| **旁路（运行时）** | `LightCppPlugins/*` | dll，静态链接图里不出现。 |

**为什么 `IdeServices` 的实现必须在 App 层**：`IdeServices` 里有 `setActionText` /
`setMenuTitle` / `setPanelVisible` / `setStatusItemText` / `setLayoutSizes` 这类直接操作
`QAction` / `QMenu` / `QStatusBar` / `QSplitter` 的能力。`LightCppPlugin` 刻意"不创建任何
widget"，所以接口只能声明在 Plugin、实现放在 App。这是设计，不是失配。

---

## 3. `LightCppApp` 的两个特殊之处

1. **它手写了全部模块的 include 目录**，而不是依赖 `target_link_libraries` 的
   `PUBLIC` include 传播：

   ```cmake
   target_include_directories(lightcpp PRIVATE
       ${CMAKE_CURRENT_SOURCE_DIR}/Include
       ${CMAKE_SOURCE_DIR}/src/LightCppCore/Include
       ${CMAKE_SOURCE_DIR}/src/LightCppLua/Include
       ... （8 个模块全列）
   )
   ```

   后果：编译期 App 能包含任何一个模块的头，即使链接期没链它（会变成链接错误而不是
   编译错误）。目前 8 个库都链了，所以没有实际问题，但这层"编译期可见性"比
   "链接期依赖"更宽 —— 新增模块时容易漏掉 `target_link_libraries` 那一行。

2. **它有一份独立的源文件清单 `LIGHTCPP_APP_SOURCES`**（约 90 项，头文件也列进去，为
   AUTOMOC）。`tests/LightCppAppTests/CMakeLists.txt` 反过来**从 App 的源文件里挑出
   非 widget 的那些直接编译进测试目标**（`CodeFormatter.cpp`、`GitClient.cpp`、
   `DebuggerController.cpp`、`LanguageServerClient.cpp` …），而不是链接 `lightcpp`。
   所以：**App 层的一个 `.cpp` 能不能被单测，取决于它是否 Qt6::Core-only**。想给某个
   App 逻辑加测试，先看它有没有被 widget 依赖。

---

## 4. 顶层目录逐个说明

| 目录 | 属于哪一套 | 内容 | 能不能动 |
| --- | --- | --- | --- |
| `src/` | IDE | 10 个模块，见第 2 节 | ✔（按 `ownership.md` 的分区） |
| `apps/` | IDE | 只有 `LightCppEncodingCli`（`lightcpp-enc`） | ✔ |
| `tests/` | IDE + 内核 | 9 个 GTest 目录（`LightCppCoreTests` / `TextTests` / `ProjectTests` / `TestingTests` / `WorkbenchTests` / `SettingsTests` / `PluginTests` / `LuaTests` / `AppTests`）+ `tests/test_pm.py`（内核的 Python 单测） | ✔ |
| `core/` | **内核** | 见第 5 节 | ✔（但和 IDE 完全独立） |
| `plugins/` | **内核** | **47 个目录，每个只有 `plugin.json`** —— 这是**清单树**，不是实现树。IDE 的插件实现在 `src/LightCppPlugins/`。历史上 `src/LightCppPlugins/CMakeLists.txt` 曾是 `plugins/CMakeLists.txt`，混在清单里，导致 `lightcpp-pm validate` 把每个实现目录报成"missing plugin.json"。 | ✔（只放清单） |
| `plugins-native/` | **内核** | 原生插件**实现树**：`BuildSystemCore` / `CppBasePlugin` / `ClangCorePlugin` / `GdbPlugin` / `TestCorePlugin`、各语言层插件、`CMake`/`Meson`/`Make`/`Ninja` 与只注册贡献点的 `RegistrationPlugins`。放在 `core/` 之外，`core/` 只保留内核。 | ✔（`OUTPUT` 与 plugin id 保持不变） |
| `catalog/` | **内核** | `features.json`（189 条功能条目 / 功能集）+ `invariants.json`（规划不变量，如 `devcpp-requires-make`、`cmake-pulls-ninja`）。`lightcpp-pm validate --strict` 会强制它们。 | ✔ |
| `schemas/` | **内核** | `plugin.schema.json`：`plugins/<id>/plugin.json` 的 JSON Schema（结构层）；语义校验（依赖存在性、环、功能覆盖、不变量）在 `tools/lightcpp_pm.py`。 | ✔ |
| `tools/` | **内核** | `lightcpp_pm.py` —— 内核 CLI 的 **Python 参考实现**（`validate` / `docs` / `resolve` / `host`）。它与 C++ 的 `lightcpp-pm` **输出必须逐字节一致**，由 `scripts/cli_parity.sh` 对拍，CI 在 POSIX 上跑。 | ✔（改一处必须改两处） |
| `delivery/` | 文档 | 按日期归档的审查报告 / 变更说明：`2026-11-03/`（含 `patches/`）、`2026-11-04/`。 | 归档，一般不动 |
| `bugs/` | 文档 | 按日期归档的功能检查 / 审查结论 markdown（中文）。 | 归档，一般不动 |
| `cmake/` | 构建 | 只有 `CPM.cmake`（依赖管理）。 | 谨慎 |
| `scripts/` | 构建 | `build_all.sh` / `cli_parity.sh` / `package.sh` | 谨慎 |
| `third_party/` | 第三方 | `googletest-1.14.0`（**已提交**，离线可用）、`lua-5.4.7` + `LuaBridge3-3.0-rc12`（**未提交**，由 `_fetch_deps.cmake` 拉取，被 `.gitignore` 忽略） | ✘ **不要动** |
| `docs/` | 文档 | 见第 7 节 | ✔ |
| `build/` | 产物 | 本地构建树，已 gitignore | ✘ |

---

## 5. `core/` —— 与 Qt IDE 无关的第二套内核

### 5.1 它是什么

`core/` 是 `lightcpp.1.md`（一份规划文档）的**机器可读形式**：清单解析、依赖解析、
安装顺序、校验器、文档生成、原生插件宿主。Qt-free。

| 项 | 值 |
| --- | --- |
| 构建入口 | `cmake -S core -B core/build`（独立）或由顶层 `CMakeLists.txt` 的 `add_subdirectory(core)`（`LIGHTCPP_BUILD_KERNEL` 默认 **ON**） |
| C++ 标准 | **C++17**（顶层是 C++20） |
| 自己的 `project()` | 有 —— `project(LightCpp VERSION 0.2.0 ...)`，与顶层同名 |
| 警告 target | 自己的 `lightcpp_warnings`（比顶层严得多：`-Wshadow -Wconversion -Wsign-conversion -Wnon-virtual-dtor -Wold-style-cast -Wcast-align -Wunused -Woverloaded-virtual -Wdouble-promotion -Wformat=2 -Wimplicit-fallthrough`；`LIGHTC_WERROR` 默认 **OFF**，顶层是 `-Werror` 硬开） |
| 目标 | `lightcpp_core`（STATIC：json / version / fs / text / manifest / validator / resolver / docgen）、`lightcpp_host`（STATIC，dlopen/LoadLibrary）、`lightcpp-pm`（CLI 可执行文件）、`plugins-native/*`（原生插件库，目录在 `core/` 之外）、`core/tests` |
| 选项 | `LIGHTC_BUILD_TESTS` / `LIGHTC_BUILD_PLUGINS` / `LIGHTC_WERROR` / `LIGHTC_WITH_SANITIZERS` |

### 5.2 它和 IDE 的插件系统**没有任何代码共用**——这是最容易搞错的地方

| | IDE 侧 | 内核侧 |
| --- | --- | --- |
| 插件接口 | `LightCpp::Plugin::Plugin`（C++ 抽象类）+ `Q_DECLARE_INTERFACE(..., "org.lightcpp.Plugin/1.0")` | **C ABI**：`LIGHTC_ABI_EXPORT const LightCppPluginInfo* lightcpp_plugin_entry(void)`，`LIGHTC_API_VERSION 1` |
| 能力面 | `IdeServices`（69 个虚函数，白名单） | `LightCppApi` 结构体里的 **2 个函数指针**：`registerContribution` + `log` |
| 加载方式 | `QPluginLoader`（dll）+ 沙箱 Lua 宿主 | `dlopen` / `LoadLibrary` + 清单驱动 |
| 清单 | 无（插件自己 `metadata.json` 只带 name/version/publisher/description） | `plugins/<id>/plugin.json`（完整 schema） |
| 依赖 | 无 | 拓扑排序 + 版本约束 + 互斥组 |
| 目录 | `src/LightCppPlugins/`、`src/LightCppPlugins/lua/` | `plugins/`（清单）+ `plugins-native/`（实现） |

`core/include/lightcpp/plugin_api.h` 里的注释说得很直白：*"用 C 函数而不是 C++ 类，是为了让
插件作者不必和宿主用同一编译器版本（std::string 的 ABI 在跨编译器时不可靠）。"*

**所以：`docs/PLUGIN-AUTHORING.md` 讲的是内核的清单，不是 IDE 的 `ide.*` API。**
IDE 的 Lua 插件 API 见 [plugin-api.md](plugin-api.md)。

### 5.3 CI 覆盖矩阵

| Workflow | 触发 | 构建什么 |
| --- | --- | --- |
| `build.yml` | 所有 push / PR | **只构建 `core/`**（`cmake -S core -B core/build`，4 个平台 × 编译器矩阵，带 ASan+UBSan），跑 `ctest`、`lightcpp-pm validate --strict`、`docs --check`、C++/Python 对拍。**完全不碰 Qt IDE。** 之后有个 `package` job 跑 `scripts/package.sh`。 |
| `validate.yml` | 所有 push / PR | Python 参考实现：`tools/lightcpp_pm.py validate --strict` / `docs --check` + `python -m unittest discover -s tests` |
| `ci.yml` | push / PR **目标分支 = `master`** | Windows MSYS2 UCRT64 全量构建 + ctest + 内核清单严格校验。MSVC 2022/2026 / Linux / macOS 四个 job 只在手动 `workflow_dispatch` + `full_validation` 时跑 |
| `pr-ide.yml`（新增，未提交） | 所有 PR + `feat/**` push | Linux / Qt 6.8.3 / `native` preset 全量构建 + `ctest --preset native` |

**要点：`build.yml` 绿灯不代表 IDE 能编译。** 反过来，IDE 侧的 PR 门禁只在 `ci.yml`
（master）和 `pr-ide.yml`（新增）里。

---

## 6. 数据流：一次插件能力调用走过的路

以 `ide.ui.setMenuTitle("menuFile", "文件")` 为例：

```
zh-cn.lua
  └─ ide.ui.setMenuTitle(...)                       Lua 脚本
       └─ LuaBridge3 命名空间成员（点号调用）
            └─ LuaPluginHost.cpp  registerIdeApi() 里的 lambda，捕获 LuaPlugin::Impl*
                 └─ UiApi::setMenuTitle(std::string, std::string)
                      ├─ QString::fromStdString(...)        UTF-8 → QString 边界
                      ├─ uiUndo->noteMenuTitle(id, services->menuTitle(id))   ← 先记撤销日志
                      └─ services->setMenuTitle(id, title)  IdeServices* 虚调用
                           └─ MainWindow::setMenuTitle()    App 层
                                └─ findChildren<QMenu*>() → menu->setTitle()
```

`ide.settings.*` / `ide.ui.actionIds()` / `ide.ui.syntaxColors()` / `ide.layout.*` /
`ide.status.itemIds()` 这类**需要返回 table 或做 JSON↔Lua 转换**的函数不走 lambda，
而是注册成 `lua_CFunction`，通过 `LUA_REGISTRYINDEX` 里的固定键
`"lightcpp.lua.impl"` 找回 `LuaPlugin::Impl*`（因为 `addCFunction` 不能带 upvalue）。
原因见 [adding-a-capability.md](adding-a-capability.md) 第 4 节。

---

## 7. `docs/` 现有内容

| 文件 | 内容 | 状态 |
| --- | --- | --- |
| `ARCHITECTURE.md` | **内核（清单层）**的分层与硬性规则、核心层/语言层/构建系统层/调试器层/工具层、扩展包、校验规则 ID | 手写，与代码一致 |
| `FEATURES.md` | 189 条功能条目 → 归属插件 | **生成产物**（`python tools/lightcpp_pm.py docs`），**不要手改** |
| `PLUGINS.md` | 47 个组件清单 | **生成产物**，**不要手改** |
| `IMPLEMENTATION-STATUS.md` | `lightcpp.1.md` 188 项的 实现/骨架/声明 逐项表 + 代码证据 | 手写，**已发现与代码不符之处**（第 8 节问题 5） |
| `PLAN-TRACEABILITY.md` | 规划章节 → 插件/功能集 的归属映射 | 手写 |
| `PLUGIN-AUTHORING.md` | **内核**插件清单（`plugins/*/plugin.json`）的写法、字段、版本约束、校验规则 | 手写，与代码一致 |
| `README-PLUGIN-ECOSYSTEM.md` | 内核生态的概览 | 手写 |
| `architecture.md`（本文） | **IDE 侧**模块地图与依赖方向 | 新增 |
| `ownership.md` | 路径 → 功能 → 改动含义；跨模块改动热点 | 新增 |
| `plugin-api.md` | `IdeServices` 全虚函数 + Lua `ide.*` 全函数表 + 撤销机制 + 沙箱限制 | 新增 |
| `adding-a-capability.md` | 新增一项插件能力的操作指南（以 `ide.settings` 为范本） | 新增 |

---

## 8. 读代码时发现的架构问题

> **问题 1 与问题 6 已修复**（提交 `58cdc3f` 及文档复核）。保留原文以便理解
> 为什么 `.gitignore` 里有那行 negation、以及 `LuaPluginHost.hpp` 的清单为什么按
> 命名空间分组。

### 问题 1（严重，**已修复**）：`src/LightCppTesting/Include/` 被 `.gitignore` 整目录吞掉

`.gitignore` 第 12 行的 `Testing/` 是**没有前导斜杠锚定**的模式，会匹配**任意层级**下名为
`Testing` 的目录。于是 `src/LightCppTesting/Include/LightCpp/Testing/` 整个被忽略：

```
$ git check-ignore -v src/LightCppTesting/Include/LightCpp/Testing/TestModel.hpp
.gitignore:12:Testing/	src/LightCppTesting/Include/LightCpp/Testing/TestModel.hpp
```

后果：`LightCppTesting` 模块的**全部公开头**（`TestModel.hpp` / `TestRunner.hpp` /
`CoverageReport.hpp`）永远进不了提交。第 13 行已经有锚定版本 `/Testing/`，第 12 行是多余的。
**注意：这跟"目录不存在"是两个问题** —— 撰写本文时这些头文件在**工作区里已经存在**
（并行智能体正在重建），但它们对 git 不可见，所以任何全新 checkout 上这个模块仍然
编译不过。这条不修，Testing 模块的重建等于白做。

`git ls-tree -r HEAD --name-only | grep -c "src/LightCppTesting/Include/"` → **0**
（其余 8 个模块的 `Include/` 分别有 7 / 3 / 10 / 19 / 4 / 5 / 2 / 44 个被跟踪文件。）

**已修复**（`58cdc3f`）：`.gitignore` 加了 `!src/LightCppTesting/Include/LightCpp/Testing/`
—— 注意必须 re-include **目录本身**，git 无法 re-include 一个被父目录排除掉的文件。
现在三个头文件都已跟踪，`git ls-tree` 可见。

### 问题 2（中等）：两个不相关的库共用 CMake 别名 `LightCpp::Core`

- `src/LightCppCore/CMakeLists.txt`：`add_library(LightCpp::Core ALIAS LightCppCore)`
  —— Qt-free 的括号匹配 / 折叠 / UTF-8 工具库。
- `core/CMakeLists.txt`：`add_library(LightCpp::Core ALIAS lightcpp_core)`
  —— 内核的 json / manifest / validator / resolver。

两个 `add_subdirectory` 都在顶层 `CMakeLists.txt` 里（`src/LightCppCore` 在第 133 行，
`core` 在第 156 行，`LIGHTCPP_BUILD_KERNEL` 默认 ON）。

**实测结论：目前不报错。** 原因是 `core/CMakeLists.txt` 自己调了 `project()`，CMake 3.28
在有 `project()` 边界的子目录里允许重复的 ALIAS 名。我用一个最小工程验证过：
子目录**有** `project()` → 配置成功；子目录**没有** `project()` → 报
`add_library cannot create ALIAS target "LightCpp::Core" because another target with the same name already exists.`

所以这是一个**隐性依赖**：谁把 `core/CMakeLists.txt` 里的 `project()` 去掉（或把
`core/` 拆成不含 `project()` 的子目录），顶层配置就会立刻失败。语义上也很危险 ——
一个名字指两个完全不同的库。建议把内核那个别名改成 `LightCpp::Kernel` 之类。

### 问题 3（中等）：`MainWindow.cpp` 是巨型文件

`src/LightCppApp/Source/MainWindow.cpp` **12982 行**（`MainWindow.hpp` 1515 行）。
它同时是：窗口布局、菜单/工具栏构建、编辑器标签管理、会话恢复、LSP 客户端胶水、
调试器胶水、Git 面板、项目构建/运行、设置应用、**以及 `IdeServices` 全部 69 个虚函数的
唯一实现**。所有插件能力的实现都堆在这里，所以"新增一项插件能力"必然要动这个文件
（见 `ownership.md` 的热点一节）。

这不是"该重构了"的意思 —— 它是**事实描述**，新人需要知道"改插件能力 = 改一个 1.2 万行的
文件"，并且需要知道同类能力的实现位置（`MainWindow.cpp` 里 `// --- LightCpp::Plugin::IdeServices`
相关的实现集中在 2100–3100 行区间，状态栏 / 布局在 2890–3100）。

### 问题 4（轻微）：`LightCppWorkbench` 的 `CMakeLists.txt` 重复声明 `Qt6::Core`

```cmake
target_link_libraries(LightCppWorkbench
    PUBLIC Qt6::Core
    # QMetaObject::invokeMethod is used to hand reader-thread work to the
    # Qt thread; no moc is generated for this library.
    PUBLIC Qt6::Core          # ← 重复
    PRIVATE Qt6::Xml
    PRIVATE LightCppWarnings
)
```

无害（CMake 去重），但注释解释的是"为什么需要 QtCore"，读起来像是漏删了一行。

### 问题 5（轻微）：`docs/IMPLEMENTATION-STATUS.md` 与代码不符

第 43 行：

> `lang.cpp.highlight` C/C++ 语法高亮 | 实现 | `src/LightCppApp/Source/CppSyntaxHighlighter.cpp`：关键字 / 类型 / 字符串 / 注释 / 预处理 / 数字 / 函数名**七类**格式

实际 `CppSyntaxHighlighter.cpp` 的 `defaultColors()` 有 **8 个角色**：
`keyword` / `type` / `string` / `comment` / `preprocessor` / `number` / `function` / **`todo`**。
`colorRoles()` 返回这 8 个，而 `IdeServices::syntaxColors()` 的契约正是"角色就是
`CppSyntaxHighlighter::colorRoles()` 列出的那些"。所以文档少算了一个。

### 问题 6（信息，**已修复**）：`LuaPluginHost.hpp` 顶部的 `ide.*` 清单注释不完整

`src/LightCppLua/Include/LightCpp/Lua/LuaPluginHost.hpp` 顶部列了一份
`ide.*` API 清单（"那是 Lua 插件作者唯一的 API 文档"），但它**只列到
`ide.snippets.register`**，漏了 `ide.settings.*`（5 个）、`ide.status.*`（12 个）、
`ide.layout.*`（5 个）。实际注册以 `LuaPluginHost.cpp` 的 `registerIdeApi()` 为准。
`CONTRIBUTING.md` §7 也记了这条。

**已修复**：清单现在按 9 个命名空间分组，覆盖全部 68 个函数，每行带签名和一句语义；
末尾还写明了两个例外（编辑器文本不记撤销日志、输出频道里已写的文本在频道关闭后仍留存）。

### 问题 7（信息）：`lightcpp` 目标同时是"可执行文件"和"插件 dll 的构建触发器"

`src/LightCppPlugins/CMakeLists.txt` 里每个插件都 `add_dependencies(lightcpp ${target})`
并挂了 `POST_BUILD` 拷贝到 `dist/plugins/`。也就是说 **IDE 的可执行文件构建成功依赖
8 个插件 dll 全部构建成功**（Windows 上只有 6 个，因为 DevCpp/Msvc 是 `if(WIN32)`）。
反过来说，插件 dll 不会被 `lightcpp` 链接 —— 它只是被依赖。这是有意的（插件要在
运行时被 `QPluginLoader` 加载），但"构建 `lightcpp` 会顺带构建所有插件"这件事在
`CMakeLists.txt` 里看不出来。

---

## 9. 如何自行复核本文档

```sh
# 1. 每个模块的 CMake 依赖
for f in src/*/CMakeLists.txt; do echo "=== $f"; cat "$f"; done

# 2. 每个模块实际 include 了哪些别的模块（按模块名聚合）
for m in src/*/; do
  echo "=== $(basename $m)"
  grep -rho '#include "LightCpp/[A-Za-z]*/' "$m" | sed 's|.*LightCpp/||;s|/||' | sort | uniq -c | sort -rn
done

# 3. 有没有循环 / 反向依赖（把上面两张表交叉比对；本仓库结果是无）

# 4. IdeServices 的虚函数总数 / 纯虚数
grep -cE '^\s*(\[\[nodiscard\]\]\s*)?virtual ' src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp
grep -cE 'virtual .*= 0;'                              src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp

# 5. Lua 侧实际注册了哪些函数（这是唯一权威来源）
grep -o '\.addFunction("[a-zA-Z]*"' src/LightCppLua/Source/LuaPluginHost.cpp
grep -o 'beginNamespace("[a-z]*")'   src/LightCppLua/Source/LuaPluginHost.cpp

# 6. Testing 头文件是否被 git 跟踪
git ls-tree -r HEAD --name-only | grep -c "src/LightCppTesting/Include/"
git check-ignore -v src/LightCppTesting/Include/LightCpp/Testing/TestModel.hpp
```

**关于数字的时效性**：这个仓库最近每个提交都在扩插件能力面，`Plugin.hpp` /
`LuaPluginHost.cpp` / `MainWindow.cpp` 在撰写本文期间（2026-12-06）**正在被并行修改**
（`git status` 显示这 5 个文件是 modified）。所以本文档里所有"当前有 N 个…"的数字都
是**快照**，`plugin-api.md` 开头标了快照时间。请用上面的命令重新生成，别信文档里的数字。
