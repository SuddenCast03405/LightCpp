<!--
  感谢提交 PR。请照下面的清单填 —— 目的是让评审者不用猜你改的是哪一层、
  有没有把插件能力面的四处都改到。删掉用不上的小节，不要留空。
-->

## 改的是哪一层

<!-- 勾一个。IDE 与内核是两套互不相干的东西，评审路径完全不同。 -->

- [ ] **IDE**（`src/` / `apps/` / `tests/`）—— Qt 6 Widgets，由 `pr-ide.yml`（Linux 全量构建 + ctest）和 `master` 上的 `ci.yml`（Windows MSYS2）验证
- [ ] **内核**（`core/` / `plugins/` / `catalog/` / `schemas/` / `tools/`）—— Qt-free 契约层，由 `build.yml` + `validate.yml` 验证
- [ ] **两者都改** —— 说明为什么必须一起改：
- [ ] **只改文档 / CI / 协作设施**

## 做了什么

<!-- 一两句话。如果改了用户可见的行为，写清楚"改之前是什么样、改之后是什么样"。 -->

## 为什么

<!-- 动机。仓库的提交标题习惯带 ", so ..." 从句说明动机 —— 这里同理。
     如果有相关 issue，用 Closes #123 / Refs #123。 -->

## 插件能力面自查（只有改了 `IdeServices` 才需要）

<!--
  插件 API 是白名单式的：IdeServices 里声明的每个虚函数就是插件能做的全部。
  新增一项能力要同时改 4 个地方，改漏一处就是"声明了但没人能用"或"能用但没法撤销"。
  完整说明见 CONTRIBUTING.md §5。逐项确认，不适用的写 N/A。
-->

- [ ] `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp` —— 声明 + **默认 no-op 实现**（不是 `= 0`，否则测试 stub 全部编译不过）+ 边界语义注释 + getter 有 `[[nodiscard]]`
- [ ] `src/LightCppApp/Include/LightCpp/App/MainWindow.hpp` —— 加了 `override` 声明
- [ ] `src/LightCppApp/Source/MainWindow.cpp` —— 实现了
- [ ] `src/LightCppLua/Source/LuaPluginHost.cpp` —— 加了 `addFunction`，放在正确的 `ide.*` 子命名空间（`editor` / `fs` / `context` / `ui` / `output` / `task` / `event` / `net` / `process` / `tools` / `commands` / `snippets` / `settings` / `storage` / `sandbox`）
- [ ] 会修改 IDE 状态的能力 —— 写进了 `UiTextUndo` 撤销日志，脚本卸载时会逆序回放（漏了这步 = 禁用插件后 IDE 回不到原样）
- [ ] 如果新能力的 host 侧会给 id 加 `<plugin>.` 命名空间 —— 它的 mutator 过了 `bareId()`，裸 id 和完整 id 都能用（见 CONTRIBUTING.md §7 第 5 条）
- [ ] `src/LightCppLua/Include/LightCpp/Lua/LuaPluginHost.hpp` —— 顶部 `ide.*` API 清单注释已更新
- [ ] `tests/LightCppLuaTests/LuaPluginHostTests.cpp` —— 有用例，且 stub 没有简化真实契约

## 验证

<!-- 贴你实际跑过的命令和结果。没跑过的写"没跑 + 为什么"，不要写"应该没问题"。 -->

- [ ] `cmake --build --preset <native|msys2-ucrt64|msvc2022>` 通过（`-Wall -Wextra -Werror` / `/W4 /WX`，**零警告**）
- [ ] `ctest --preset <同上>` 通过
- [ ] 如果只改内核：`cmake -S core -B core/build -G Ninja -DLIGHTC_WERROR=ON` + `ctest --test-dir core/build` 通过

<!--
  如果 CI 因为 src/LightCppTesting/Include/ 相关原因红：三个公开头已在 58cdc3f 补齐并跟踪，
  正常情况下不该再出现。若仍出现，在下面说明即可 —— 见 CONTRIBUTING.md §7。
-->

失败的用例 / 未验证的部分：

## 兼容性

- [ ] 不涉及
- [ ] 改了 `IdeServices` 但新能力是**默认实现**（旧插件、旧测试 stub 不受影响）
- [ ] 有破坏性改动 —— 说明影响面和迁移方式：

## 提交信息

- [ ] Conventional Commits：`<type>(<scope>): <描述>`，scope 用功能域（`lua` / `terminal` / `git` / `debug` / `intel` / `analysis` / `tools` / `viewers` / `docs`）
- [ ] 一个 commit 对应一个能力面 / 一个缺陷
