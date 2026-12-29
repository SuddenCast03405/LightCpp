# 贡献指南

这份文档面向第一次打开这个仓库的人。目标是：**你能在 30 分钟内把项目跑起来、知道该改哪个文件、并且知道改完会被什么自动检查。**

仓库里有两套互不相干的东西，先分清你要改哪一套，否则会改错地方。

| 层 | 路径 | 是什么 | 构建入口 |
|---|---|---|---|
| **IDE** | `src/`、`apps/`、`tests/` | Qt 6 Widgets 的 C/C++ IDE（编辑器、项目模型、调试器、测试浏览器、分析面板、Git 面板、Lua 插件宿主） | 顶层 `CMakeLists.txt` + `CMakePresets.json` |
| **内核** | `core/`、`manifests/`、`plugins/kernel/`、`catalog/`、`schemas/`、`tools/` | 插件生态的**契约层**：清单校验、依赖解析、宿主自检，以及插件的原生实现。Qt-free，纯 C++ + 一份 Python 参考实现 | `cmake -S core -B core/build` 或只构建插件 `cmake -S plugins -B plugins/build`（需要先安装 IDE SDK，也可以由顶层一并构建） |

> **最容易搞混的一点**：`docs/PLUGIN-AUTHORING.md` 讲的是**内核的插件清单**（`manifests/*/plugin.json` 的字段、版本约束、校验规则），**不是** IDE 里 Lua 脚本用的 `ide.*` API。后者在 `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp` 和 `src/LightCppLua/Include/LightCpp/Lua/LuaPluginHost.hpp`。两套"插件"没有代码共用。

---

## 1. 把项目跑起来

### 1.1 依赖

| 依赖 | 版本要求 | 依据 |
|---|---|---|
| CMake | ≥ 3.24 | `CMakePresets.json` 的 `cmakeMinimumRequired` 为 3.24.0 |
| Ninja | 任意 | 所有 preset 的 `generator` |
| C++ 编译器 | 支持 C++20 | `CMakeLists.txt`：`set(CMAKE_CXX_STANDARD 20)` + `REQUIRED ON` |
| Qt | **≥ 6.4**，组件 Core / Widgets / Xml | `find_package(Qt6 6.4 COMPONENTS Core Widgets Xml REQUIRED)`；CI 用 6.8.3 |
| Clang C API 头 | `clang-c/Index.h` | `src/LightCppApp/CMakeLists.txt` 的 `find_path(LIGHTCPP_CLANG_C_INCLUDE_DIR clang-c/Index.h ...)`，找不到会直接 FATAL_ERROR 并提示装头文件或设 `LLVM_ROOT` |

Ubuntu 24.04 自带的 Qt 6.4.2 可满足下限（应用实际编译验证过）；如系统 Qt 更旧，装一个 6.4+ 的 kit 即可。

### 1.2 第三方源码：必须先 vendor

`third_party/` 里两种东西，处理方式不同：

- **googletest 1.14.0 —— 已提交在仓库里**（`.gitignore` 用 `!third_party/googletest-1.14.0/**` 白名单放行），离线可用，不用管。
- **Lua 5.4.7 + LuaBridge3 3.0-rc12 —— 没有提交**，被 `.gitignore` 忽略。**每次全新 clone 都要先跑一次**：

```sh
cmake -P cmake/_fetch_deps.cmake
```

跳过这步，configure 会失败并报 `third_party/lua-5.4.7/src/lapi.c not found`。这个脚本是幂等的（目录已存在就跳过）、会校验已存在的 tarball 大小（防止半截文件被永久信任）、每个依赖配了多个镜像 URL。

### 1.3 构建（按平台选 preset）

**Linux / macOS —— `native`**

```sh
cmake -P cmake/_fetch_deps.cmake
cmake --preset native -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64 -DLLVM_ROOT=/usr/lib/llvm-18
cmake --build --preset native --parallel
ctest --preset native
```

`native` preset 不写死任何路径：`CMAKE_PREFIX_PATH` 和 `LLVM_ROOT` 由调用方传（`CMAKE_EXPORT_COMPILE_COMMANDS=ON`、`LIGHTCPP_DEPLOY_QT=OFF` 已内置）。

