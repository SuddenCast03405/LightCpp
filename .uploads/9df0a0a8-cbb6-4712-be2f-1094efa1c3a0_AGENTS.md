# AGENTS.md — LightCpp 协作规则（面向所有 AI Agent 与协作者）

本文件是仓库外本地维护的协作规则，适用于 Trae Agent、WorkBuddy、Claude Code、Codex、OpenHands、Cursor 等
所有 AI Agent 以及人类协作者。**开始任何修改前先读本文件**，再按任务类型读：

- 目录归位：`docs/PROJECT-LAYOUT.md`
- IDE 侧架构：`docs/ide-architecture.md`
- 内核（清单层）架构：`docs/ARCHITECTURE.md`
- “改这里会影响哪里”：`docs/ownership.md`
- 构建/风格/插件能力面：`CONTRIBUTING.md`
- 角色提示词模板：同级目录的 `AGENT-PROMPTS.md`（仓库外维护，不纳入版本控制）

---

## 0. 30 秒速览

- 仓库有**两套互不共用一行代码的系统**，动手前先确认改哪一套：
  - **IDE**：`src/`、`apps/`、`tests/` —— Qt 6 Widgets + C++20，顶层 `CMakeLists.txt` 构建。
  - **内核**：`core/`、`plugins/`、`manifests/`、`catalog/`、`schemas/`、`tools/` —— C++17 / Qt-free
    插件生态契约层 + `tools/lightcpp_pm.py` Python 参考实现，可独立构建。
- 唯一 trunk 是 **`master`**。`main` 是只有 3 个文件的历史空壳，**禁止**作为开发基线或 PR 目标。
- 每个 Agent 使用**独立 git worktree + 短期分支**，不共享工作目录；合并后删除分支。
- 任何“已通过 / 已修复 / 已构建”的结论必须来自**实际运行过的命令**；没跑的明确写“未验证”。
- 警告即错误（GCC `-Wall -Wextra -Werror`，MSVC `/W4 /WX /permissive- /utf-8`），提交前必须零警告。

---

## 1. 构建与验证命令

### 1.1 首次准备（所有平台都要）

```sh
cmake -P cmake/_fetch_deps.cmake   # 拉取 Lua 5.4.7 + LuaBridge3 3.0-rc12（幂等）
```

`third_party/googletest-1.14.0` 已提交；`third_party/lua-5.4.7` 与 `third_party/LuaBridge3-3.0-rc12`
被 `.gitignore` 忽略，**不要修改或提交**。

### 1.2 IDE（按平台选 preset）

| 平台 | 典型命令 |
|---|---|
| Windows / MSYS2 UCRT64 | `cmake --preset msys2-ucrt64 && cmake --build --preset msys2-ucrt64 && ctest --preset msys2-ucrt64` |
| Windows / MSVC 2022 | `cmake --preset msvc2022 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" -DLLVM_ROOT="C:/Program Files/LLVM"` + build/test 同 preset |
| Linux / macOS | `cmake --preset native -DCMAKE_PREFIX_PATH=<Qt> -DLLVM_ROOT=<LLVM>` + build/test 同 preset |

- 定向测试：`ctest --preset <preset> -R <regex> --output-on-failure`。
  测试 preset 设置了 `noTestsAction: "error"`：**过滤不到用例算失败**，不要误以为通过。
- 只构建部分目标：`cmake --build --preset <preset> --target <Target>`。
- Windows 本地被 `windeployqt` 阻塞时加 `-DLIGHTCPP_DEPLOY_QT=OFF`。

### 1.3 内核（不需要 Qt）

```sh
cmake -S core -B core/build -G Ninja -DLIGHTC_WERROR=ON
cmake --build core/build
ctest --test-dir core/build --output-on-failure
python tools/lightcpp_pm.py validate --strict
python tools/lightcpp_pm.py docs --check
python -m unittest discover -s tests -v
```

- 改了 `manifests/*/plugin.json` 或 `catalog/` → 先跑 `python tools/lightcpp_pm.py docs`
  重新生成 `docs/PLUGINS.md` / `docs/FEATURES.md`，**禁止手改这两个生成文件**。
- 改了 `tools/lightcpp_pm.py` 或 C++ `lightcpp-pm` 的行为 → 两边必须同步（`scripts/cli_parity.sh` 对拍）。
- 插件独立构建：见 `docs/PROJECT-LAYOUT.md` §3；改动 `plugins/` 时至少验证
  `plugins.yml` 对应的独立构建路径。

### 1.4 文档/CI 改动

- 只改 Markdown 不会触发 `ci.yml` 的构建（`paths-ignore`），但会触发 `validate.yml` 等；
  交付前自查链接与命令是否仍然有效。
- 改 `.github/workflows/*` 时对照 `CONTRIBUTING.md` §6 更新触发条件说明。

---

## 2. 分支与提交流程

1. **基线**：始终从最新 `origin/master` 切分支，不基于 `main` 或任何旧分支。
2. **命名**：
   - `feat/<域>-<简述>`（例如 `feat/lua-settings-api`）
   - `fix/<域>-<简述>`（例如 `fix/git-status-timeout`）
   - `docs/<简述>`、`chore/<简述>`、`ci/<简述>`
3. **一个分支只做一件事**，不把无关改动捆在一起。
4. **提交信息**：Conventional Commits，scope 用功能域（`lua` / `git` / `debug` / `plugin` / `kernel` /
   `docs` / `ci` / `repo` 等），标题写清动机（可用 `, so ...`）。
5. **PR**：目标分支 `master`，按 `.github/PULL_REQUEST_TEMPLATE.md` 填写，附实际运行过的命令与结果；
   合并后删除分支（本地 + 远端）。
