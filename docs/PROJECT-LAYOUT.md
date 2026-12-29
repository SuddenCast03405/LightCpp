# 项目目录规范

本仓库采用标准的 C++/CMake 多模块布局，插件实现与 IDE 本体、插件系统彼此分离。
本文件是目录归属的唯一说明；新增代码或文档时按此放置。

## 1. 顶层目录

| 路径 | 职责 | 备注 |
| --- | --- | --- |
| `CMakeLists.txt` | 顶层构建入口 | 选项：`LIGHTCPP_BUILD_PLUGINS` / `LIGHTCPP_BUILD_KERNEL` / `BUILD_TESTING` |
| `CMakePresets.json` | 构建预设 | `msys2-ucrt64` / `msys2-ucrt64-coverage` / `ci` / `native` / `msvc2022` / `msvc2026` |
| `cmake/` | CMake 辅助脚本 | `CPM.cmake`、`LightCppSdk.cmake`、`LightCppConfig.cmake`、`_fetch_deps.cmake` |
| `src/` | **IDE 本体**（含插件系统） | 每个模块一个子目录，公共头在 `<Module>/Include/LightCpp/...` |
| `plugins/` | **所有插件实现**（独立 CMake 工程） | `ide/` = IDE 插件，`kernel/` = 内核原生插件 |
| `core/` | 插件生态内核（独立 CMake 工程，C++17，无 Qt） | 清单加载/校验/解析、宿主、`lightcpp-pm` |
| `apps/` | 独立命令行工具 | `LightCppEncodingCli` → `lightcpp-enc` |
| `manifests/` | 插件清单（SSOT） | 每个组件一个 `<id>/plugin.json`，**只放清单** |
| `catalog/` | 功能目录与不变量 | `features.json`、`invariants.json` |
| `schemas/` | JSON Schema | `plugin.schema.json` |
| `tools/` | 脚本工具 | `lightcpp_pm.py`（CLI 的 Python 参考实现） |
| `scripts/` | 构建/打包/对拍脚本 | `build_all.sh`、`package.sh`、`cli_parity.sh`、`build_msys2.ps1` |
| `tests/` | 测试 | IDE 各模块 GTest 套件 + Python `test_pm.py` |
| `docs/` | 文档 | 架构、追溯、开发指南、生成文档 |
| `third_party/` | 第三方源码 | GoogleTest 随仓库提交；Lua/LuaBridge 由 `cmake/_fetch_deps.cmake` 拉取 |
| `.github/workflows/` | CI | `ci.yml`（Windows MSYS2 IDE+kernel）、`pr-ide.yml`（Linux Qt 6 IDE+ctest）、`build.yml`（kernel 跨平台独立构建）、`validate.yml`（Python 校验）、`plugins.yml`（插件独立构建）、`msvc-artifacts.yml`（MSVC 2022 Release 打包） |

## 2. 插件系统 vs 插件

| 类别 | 位置 |
| --- | --- |
| IDE 插件系统（接口、注册表、加载器、Lua 沙箱） | `src/LightCppPlugin/`、`src/LightCppLua/` |
| 内核插件系统（C ABI、宿主、清单校验） | `core/include/lightcpp/`、`core/src/` |
| IDE 插件实现（C++ 动态库 / Lua 语言包） | `plugins/ide/<Name>Plugin/`、`plugins/ide/lua/` |
| 内核原生插件实现（MODULE 动态库） | `plugins/kernel/<Name>Plugin/` |
| 插件清单（仅元数据） | `manifests/<id>/plugin.json` |

清单目录与实现目录分开是有意为之：`lightcpp-pm validate` 要求清单树里每个子目录都带
`plugin.json`，实现代码放在 `plugins/` 后这条不变量才不需要特例。

## 3. 三种构建方式

| 目标 | 命令 | 产物 |
| --- | --- | --- |
| 全部（IDE + 内核 + 插件） | `cmake -S . -B build/native ... && cmake --build build/native` | `dist/lightcpp`、`dist/plugins/*`、`bin/lightcpp-pm`、`bin/plugins/*` |
| 只要 IDE（不含任何插件目标） | `cmake -S . -B build/ide -DLIGHTCPP_BUILD_PLUGINS=OFF ...` | `dist/lightcpp`、`bin/lightcpp-pm` |
| 只要插件（独立编译） | `cmake --install build/native --prefix <sdk>` 后 `cmake -S plugins -B build/plugins -DCMAKE_PREFIX_PATH="<Qt>;<sdk>"` | `build/plugins/plugins/*`、`build/plugins/bin/plugins/*` |

IDE 与插件之间只有运行时的动态加载关系（`QPluginLoader` / `dlopen`），不存在静态链接。
独立编译插件时链接的是安装出来的 IDE SDK（`LightCpp::Plugin`、`LightCpp::Project` 等），
不会重新编译 IDE 源码。

## 4. 文档

- 面向使用者/贡献者的长期文档放 `docs/` 顶层，内核与规划文档用 `UPPER-CASE.md`，IDE 侧专题指南用 `lower-kebab-case.md`（如 `ide-architecture.md`、`plugin-api.md`、`ownership.md`、`adding-a-capability.md`）。
- 仓库不再保留按日期归档的审查/交付副本；历史决定从 git 历史追溯。
- `docs/PLUGINS.md` 与 `docs/FEATURES.md` 由 `lightcpp-pm docs` 生成，禁止手改。