**Windows / MSYS2 UCRT64（GCC）—— `msys2-ucrt64`**

需要 `mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base,clang}`（`clang` 只是为了 `clang-c/Index.h`）。在 **MSYS2 UCRT64 shell** 里：

```sh
cmake -P cmake/_fetch_deps.cmake
cmake --preset msys2-ucrt64
cmake --build --preset msys2-ucrt64
ctest --preset msys2-ucrt64
```

`scripts/build_msys2.ps1` 把同样几步包了一层 PowerShell，并从 `PATH` / `MSYS2_ROOT` 找 MSYS2。

**Windows / MSVC —— `msvc2022`（或 `msvc2026`）**

```sh
cmake -P cmake/_fetch_deps.cmake
cmake --preset msvc2022 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" -DLLVM_ROOT="C:/Program Files/LLVM"
cmake --build --preset msvc2022 --parallel 2
ctest --preset msvc2022
```

**只改内核（不需要 Qt）**

```sh
cmake -S core -B core/build -G Ninja -DLIGHTC_WERROR=ON
cmake --build core/build
ctest --test-dir core/build --output-on-failure
```

### 1.4 构建时容易踩的几个点

- **test preset 的 `noTestsAction: "error"`**：过滤后一个测试都没选中算**失败**，不是绿。所以别把 `--tests-regex` 写错还奇怪为什么红。
- **Linux 上会有 6 个 skip**：GBK/Big5 的码页用例在没有 CJK locale 的机器上自己 skip，这是预期行为（README 有说明），Windows 上会真跑。
- **`LIGHTCPP_DEPLOY_QT` 默认 ON**（Windows），会在构建后跑 `windeployqt`；CI 全部设成 OFF（没有测试需要它，而且它要求 Qt 安装目录可写）。本地 Windows 构建如果 `windeployqt` 挂了，用 `-DLIGHTCPP_DEPLOY_QT=OFF` 或 `scripts/build_msys2.ps1` 的默认行为绕开。
- **`LIGHTCPP_BUILD_KERNEL` 默认 ON**：顶层会把 `core/` 一起构建，所以一次 `ctest` 同时覆盖 IDE 和内核。
- **覆盖率**：`msys2-ucrt64-coverage` preset（`-DLIGHTCPP_ENABLE_COVERAGE=ON`）会注册 `LightCppCoverage` 目标，需要 `lcov` / `genhtml`，没有就只打印一条 STATUS、不注册目标。

---

## 2. 分支模型

### 2.1 现状

| 分支 | 定位 |
|---|---|
| `master` | **唯一 trunk**，也是 GitHub 默认分支（`origin/HEAD -> origin/master`）。所有 CI 门禁围绕它运行，PR 目标分支只能是 `master` |
| `main` | 历史遗留的 3 文件空壳（`README.md` / `LICENSE` / `.gitignore`），不参与构建、不接受 PR，**不要**从它切分支或向它提 PR |
| 旧分支 | 拆分/试验遗留分支（`app` / `kernel` / `plugins` / `ci/msvc-trigger` / `feat/windows-app-package` / 已合并的 `freebuff/*`）已清理，不再作为开发线 |

### 2.2 短期分支与命名

从最新 `origin/master` 切出，一个分支只做一件事，合并后立即删除（本地 + 远端）：

- `feat/<域>-<简述>`（新能力）
- `fix/<域>-<简述>`（缺陷修复）
- `docs/<简述>`、`chore/<简述>`、`ci/<简述>`
- 域用功能域，不用文件名：`lua` / `git` / `debug` / `plugin` / `kernel` / `ci` / `repo` …

### 2.3 并行开发：一个 Agent / 一个人一个 worktree

多个 Agent 或开发者**不要共用同一个工作目录**：

```sh
git fetch origin
git worktree add ../LightCpp-<task> -b feat/<域>-<简述> origin/master
# 在独立 worktree 中开发、构建、测试、提交
# 合并后清理：
git worktree remove ../LightCpp-<task>
git branch -d feat/<域>-<简述>
```