6. **集成者（Integrator）** 是唯一负责最终合入、解决跨 Agent 冲突和删除共享分支的角色；
   普通实现 Agent 不直接 push `master`，不 force-push 共享分支。

---

## 3. 文件边界与所有权

### 3.1 先认领文件集，再动代码

并行协作时，每个任务必须在任务单/PR 里写清：

- 负责的 Agent 与分支、worktree 路径
- 允许修改的路径（尽量精确到目录或文件）
- 明确不碰的路径（尤其是其他 Agent 正在改的文件）
- 验收命令（必须可复跑）

只改认领范围内的文件；需要越界时先与协调者/对方 Agent 确认，不要“顺手改一下”。

### 3.2 热点文件（并发修改前必须协调或串行）

以下文件/区域冲突概率高，多个 Agent 不要同时改：

- `src/LightCppApp/Source/MainWindow.cpp`、`src/LightCppApp/Include/LightCpp/App/MainWindow.hpp`
- `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp`
- `src/LightCppLua/Source/LuaPluginHost.cpp`、`tests/LightCppLuaTests/LuaPluginHostTests.cpp`
- 根 `CMakeLists.txt`、`CMakePresets.json`、`plugins/cmake/`、`core/cmake/`
- `.github/workflows/*`、`.gitignore`、`.gitattributes`、`.github/CODEOWNERS`
- `CONTRIBUTING.md`、`docs/ownership.md`
- `manifests/`（清单是 SSOT）与生成的 `docs/PLUGINS.md` / `docs/FEATURES.md`

### 3.3 改动含义速查

- 改插件能力面 = 固定四处一起改（`Plugin.hpp` 声明 + `MainWindow` 实现 + `LuaPluginHost` 绑定与
  `UiTextUndo` 撤销 + `LuaPluginHostTests` 用例），详见 `CONTRIBUTING.md` §5。
- 改 IDE 模块依赖方向 → 先看 `docs/ide-architecture.md` 的依赖矩阵；不要引入反向依赖或循环。
- 改内核清单/校验 → 先登记 `catalog/features.json`，再改 `manifests/`，再跑生成与校验。
- 改目录结构或新增目录 → 同步 `docs/PROJECT-LAYOUT.md`。

---

## 4. 红线（任何 Agent 都不允许）

- **禁止** `git reset --hard`、`git clean -fd`、`git checkout -- .`、`git restore .` 等会丢弃他人未提交
  改动的操作；禁止 force-push 共享分支；禁止未经授权删除他人分支、worktree 或 PR。
- **禁止**提交构建产物、日志、截图、压缩包、临时文件：`build/`、`build-*/`、`dist/`、`config/`、
  `.trae/`、`.trae-*/`、`*.log`、`*.exe`、`*.dll`、`*.zip` 等；`/artifacts/`、`.workbuddy/` 属本地数据，
  **不要提交也不要删除**。
- **禁止**创建仅大小写不同的文件名（仓库主要在 Windows/macOS 大小写不敏感文件系统上开发）。
  架构文档已拆分为内核 `docs/ARCHITECTURE.md` 与 IDE `docs/ide-architecture.md`，不要改回去。
- **禁止**修改 `third_party/` 里的 vendored 源码、`LICENSE`、生成的 `docs/PLUGINS.md` / `docs/FEATURES.md`。
- **禁止**在源码、测试、CI 中写入本机绝对路径、用户名、口令、Token 或私有服务地址。
- **禁止**为了让检查变绿而删除/跳过测试、加 `continue-on-error`、放宽 `-Werror` 或修改门禁触发条件。
- **禁止**编造验证结果；未构建/未测试就写“未验证 + 原因”。

---

## 5. 多 Agent 并行协作协议

### 5.1 工作目录隔离

每个 Agent 一个 worktree，不要多人/多 Agent 共用同一工作目录：

```sh
git fetch origin
git worktree add ../LightCpp-<task> -b <branch> origin/master
# 在该 worktree 内工作、构建、测试、提交
git worktree remove ../LightCpp-<task>     # 合并后清理
```

- 本地构建目录在各 worktree 内独立（`build/` 已忽略），互不污染。
- 同步主干用 `git fetch origin && git rebase origin/master`，**只 rebase 自己的未合并分支**。

### 5.2 推荐节奏

1. **协调者**拆分任务 → 生成互不重叠的文件集与验收标准 → 记录在任务单/issue。
2. **实现 Agent** 在各自 worktree 完成实现与本地验证，推送分支并开 PR。
3. **审查 Agent** 只读审查 diff（不改实现），输出问题清单与结论。
4. **实现 Agent** 根据审查修改，复跑验收命令。
5. **集成者**确认门禁、处理跨分支冲突、合入 `master`，清理分支与 worktree。

### 5.3 交接时必须报告

```text
任务 / 分支 / 提交：
改了什么（按文件）：
为什么这么改：
实际运行的验证命令与结果：
未验证 / 风险 / 已知问题：
需要下一位（审查/集成）做什么：
```

---

## 6. 工具环境提示

- 仓库主要在 **Windows + MSYS2 UCRT64** 环境构建；脚本 `scripts/build_msys2.ps1` 会自动定位 MSYS2。
- Bash 下路径用正斜杠；不要依赖交互式命令或编辑器。
- 遇到权限/沙箱拦截时停止并报告，不要换等价命令绕过。
- 需要安装依赖或修改系统配置时先说明原因并征得同意。

---

## 7. 角色提示词

角色提示词模板（协调者、IDE 实现者、内核实现者、审查者、集成者）由本地维护，放在同级目录
的 `AGENT-PROMPTS.md` 中（不纳入版本控制）。仓库内不再保留本规则文件。
