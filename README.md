# LightCpp · 内核分支（kernel）

本分支只保留 **插件生态内核**：C++17 的插件清单模型、校验器、依赖解析器、文档生成、插件宿主（dlopen / LoadLibrary）和 `lightcpp-pm` 命令行。

原仓库 `master` 是一个仓库装了三件东西，现已按目录边界拆成三个分支：

| 分支 | 内容 | 构建产物 |
|------|------|----------|
| `kernel`（本分支） | `core/`（除 `core/plugins/`）、`docs/`、`scripts/`、C++ CI | `lightcpp_core`、`lightcpp_host`、`lightcpp-pm` |
| `app` | Qt6 Widgets IDE 本体：`src/`（含 `LightCppPlugins`）、`apps/`、`tests/`、`third_party/`、构建预设 | `lightcpp` 可执行文件 |
| `plugins` | `plugins/`（58 个清单包）、`core/plugins/`（内置 C++ 插件）、`catalog/`、`schemas/`、`tools/lightcpp_pm.py`、清单校验 CI | 插件动态库 + 清单 |

三个分支都基于 `master` 的同一个提交 `d12bb56`，只是各自删掉了不属于自己的目录，因此可以单独检出一个分支工作，也可以在本地把三者叠加回完整工作区。

## 目录

```
core/include/lightcpp/   # 公共头：manifest / validator / resolver / host / json / fs / text / docgen
core/src/                # 实现与 cli_main.cpp
core/tests/              # 无第三方框架的测试（有插件树时自动追加插件用例）
core/cmake/              # lightcpp_add_plugin() 辅助函数（供 plugins 分支使用）
docs/                    # 架构、功能清单、插件开发指南、规划追溯
scripts/package.sh       # 交付包打包脚本（缺插件树时自动跳过清单校验）
```

## 构建

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

构建产物在 `build/bin/`：`lightcpp-pm` 与 `liblightcpp_core.a` / `liblightcpp_host.a`。

命令行用法（`--root` 指向一个含 `plugins/` 与 `catalog/` 的仓库根，这两个目录在 `plugins` 分支）：

```bash
./build/bin/lightcpp-pm list     --root .
./build/bin/lightcpp-pm validate --strict --root .
./build/bin/lightcpp-pm resolve  cmake --root .
./build/bin/lightcpp-pm docs     --check --root .
```

## 与插件分支的关系

`core/tests/CMakeLists.txt` 会检测 `core/plugins/CMakeLists.txt` 与仓库根 `plugins/CMakeLists.txt`：

- 两者都在 → 启用插件纯函数测试、`cli_validate` / `cli_docs_check` / `cli_resolve` / `cli_host` 端到端用例（与 `master` 行为一致）。
- 缺失 → 只跑内核自身用例（`test_json` / `test_validator` / 仓库级校验用例自动跳过），并打印 `未发现插件树，仅运行内核单元测试`。本分支单独构建时是 **33 个用例**。

想把完整插件树叠加回来（本地验证 `master` 的原始行为）：

```bash
git worktree add ../LightCpp-plugins plugins
cp -r ../LightCpp-plugins/plugins ./plugins
cp -r ../LightCpp-plugins/core/plugins ./core/plugins
cp -r ../LightCpp-plugins/catalog ./catalog
cp -r ../LightCpp-plugins/schemas ./schemas
cmake -S . -B build && cmake --build build -j && ctest --test-dir build
```

`master` 上的一切保持不变；本分支对内核的改动只有：插件相关用例「有则启用、无则跳过」，安装规则不再假设插件清单存在，打包脚本容忍缺失的插件目录。