- 只 rebase 自己尚未合并的分支；不 force-push 已共享/他人分支；不直接 push `master`。
- 任务开始前先声明允许修改的文件集合，避免并发修改热点文件。
- 合并前必须跑通对应门禁（见 §6），并按 `.github/PULL_REQUEST_TEMPLATE.md` 给出实际验证结果。

### 2.4 仓库管理员建议（GitHub 设置，文档不代劳）

- 保持 GitHub 默认分支为 `master`。
- 给 `master` 开 branch protection：要求 PR、必需检查通过、禁止 force push / 直接推送。
- 合并后勾选自动删除 head branch；定期清理 `git worktree prune` 与已合并分支。

---

## 3. 代码风格

### 3.1 格式（`.editorconfig` 已固化，这里解释为什么）

实测现有源文件（`Plugin.hpp` / `MainWindow.cpp` / `LuaPluginHost.cpp` / `LuaPluginHostTests.cpp`）：**4 空格缩进、0 个 tab、LF 换行、UTF-8 无 BOM、文件末尾有且仅有一个换行**。JSON / YAML 是 2 空格。照 `.editorconfig` 走就行。

### 3.2 警告即错误

`CMakeLists.txt:38-42` 通过一个 INTERFACE target `LightCppWarnings` 全局施加：

```cmake
if(MSVC)
    target_compile_options(LightCppWarnings INTERFACE /W4 /WX /permissive- /utf-8)
else()
    target_compile_options(LightCppWarnings INTERFACE -Wall -Wextra -Werror)
endif()
```

**任何警告都会让构建失败。** 新增代码必须零警告，包括未使用参数（写 `(void)param;`，仓库里到处是这个写法）。

Windows 上还全局定义了 `NOMINMAX`（`CMakeLists.txt:29-36`），因为 `windows.h` 的 `min`/`max` 宏会打断 `std::numeric_limits<T>::max()` 和 Qt 的 `qMin`/`qMax`。别在自己代码里 `#undef`。

### 3.3 注释：密度高，而且解释"为什么"

这是这个仓库最鲜明的风格。注释不写"这行做了什么"，而是写**为什么这样设计、如果不这样会坏在哪、以及返回值的边界语义**。举两个真实例子：

`Plugin.hpp` 里 `restoreActionIcon()`：

> Put back the icon the action had before the first plugin replaced it. The host keeps that snapshot because a QIcon cannot be turned back into a path: without this, disabling a plugin would strip the theme icon off every action it had touched, permanently.

`LuaPluginHostTests.cpp` 顶部解释为什么测试 stub 要"照真实契约做迷你版"：

> The real host reads and writes JSON documents; the stub does the same thing in miniature so the tests exercise the same contract ... instead of a simplified one that would let a wrong conversion pass.

写新代码时照这个标准来：**接口的边界语义（空值表示什么、什么情况下返回 false、什么被刻意拒绝）必须写在声明处的注释里**，因为那是调用方唯一能依赖的契约。

### 3.4 其它约定

- 头文件用 `#pragma once`（不用 include guard）。
- include 分组顺序：项目自己的头 → Qt 头 → 标准库头，组间空行。
- 所有 const getter 加 `[[nodiscard]]`（`IdeServices` 里无一例外）。
- 命名空间：`LightCpp::Plugin`、`LightCpp::Lua`、`LightCpp::App`。
- 一个源文件开头有一段说明"这个模块是什么、为什么这样切分"的文件级注释（几乎每个文件都有）。

---

## 4. 提交信息规范

现有历史是 **Conventional Commits**，scope 用**功能域名**而不是文件名。实测用过的 scope：

```
feat(lua)  fix(lua)  feat(terminal)  feat(git)  feat(debug)  feat(debugger)
feat(intel)  feat(analysis)  feat(tools)  feat(viewers)  docs  chore(split)
```

格式：`<type>(<scope>): <祈使句描述>`

标题常常带一个 **", so ..." 从句说明动机**，这是这个仓库的特色，保留它：

```
feat(lua): settings become addressable, so a plugin can reconfigure the IDE
feat(lua): panels become addressable, so a plugin can rearrange the workspace
feat(terminal): a real pty, so the terminal is a terminal
fix(lua): setActionVisible() must also reach menus
docs: blame column, side-by-side diff and clone are implemented
```

