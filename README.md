# LightCpp · 内核分支（kernel）

本分支只保留 **插件生态内核**：C++17 的插件清单模型、校验器、依赖解析器、文档生成、插件宿主（dlopen / LoadLibrary）和 `lightcpp-pm` 命令行。

原仓库 `master` 是一个仓库装了三件东西，现已按目录边界拆成三个分支：

| 分支 | 内容 | 构建产物 |
|------|------|----------|
| `kernel`（本分支） | `core/`（除 `core/plugins/`）、`catalog/`、`schemas/`、`tools/`、`docs/` | `lightcpp_core`、`lightcpp_host`、`lightcpp-pm` |
| `app` | Qt6 Widgets IDE 本体：`src/`、`apps/`、`tests/`、`third_party/`、构建预设 | `lightcpp` 可执行文件 |
| `plugins` | `plugins/`（58 个清单包）、`core/plugins/`（内置 C++ 插件）、`src/LightCppPlugins/`（Qt 插件实现） | 插件动态库 + 清单 |

三个分支都基于 `master` 的同一个提交 `d12bb56`，只是各自删掉了不属于自己的目录，因此可以单独检出一个分支工作，也可以在本地把三者叠加回完整工作区。

## 目录

```
core/include/lightcpp/   # 公共头：manifest / validator / resolver / host / json / fs / text / docgen
core/src/                # 实现与 cli_main.cpp
core/tests/              # 无第三方框架的测试（有插件树时自动追加插件用例）
core/cmake/              # lightcpp_add_plugin() 辅助函数（供 plugins 分支使用）
catalog/                 # 功能目录 features.json / invariants.json（校验与文档生成的数据源）
schemas/                 # plugin.schema.json
tools/lightcpp_pm.py     # 旧的 Python 侧工具与文档生成器
docs/                    # 架构、功能清单、插件开发指南、规划追溯
```

## 构建

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

构建产物在 `build/bin/`：`lightcpp-pm` 与 `liblightcpp_core.a` / `liblightcpp_host.a`。

命令行用法（`--root` 指向一个含 `plugins/` 与 `catalog/` 的仓库根）：

```bash
./build/bin/lightcpp-pm list     --root .
./build/bin/lightcpp-pm validate --strict --root .
./build/bin/lightcpp-pm resolve  cmake --root .
./build/bin/lightcpp-pm docs     --check --root .
```

## 与插件分支的关系

`core/tests/CMakeLists.txt` 会检测 `core/plugins/CMakeLists.txt` 与仓库根 `plugins/CMakeLists.txt`：

- 两者都在 → 启用插件纯函数测试、`cli_validate` / `cli_docs_check` / `cli_resolve` / `cli_host` 端到端用例（与 `master` 行为一致）。
- 缺失 → 只跑内核自身用例（`test_json` / `test_validator` / 仓库级校验用例自动跳过），并打印 `未发现插件树，仅运行内核单元测试`。

想在本分支跑完整测试，把 `plugins` 分支检出到旁边再叠加即可：

```bash
git worktree add ../LightCpp-plugins plugins
cp -r ../LightCpp-plugins/plugins ./plugins
cp -r ../LightCpp-plugins/core/plugins ./core/plugins
cmake -S . -B build && cmake --build build -j && ctest --test-dir build
```

`master` 上的一切保持不变；本分支对内核的唯一改动是把插件相关用例改成「有则启用、无则跳过」，以及安装规则不再假设插件清单一定存在。
