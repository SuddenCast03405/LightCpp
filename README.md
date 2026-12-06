# LightCpp · 插件分支（plugins）

本分支只保留 **插件**：`plugins/` 下 66 个插件清单包（含扩展包 pack）、`core/plugins/` 里 39 个内置 C++ 插件实现、功能目录与清单规范，以及清单校验工具与 CI。

原仓库 `master` 一个仓库装了三件东西，现按目录边界拆成三个同级分支：

| 分支 | 内容 | 构建产物 |
|------|------|----------|
| `kernel` | C++17 插件生态内核：清单模型、校验器、解析器、宿主、`lightcpp-pm` | `liblightcpp_core.a`、`liblightcpp_host.a`、`lightcpp-pm` |
| `app` | Qt6 Widgets IDE 本体：`src/`、`apps/`、`tests/`、`third_party/`、App CI | `lightcpp` 可执行文件 |
| `plugins`（本分支） | `plugins/` 清单包、`core/plugins/` 内置插件、`catalog/`、`schemas/`、`tools/`、`docs/` | 插件 `.so` / `.dll` + 清单 |

三个分支都基于 `master` 的同一个提交 `d12bb56`。

## 目录

```
plugins/<id>/plugin.json   # 66 个清单包：贡献点、依赖、能力集、语言/项目格式声明
plugins/CMakeLists.txt     # 清单目录的构建说明（清单本身不需要编译）
core/plugins/              # 39 个内置 C++ 插件（MODULE 动态库，宿主用 dlopen/LoadLibrary 加载）
core/plugins/plugin_helpers.h
catalog/                   # features.json / invariants.json：功能目录与硬性规则
schemas/plugin.schema.json # 清单 JSON Schema（plugin.json 的 $schema 指向它）
tools/lightcpp_pm.py       # Python 参考实现：validate / docs / resolve
tests/test_pm.py           # Python 实现的一致性测试
docs/                      # 架构、功能清单、插件开发指南、规划追溯
```

## 构建插件动态库

插件实现链接内核提供的 `LightCpp::Core`，所以需要先有内核分支的检出：

```bash
# 1. 取内核（同级目录，脚本会自动找到）
git worktree add ../LightCpp-kernel kernel

# 2. 构建本分支的 39 个内置插件
cmake -S . -B build -DLIGHTC_KERNEL_DIR=../LightCpp-kernel
cmake --build build -j
ls build/bin/plugins     # libcpp_base.so libcmake.so libninja.so libgdb.so …
```

`-DLIGHTC_KERNEL_DIR` 可省略，此时按 `../LightCpp-kernel`、`../kernel`、`../LightCpp` 依次探测。

## 校验清单

```bash
python3 tools/lightcpp_pm.py validate --strict   # 66 个组件 / 90 个功能集 / 547 条功能，0 错误
python3 tools/lightcpp_pm.py docs --check        # docs/PLUGINS.md、FEATURES.md 与清单一致
python3 -m unittest discover -s tests            # 43 个用例

# 或用 C++ 实现做同一件事（需先构建内核）
../LightCpp-kernel/build/bin/lightcpp-pm validate --strict --root .
../LightCpp-kernel/build/bin/lightcpp-pm host     --root . --lib-dir ./build/bin/plugins
```

## 相对 master 的清理

`master` 的 `plugins/` 目录里混着 10 个旧布局遗留的插件实现副本（`DevCppPlugin`、`GoPlugin`、`MsvcPlugin`、`PythonPlugin`、`QtCppPlugin`、`RustPlugin`、`Support`、`WxWidgetsPlugin`、`ZigPlugin`、`lua`），它们的现行版本是 `app` 分支的 `src/LightCppPlugins/<同名>`，构建系统不引用这些副本，但 `lightcpp-pm validate --strict` 会把它们当成“缺少 plugin.json”的组件，**master 上因此有 10 个固定错误**。本分支删掉这些副本后校验归零，`plugins/` 回到“只放清单”的约定。

App 侧只有两处 `include_directories` 指向了 `plugins/Support`，已改为同名的 `src/LightCppPlugins/Support`（头文件逐个比对完全一致）。

本分支新增的 Rust / Go / Python / Zig / Java 内置实现放在 `core/plugins/{RustPlugin,GoPlugin,PythonPlugin,ZigPlugin,JavaPlugin}`，清单放在 `plugins/{rust,go,python,zig,java}`，与旧布局副本无关。