一个 commit 对应一个能力面 / 一个缺陷，不要把无关改动捆在一起（`git log --stat` 里每个提交都是一组内聚的文件）。

---

## 5. 改插件能力面：固定的四处（最重要的一节）

IDE 的插件 API 是**白名单式**的。`Plugin.hpp` 里这段注释说明了设计意图：

> The IDE's face towards plugins. Implemented by MainWindow; every method here is a whitelisted capability — plugins can do exactly this and nothing else. The interface grows with the IDE; new capabilities are added here, never by reaching into the window's internals.

也就是说：**`IdeServices` 里声明的每个虚函数，就是插件被允许做的全部**。新增一项能力必须同时改下面几处，**改漏任何一处，能力就是"声明了但没人能用"或者"能用但没法撤销"**。

当前规模（写作时的快照，会随能力面增长——这个仓库最近每个提交都在加能力）：`IdeServices` 有 69 个业务虚函数（含析构 70 个，其中 13 个纯虚）、`MainWindow.hpp` 里 76 个 `override`、`LuaPluginHost.cpp` 里 16 个 `beginNamespace` / 93 处 `addFunction`/`addCFunction`、`LuaPluginHostTests.cpp` 里 20 个 `TEST`。能力面已经很大，所以**照抄一个已有的能力**是最安全的做法——`setPanelVisible` / `setSettingValue` 都是完整的好例子。

> 想知道"现在到底有哪些能力"，别信本文档的数字，直接看：
> `grep -nE '^\s*(\[\[nodiscard\]\]\s*)?virtual ' src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp`

### 第 1 处 — `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp`：声明

在 `class IdeServices` 里加虚函数。**关键：给一个默认的 no-op 实现，不要写 `= 0`。**

```cpp
virtual void setPanelVisible(const QString& id, bool visible)
{
    (void)id;
    (void)visible;
}
```

为什么不能是纯虚：仓库里 13 个纯虚函数只覆盖最核心的一批（`log` / `editorText` / `setEditorText` / `actionIds` / `registerCommand` …），其余 56 个全是带默认实现的。原因写在 `removePluginCommands` 的注释里——*"The default does nothing, so simple hosts and test stubs stay unaffected."* 如果你把新能力写成 `= 0`，`LuaPluginHostTests.cpp` 里所有的 stub host 会立刻编译不过。

同时：
- getter 一律 `[[nodiscard]]`。
- 注释必须写清**边界语义**：空返回值表示"未知"还是"未设置"？返回 false 时有没有副作用？（`settingValue` 的注释是个好模板：*"An empty string is unambiguous here: a JSON string value comes back quoted (`""`), so nothing else produces zero characters."*）
- 未知输入应该被**忽略**而不是致命（`setSyntaxColors` 的注释：*"Unknown role names are ignored, so a plugin written for a newer build still loads."*）。

### 第 2 处 — `src/LightCppApp/Include/LightCpp/App/MainWindow.hpp` + `src/LightCppApp/Source/MainWindow.cpp`：实现

`MainWindow` 同时继承 `QMainWindow` 和 `IdeServices`：

```cpp
class MainWindow : public QMainWindow, public LightCpp::Plugin::IdeServices {
```

- 在 **hpp** 里加 `override` 声明（hpp 里已经有 71 个 `override`，按功能分组排在 `// --- LightCpp::Plugin::IdeServices ...` 注释下面）。
- 在 **cpp** 里实现。`MainWindow.cpp` 有 12000+ 行（而且还在长），先 grep 一个同类能力的实现位置，把新函数放到它旁边。

### 第 3 处 — `src/LightCppLua/Source/LuaPluginHost.cpp`：绑定 Lua + 记撤销日志

绑定在 `luabridge::getGlobalNamespace(L).beginNamespace("ide")` 下面，五个子命名空间：

```
ide.editor.*    ide.ui.*    ide.settings.*    ide.commands.*    ide.snippets.*
```

用 `.addFunction("名字", [impl](...) { ... })` 加进去。**注意是点号形式**（`ide.ui.setMenuTitle(...)`），冒号形式不被支持（见 `LuaPluginHost.hpp` 顶部注释）。

**如果这个能力会修改 IDE 状态**（改标题 / 图标 / 可见性 / 颜色 / 字体 / 面板 / 设置），**必须同时在 `UiTextUndo` 撤销日志里记一笔**，脚本卸载时那段代码会**逆序**回放：

```cpp
for (auto it = uiUndo.menuTitles.crbegin(); it != uiUndo.menuTitles.crend(); ++it) { ... }
for (auto it = uiUndo.visuals.crbegin();  it != uiUndo.visuals.crend();  ++it) { ... }
if (uiUndo.haveSyntaxSnapshot) { services->setSyntaxColors(uiUndo.syntaxColorsBefore); }
...
uiUndo = UiTextUndo();
```

**漏了这一步的后果**：禁用一个 Lua 插件后，IDE 停留在被它改过的状态回不去。写状态型能力时，先读一遍 `UiTextUndo` 结构体和卸载回放那段，再决定快照要存什么。

同时**更新 `src/LightCppLua/Include/LightCpp/Lua/LuaPluginHost.hpp` 顶部那段 `ide.*` API 清单注释**——那是 Lua 插件作者唯一的 API 文档。

### 第 4 处 — `tests/LightCppLuaTests/LuaPluginHostTests.cpp`：加用例

加 `TEST(...)`。这个文件的 stub 是"照真实契约做的迷你实现"（见文件顶部 `stubSplitPath` / `stubParseJson` / `stubCompactJson` 的注释），新能力的 stub 也要照这个标准，别写一个简化版把错误的转换放过去。

### 提交前自检清单（建议直接贴进 PR 描述）

- [ ] `Plugin.hpp`：声明 + **默认 no-op 实现**（不是 `= 0`）+ 边界语义注释 + getter 有 `[[nodiscard]]`
- [ ] `MainWindow.hpp`：加了 `override` 声明
- [ ] `MainWindow.cpp`：实现了
- [ ] `LuaPluginHost.cpp`：加了 `addFunction`，放在正确的 `ide.*` 子命名空间
- [ ] 会改 IDE 状态的能力：写进了 `UiTextUndo`，并在卸载时逆序回放
- [ ] `LuaPluginHost.hpp` 顶部 `ide.*` 清单注释已更新
- [ ] `LuaPluginHostTests.cpp`：有用例，stub 没有简化契约
- [ ] 本地 `cmake --build --preset <你的 preset>` **零警告**（`-Werror`）

---

## 6. 提交 PR 时会发生什么

| Workflow | 触发条件 | 跑什么 |
|---|---|---|
| `pr-ide.yml` | **所有 PR**（不限目标分支）+ `feat/**` / `review/**` / `review` 的 push + 手动 dispatch | **Linux / Qt 6.8.3 / `native` preset 全量构建 + `ctest --preset native`**（跳过纯 Markdown/docs 改动） |
| `ci.yml` | push / PR **目标分支是 `master`** + 手动 dispatch | 默认只跑 MSYS2 UCRT64 全量构建 + ctest；手动 dispatch 勾选 `full_validation` 时额外跑 MSVC 2022、MSVC 2026、Linux `native`、macOS `native` |
| `build.yml` | 所有 push / PR | 只构建 `core/`（C++ 内核多平台矩阵 + 打包），**不碰 Qt IDE** |
| `validate.yml` | 所有 push / PR | Python 参考实现：`tools/lightcpp_pm.py validate --strict` / `docs --check` + `unittest` |
| `plugins.yml` | push / PR `master` + 手动 dispatch | 独立构建 `plugins/`（先装 IDE SDK，再单独 configure/build 插件，验证清单与动态库可加载） |
| `msvc-artifacts.yml` | push `master` / `feat/**` + 手动 dispatch | MSVC 2022 Release 打包，上传可直接运行的 Windows 应用产物 |

所以：**改 IDE 的 PR 至少会拿到 Linux 的构建 + ctest 门禁**；改内核的 PR 拿到 `build.yml` + `validate.yml`；改 `master` 的 push 还会触发 `ci.yml` 的 MSYS2 门禁与 `plugins.yml`。Windows 的 MSVC job 被刻意留在手动 `full_validation` 里（很贵），`master` 的日常门禁是 MSYS2 job。

---

## 7. 已知的坑（改代码前先看一眼）

> 前三条**已修复**，保留是为了解释代码里那些看起来多余的写法
> （`.gitignore` 里的 negation、`LuaPluginHost.hpp` 清单为什么按命名空间分组）。

1. ~~**`src/LightCppTesting/Include/` 不完整，缺 `CoverageReport.hpp`。**~~ **已修复**
   （`58cdc3f`）：三个公开头 `TestModel.hpp` / `TestRunner.hpp` / `CoverageReport.hpp`
   都在 `Include/LightCpp/Testing/` 下且已被 git 跟踪。

2. ~~**那些头文件被 `.gitignore` 忽略，`git add` 加不进去。**~~ **已修复**：`.gitignore`
   加了 `!src/LightCppTesting/Include/LightCpp/Testing/`。注意必须 re-include
   **目录本身** —— git 无法 re-include 一个被父目录排除掉的文件。
   **给未来的人：如果新增的源码目录名恰好等于 `.gitignore` 里某个无锚定模式
   （`Testing/`、`build/` 之类），`git add` 会静默失败。** 提交后用
   `git ls-tree -r HEAD --name-only | grep <路径>` 确认文件真的进去了。

3. ~~**`LuaPluginHost.hpp` 顶部的 `ide.*` 清单注释不完整。**~~ **已修复**：顶部注释覆盖
   当前全部 `ide.*` 命名空间与函数（数量随能力面增长，以文件顶部清单为准）。**它只会在有人
   同步时保持准确** —— 改了 `registerIdeApi()` 就顺手改这段注释。

4. ~~**`master` 不含 `src/LightCppTesting/` 和 `src/LightCppWorkbench/`。**~~ **已过时**：
   现在 `master` 已包含全部 9 个 `src/` 模块（8 个静态库 + `LightCppApp`，含 Testing / Workbench），两套 IDE 门禁
   （`pr-ide.yml` + `ci.yml`）都基于同一份主干。仍要记住 `ci.yml` 默认只跑 MSYS2，
   其他平台需手动 `full_validation`。

5. **⚠️ `ide.status` / `ide.output` 的 mutator 同时接受裸 id 和带命名空间的完整 id。**
   host 会给插件自建的对象加 `<plugin>.` 前缀，而 `addItem()` 的返回值和
   `itemIds()` / `channelIds()` 列出的都是**加过前缀**的形式。`LuaPluginHost.cpp` 里的
   `bareId()` 负责剥前缀。**新增这类能力时，mutator 必须过 `bareId()`** ——
   否则 `removeItem(addItem(...))` 会去操作 `<plugin>.<plugin>.<id>` 并静默失败。
   回归测试：`LuaPluginHost.NamespacedIdsAreAcceptedByEveryMutator`。

6. **`CMakePresets.json` 里没有专门给 PR 用的轻量 preset**，`native` 是 Debug 全量构建。想更快的话需要新增 preset（会跟别人冲突，需协调）。

7. `docs/IMPLEMENTATION-STATUS.md` 记录了规划条目（`catalog/features.json` 权威计数为 189 条）的落地状态；其汇总表保留 `v0.2.0` 基线数字，0.5.1 的已接线模块以各节行内说明及源码为准。

---

## 8. 多人 / 多 Agent 协作

本仓库有多个人类协作者与多个 AI Agent（Trae / WorkBuddy / Claude / Codex / OpenHands 等）并行工作，
统一遵守以下规则：

1. **先读规则再动手**：`docs/PROJECT-LAYOUT.md` → `docs/ownership.md`；
   IDE 侧读 `docs/ide-architecture.md`，内核侧读 `docs/ARCHITECTURE.md`。
2. **独立工作区**：每个 Agent 一个 `git worktree` + 短期分支，不共用目录、不互相 `reset/clean`。
3. **先认领后修改**：任务单写清分支、worktree、允许修改的路径、验收命令；热点文件串行修改。
4. **实际验证**：报告里只写真正跑过的命令与结果；没跑写"未验证 + 原因"。
5. **统一收口**：由集成者（Integrator）负责合入 `master`、处理冲突、删除分支与清理 worktree；
   普通实现 Agent 不直接推 `master`、不 force-push、不删除他人分支。
