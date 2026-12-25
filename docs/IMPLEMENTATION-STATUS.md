# 实现状态矩阵

本表回答一个具体问题：**`lightcpp.1.md` 里的每一条，究竟是有代码在跑，还是只有清单在声明？**

判定口径只有三个，且都可由命令复现（见文末「复现方法」）：

| 记号 | 含义 | 判定依据 |
| --- | --- | --- |
| **实现** | IDE 里有对应的可执行代码路径 | 代码中存在触发点（菜单项 / 快捷键 / 设置项）且逻辑分支真实执行 |
| **骨架** | 有代码，但只覆盖该条目的子集，或只有底层命令封装、没有交互界面 | 代码存在但功能面明显残缺，细节见表内备注 |
| **声明** | 只有 `manifests/<id>/plugin.json` 与 `catalog/features.json` 里的清单条目，无实现代码 | `lightcpp-pm host --require-native` 报「缺少实现库」或「纯清单插件」 |

> **一句话结论**：v0.2.0 交付的是一个**可用的 C/C++ 桌面 IDE**（编辑器、CMake/Dev-C++/MSVC 项目、构建、运行、GDB 调试外壳、clangd 代码智能、clang-format 格式化）＋ **一套完整的插件生态清单与解析内核**。`lightcpp.1.md` 的 189 条功能里约三分之一有实现代码，测试域完全空白，调试器缺视图层。这不是隐瞒缺陷，而是当前里程碑的真实边界——写清楚它比宣称「全部完成」更有用。

## 汇总

| 域 | 条目 | 实现 | 骨架 | 声明 | 完成度 |
| --- | --- | --- | --- | --- | --- |
| 一、语言与编辑器基础 | 5 | 1 | 1 | 3 | 30% |
| 二、项目与文件管理 | 4 | 3 | 1 | 0 | 90% |
| 三、构建配置与执行 | 27 | 10 | 14 | 3 | 60% |
| 四、Clang 工具链集成 | 8 | 6 | 2 | 0 | 90% |
| 五、调试器 | 34 | 0 | 9 | 25 | 15% |
| 六、代码智能 | 23 | 10 | 5 | 8 | 55% |
| 七、静态分析与代码质量 | 13 | 0 | 6 | 7 | 25% |
| 八、版本控制 | 26 | 5 | 6 | 15 | 30% |
| 九、终端与工具集成 | 15 | 1 | 2 | 12 | 15% |
| 十、测试 | 15 | 0 | 0 | 15 | 0% |
| 十一、文档与帮助 | 11 | 1 | 3 | 7 | 25% |
| 十二、Qt 生态 | 7 | 0 | 0 | 7 | 0% |
| **合计** | **188** | **37** | **49** | **102** | **33%** |

口径说明：

- 完成度 = `(实现 + 0.5 × 骨架) / 条目数`，四舍五入到 5%。
- 本表按域拆分 `lightcpp.1.md` 的条目，与 `catalog/features.json` 的 189 条功能**不逐条一一对应**：`catalog` 把部分功能合并成一条（如「补全 / 语义高亮 / 诊断」分列，而规划原文是一段文字），本表按规划原文的粒度拆分，故合计 188 条；`catalog` 的 189 条是权威计数，表格是阅读辅助。
- 「声明」的 102 条里，19 条属于**已注册原生实现、但只暴露引擎名**的插件（`cmake` / `make` / `meson` / `ninja` / `gdb` / `clang-core` / `cpp-base` / `test-core`），其余 83 条属于 15 个纯清单插件与尚未落地的能力条目。

## 一、语言与编辑器基础（5 条：实现 1 / 骨架 1 / 声明 3）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `lang.cpp.highlight` C/C++ 语法高亮 | 实现 | `src/LightCppApp/Source/CppSyntaxHighlighter.cpp`：关键字 / 类型 / 字符串 / 注释 / 预处理 / 数字 / 函数名七类格式 |
| `lang.buildfile.highlight` 构建描述文件高亮 | 骨架 | `.cmake` / `CMakeLists.txt` / `Makefile` / `*.ninja` 走通用 C++ 高亮规则；`meson.build`、`BUILD`、`.clangd`、`.clang-format` 未注册语言映射 |
| `lang.asm.highlight` 汇编高亮（x86 / Arm） | 声明 | `asm` 为纯清单插件；`CppSyntaxHighlighter` 只按 C++ 词表着色，没有 x86 / Arm 助记符规则 |
| `lang.asm.compile` 汇编编译与目标文件产出 | 声明 | 无独立汇编编译路径，只能依赖构建系统自身规则 |
| `lang.asm.limit` 非 x86/Arm 不提供汇编支持 | 声明 | 仅由 `catalog/invariants.json` 记录约束，运行时无架构探测 |

## 二、项目与文件管理（4 条：实现 3 / 骨架 1）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `project.create` 新建 / 打开 / 模板 | 实现 | 打开 CMake、Dev-C++ `.dev`、MSVC `.vcxproj` / `.sln`、Go、Rust、Python、Zig、Qt `.pro`、wxWidgets `.cbp`，以及 Maven/Gradle/Ant/npm 系/Vite/Webpack/TypeScript/SWC/HTML/Make/Meson/Ninja/Bazel/Xcode 描述文件（见 `docs/PROJECT-FORMATS.md`）；新建模板来自 C++/Go/Python/Rust/Zig 五个 `ProjectCreator`，以及 `BuildSystems` 的 Maven/Gradle/Ant/npm/TypeScript/Vite/Webpack/HTML/Make/Meson 模板 |
| `project.tree` 项目树 / 文件树 / 目录监视 | 实现 | `FileExplorer.cpp` + `FolderContents.cpp` |
| `project.file.ops` 添加 / 删除 / 重命名文件 | 实现 | 已接入项目树右键菜单 |
| `project.targets` 依赖关系与 Target 管理 | 骨架 | CMake target 只解析不增删，无依赖图编辑 |

## 三、构建配置与执行（27 条：实现 10 / 骨架 14 / 声明 3）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `build.config.configuration` 多构建配置 | 实现 | Debug / Release / RelWithDebInfo 三档，工具栏切换 |
| `build.toolchain.detect` 工具链 / 编译器检测 | 实现 | `ToolchainScanner.cpp` 扫描 GCC / Clang / MSVC |
| `build.toolchain.standard` 标准选择 | 实现 | 设置页 C / C++ Standard 下拉 |
| `build.exec.build` 本地构建 | 实现 | CMake `--build`、MSBuild `/t:Build` |
| `build.exec.compile` 编译 | 实现 | 同上，单文件编译走编译器驱动 |
| `build.exec.clean` 清理 | 实现 | CMake `--target clean`、MSBuild `/t:Clean` |
| `build.exec.incremental` 增量构建 | 实现 | 交给底层构建系统（Ninja / Make / MSBuild） |
| `build.diagnostics.parse` 编译错误 / 警告解析 | 实现 | `CompilerDiagnostics.cpp`，GCC / Clang / MSVC 三种格式 |
| `build.diagnostics.jump` 点击跳转行号 | 实现 | 输出面板双击定位 |
| `build.diagnostics.output` 构建输出窗口 | 实现 | `OutputPanel.cpp` |
| `build.exec.rebuild` 重新编译 | 骨架 | clean + build 组合，无原生 rebuild 目标 |
| `build.exec.target` 构建指定 target | 骨架 | 仅 CMake `--target`，无 target 选择对话框 |
| `build.exec.parallel` 并行构建 | 骨架 | 由 CMake / Ninja 默认并行，IDE 不暴露并发度 |
| `build.exec.install` 安装 | 骨架 | CMake `--target install` 可用，无安装路径前缀编辑 |
| `build.exec.package` 打包 | 骨架 | 无 CPack 封装 |
| `build.config.platform` 多目标平台 | 骨架 | 仅本机平台，交叉编译只到工具链字段 |
| `build.config.runtime` 环境变量 / 工作目录 / 参数 | 骨架 | 工作目录与命令行参数可用，环境变量无独立编辑页 |
| `build.toolchain.defines` 宏定义管理 | 骨架 | 通过 CMake 变量与 MSVC 工具链字段传递，无统一参数管理界面 |
| `build.toolchain.includes` Include 路径管理 | 骨架 | 同上 |
| `build.toolchain.libs` 链接库管理 | 骨架 | 同上 |
| `build.toolchain.flags` 编译选项管理 | 骨架 | 同上 |
| `build.advanced.compile_commands` 编译数据库 | 骨架 | 能读 `compile_commands.json`，不能生成（交给 CMake 的 `CMAKE_EXPORT_COMPILE_COMMANDS`） |
| `build.diagnostics.log` 构建日志保存 | 骨架 | 仅内存中的构建记录，无落盘按钮 |
| `build.diagnostics.commandline` 编译命令行查看 | 骨架 | 无逐文件命令行展示 |
| `build.toolchain.cross` 交叉编译工具链配置 | 声明 | 无 toolchain file 生成器 |
| `build.exec.remote` 远程构建 | 声明 | `catalog` 中状态即为 `planned` |
| `build.advanced.cache` 构建缓存 / CCache | 声明 | 无检测与启用逻辑 |

## 四、Clang 工具链集成（8 条：实现 6 / 骨架 2）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `clang.format.single` 单文件格式化走 clangd | 实现 | `LanguageServerClient` 的 `textDocument/formatting` |
| `clang.format.project` 项目级格式化 | 实现 | `BatchFormatter.cpp` 批量调用 `clang-format` 可执行文件 |
| `clang.tidy.realtime` clang-tidy 实时检查 | 实现 | 通过 clangd 的 `--tidy` 开关 |
| `clang.settings.tidy` 开关 clang-tidy | 实现 | 设置项 `lightcpp.clangCore.tidy.enable` |
| `clang.settings.style` 默认风格五选一 | 实现 | LLVM / Google / Chromium / Mozilla / WebKit，`SettingsDialog.cpp` |
| `clang.settings.path` 自定义 clangd / clang-tidy 路径 | 实现 | `ToolchainPaths.cpp` |
| `clang.discovery.scan` 扫描项目根及父目录配置 | 骨架 | 只向上查找 `.clang-format`；`.clang-tidy` 仅作为 clangd 参数透传，不解析 |
| `clang.discovery.apply` 自动应用规则 | 骨架 | 依赖 clangd 自身行为，IDE 无「已应用规则」反馈 |

## 五、调试器（34 条：实现 0 / 骨架 9 / 声明 25）

`DebuggerController.cpp`（906 行）是**非交互式调试外壳**：驱动 GDB / LLDB / cdb 的 MI 或批处理输出，解析 `*stopped`、`=breakpoint-*` 等事件，发出 `started / paused / resumed / stopped / logLine / targetOutput` 六个信号。**没有变量视图、调用栈视图、线程视图、寄存器视图、内存视图、反汇编视图**——一个都没有。

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `debug.bp.line` 普通断点 | 骨架 | `addBreakpoint(file, line)` 可用，断点列表无独立 UI |
| `debug.control.step_in` 单步进入 | 骨架 | 映射到后端命令 |
| `debug.control.step_over` 单步跳过 | 骨架 | 映射到后端命令 |
| `debug.control.step_out` 单步跳出 | 骨架 | 映射到后端命令 |
| `debug.control.continue` 继续运行 | 骨架 | `cont` / `continue` 命令 |
| `debug.control.stop` 停止 | 骨架 | 终止调试进程 |
| `debug.control.pause` 暂停 | 骨架 | 无 Abort 中断命令，仅靠后端停止事件 |
| `debug.log.window` 调试日志窗口 | 骨架 | 输出面板的 Debug 页签承载 |
| `debug.view.console` 控制台输入输出 | 骨架 | `targetOutput` 信号转发到输出面板 |
| `debug.bp.conditional` 条件断点 | 声明 | `DebuggerController` 内无 `condition` 字段 |
| `debug.bp.logpoint` 日志断点 | 声明 | **例外**：`plugins/gdb/GdbBreakpoints.cpp` 已实现 MI 命令生成，并有单测；但 IDE 层未接 |
| `debug.bp.hitcount` 忽略次数断点 | 声明 | 同上——规格层有、IDE 层无 |
| `debug.bp.temporary` 临时断点 | 声明 | 同上 |
| `debug.bp.function` 函数断点 | 声明 | 同上 |
| `debug.bp.address` 地址断点 | 声明 | 同上 |
| `debug.bp.memory` 内存断点 | 声明 | 无 watchpoint 支持 |
| `debug.view.locals` 局部变量 | 声明 | 无 |
| `debug.view.watch` 监视变量 | 声明 | 无 |
| `debug.view.evaluate` 表达式求值 | 声明 | 无 |
| `debug.view.callstack` 调用栈 | 声明 | 无 |
| `debug.view.threads` 线程列表 | 声明 | 无 |
| `debug.view.registers` 寄存器视图 | 声明 | 无 |
| `debug.view.memory` 内存视图 | 声明 | 无 |
| `debug.view.disassembly` 反汇编视图 | 声明 | 无 |
| `debug.attach.process` 进程附加 | 声明 | 无 attach 入口 |
| `debug.attach.core` core 文件加载 | 声明 | 无 |
| `debug.attach.remote` 远程调试 | 声明 | 无 |
| `debug.symbol.load` 符号加载 | 声明 | 依赖后端默认行为，IDE 无符号路径管理 |
| `debug.symbol.sourcemap` 源码映射 | 声明 | 无 |
| `debug.symbol.pretty` pretty-printer | 声明 | 无配置入口 |
| `debug.symbol.stl` STL 容器展开 | 声明 | 后端默认能力，IDE 无展开 UI |
| `debug.symbol.smartptr` 智能指针展开 | 声明 | 同上 |
| `debug.symbol.enum` 枚举显示 | 声明 | 同上 |
| `debug.symbol.natvis` natvis 可视化器 | 声明 | 无 |

> 这一域差距最大，也是最容易在验收时被误判为「已完成」的部分——34 条在 `catalog/features.json` 里全部标着 `required`，且都有归属插件。

## 六、代码智能（23 条：实现 10 / 骨架 5 / 声明 8）

主干是 clangd（LSP 客户端，`LanguageServerClient.cpp` 1455 行）＋ libclang 兜底补全（`LibClangCompleter.cpp`）。

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `intel.completion` 代码补全 | 实现 | `textDocument/completion` + `CompletionPopup` |
| `intel.diagnostics` 诊断错误 | 实现 | `textDocument/publishDiagnostics` 渲染到编辑器 |
| `intel.quickfix` 快速修复 | 实现 | `textDocument/codeAction` |
| `intel.hover` 悬停提示 | 实现 | LSP hover 响应处理 |
| `intel.signature` 函数签名提示 | 实现 | `textDocument/signatureHelp` |
| `intel.goto.definition` 转到定义 | 实现 | `definition` / `declaration` / `implementation` 三个请求 |
| `intel.find.references` 查找引用 | 实现 | `textDocument/references` + `LspLocationsDialog` |
| `intel.symbol.search` 符号搜索 | 实现 | `textDocument/documentSymbol` |
| `intel.format` 代码格式化 | 实现 | `textDocument/formatting` |
| `intel.nav.code` 代码导航 | 实现 | 定义 / 引用 / 实现跳转的组合 |
| `intel.rename` 重命名 | 骨架 | 请求已发，多文件改动应用不完整 |
| `intel.include.completion` Include 补全 | 骨架 | 依赖 clangd 内建，无独立补全源 |
| `intel.type.hint` 类型推导提示 | 骨架 | 仅在悬停文本中体现 |
| `intel.nav.outline` 代码大纲 | 骨架 | 用 `documentSymbol` 结果，无独立大纲面板 |
| `intel.nav.doc` 文档注释预览 | 骨架 | 悬停正文中包含注释 |
| `intel.include.sort` Include 排序 | 声明 | 无 `#include` 排序命令 |
| `intel.macro.expand` 宏展开 | 声明 | 无 |
| `intel.highlight.semantic` 语义高亮 | 声明 | 未消费 `textDocument/semanticTokens` |
| `intel.nav.call.hierarchy` 调用层级 | 声明 | 未发送 `callHierarchy/*` |
| `intel.nav.type.hierarchy` 类型层级 | 声明 | 未发送 `typeHierarchy/*` |
| `intel.nav.inheritance` 继承关系 | 声明 | 无 |
| `intel.nav.class` 类视图 | 声明 | 无 |
| `intel.nav.callgraph` 函数调用图 | 声明 | 无 |

## 七、静态分析与代码质量（13 条：实现 0 / 骨架 6 / 声明 7）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `analysis.compiler_warnings` 编译器警告分析 | 骨架 | `CompilerDiagnostics.cpp` 解析构建输出中的警告 |
| `analysis.style` 代码规范检查 | 骨架 | 经由 clang-tidy 通过 clangd 透出 |
| `analysis.unused` 未使用变量检查 | 骨架 | 依赖 clang-tidy 检查项，无独立面板 |
| `analysis.nullptr` 空指针检查 | 骨架 | 同上 |
| `analysis.bounds` 数组越界检查 | 骨架 | 同上 |
| `analysis.leak` 内存泄漏检查 | 骨架 | 同上（仅 clang-tidy 的静态检查项，非运行时检测） |
| `analysis.cppcheck` Cppcheck | 声明 | 全仓库无 `cppcheck` 引用 |
| `analysis.clang_sa` Clang Static Analyzer | 声明 | 无 `scan-build` 集成 |
| `analysis.pvs` PVS-Studio | 声明 | 无引用 |
| `analysis.coverity` Coverity | 声明 | 无引用 |
| `analysis.complexity` 复杂度分析 | 声明 | 无 |
| `analysis.coding_standard` 编码规范检查 | 声明 | 无规则集管理 |
| `analysis.security` 安全漏洞检查 | 声明 | 无 |

## 八、版本控制（26 条：实现 22 / 骨架 3 / 声明 1）

`GitClient.cpp` 负责异步执行与状态刷新；`GitBranchDialog`（标签页：分支、tag、remote、stash、子模块、worktree、冲突、签名与认证）与 `GitHistoryDialog`（提交列表 + diff 预览）是这些功能的图形入口，`GitInitWizard` 覆盖初始化和克隆。

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `git.status` 文件状态显示 | 实现 | `refreshStatus()` + `GitStatus.cpp` |
| `git.commit` commit | 实现 | 面板与菜单提交，支持按次 `-S` 签名 |
| `git.history.log` 查看历史 | 实现 | `GitHistoryDialog`：提交列表 + 选中提交的 stat/diff |
| `git.history.diff` 查看 diff | 实现 | 菜单项 `git diff` / `git diff --staged`；历史视图内查看提交 diff |
| `git.open` 打开仓库 | 实现 | 检测工作目录是否在仓库内，不在则提示初始化（Git 菜单的入口完整） |
| `git.stash` stash | 实现 | `GitBranchDialog` 的 Stash 页：push/pop/drop + 列表 |
| `git.fetch` fetch | 实现 | Remotes 页的 Fetch 按钮（`fetch --prune`） |
| `git.pull` pull | 实现 | Remotes 页的 Pull 按钮 |
| `git.push` push | 实现 | Remotes 页的 Push 按钮 |
| `git.branch.checkout` 切换分支 | 实现 | Branches 页的 Checkout（`git switch`） |
| `git.branch.create` 创建分支 | 实现 | Branches 页的 Create（`git switch -c`） |
| `git.clone` 克隆仓库 | 实现 | Git → Clone Repository 打开 `GitInitWizard` 的克隆流程 |
| `git.branch.manage` 分支管理 | 实现 | Branches 页：列表、切换、创建、删除、重命名、合并、rebase |
| `git.merge` 合并 | 实现 | Branches 页的 Merge into current；冲突页处理冲突 |
| `git.rebase` rebase | 实现 | Branches 页的 Rebase current onto |
| `git.cherry_pick` cherry-pick | 实现 | `GitHistoryDialog` 的 Cherry-pick 按钮 |
| `git.history.blame` 查看 blame | 骨架 | `Commands::blame` 与 `BlameLookup` 已实现，但无 blame 视图 |
| `git.conflict` 解决冲突 | 实现 | Conflicts 页：列表、Accept Ours/Theirs、打开文件、abort/continue |
| `git.submodule` 子模块支持 | 实现 | Submodules 页：列表、添加、初始化/更新、递归更新 |
| `git.worktree` worktree 支持 | 实现 | Worktrees 页：列表、添加、强制删除、在资源管理器中打开 |
| `git.tag` tag 管理 | 实现 | Tags 页：列表、创建、删除 |
| `git.remote` remote 管理 | 实现 | Remotes 页：列表、添加、改 URL、删除、fetch/pull/push |
| `git.inline` 行内修改标记 | 骨架 | `inlineDiff` / `alignSides` 已实现，但编辑器 gutter 尚未接入 |
| `git.commit.template` 提交模板 | 声明 | 仅 `-m` 提交；未读取 `commit.template` |
| `git.commit.gpg` GPG 签名 | 实现 | 提交面板的 “Sign commit (GPG)” 复选框 → `git commit -S` |
| `git.auth.ssh_https` SSH / HTTPS 认证 | 骨架 | Signing & Auth 页展示 git 的 credential/ssh 配置；认证仍交给系统 git |

## 九、终端与工具集成（15 条：实现 1 / 骨架 2 / 声明 12）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `tool.run` 运行程序 | 实现 | F5 / Run Project / Compile & Run |
| `tool.terminal` 内置终端 | 骨架 | `OutputPanel` 的终端通道 + `TerminalLaunch.cpp`（49 行）启动外部终端；**不是**真正的 PTY 终端。原文即标 `known-issue` |
| `tool.launch` 调试程序（插件） | 骨架 | 交给 `DebuggerController`，受第五节限制 |
| `tool.palette` 命令面板 | 声明 | 仓库内无 `CommandPalette` / `QuickOpen`，76 个菜单 action 无模糊搜索 |
| `tool.external` 外部工具配置 | 声明 | 无 |
| `tool.shell` Shell 集成 | 声明 | 无提示符解析、无命令历史同步 |
| `tool.pkg.vcpkg` vcpkg | 声明 | 全仓库无 `vcpkg` 引用 |
| `tool.pkg.conan` conan | 声明 | 无 `conan` 引用 |
| `tool.pkg.hunter` Hunter | 声明 | 无引用 |
| `tool.pkg.system` apt / brew / winget | 声明 | 无引用 |
| `tool.wsl` WSL 集成 | 声明 | `wsl` 纯清单插件 |
| `tool.serial` 串口终端 | 声明 | `serial-terminal` 纯清单插件 |
| `tool.log` 日志查看器 | 声明 | `log-viewer` 纯清单插件 |
| `tool.hex` Hex 查看器 | 声明 | `hex-viewer` 纯清单插件 |
| `tool.media` 图像 / 资源预览 | 声明 | `media-preview` 纯清单插件 |

## 十、测试（15 条：实现 0 / 骨架 0 / 声明 15）

**整个测试域零实现。** `test-core` 是纯清单插件，`gtest` / `catch2` / `boost-test` / `ctest` 四个适配器只声明 `testFramework` 贡献点，因此被 `host --require-native` 判为「缺少实现库」。IDE 内没有测试列表视图、没有运行入口、没有覆盖率展示。

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `test.unit.integration` 单元测试集成 | 声明 | 无 |
| `test.explorer` 测试列表视图 | 声明 | 无 |
| `test.run.single` 运行单个测试 | 声明 | 无 |
| `test.run.all` 运行全部测试 | 声明 | 无 |
| `test.failure.jump` 测试失败跳转 | 声明 | 无 |
| `test.output.parse` 测试输出解析 | 声明 | 无 |
| `test.timeout` 测试超时控制 | 声明 | 无 |
| `test.log` 测试日志 | 声明 | 无 |
| `test.rerun` 测试重跑 | 声明 | 无 |
| `test.coverage.report` 覆盖率统计 | 声明 | 无 |
| `test.coverage.gcov_lcov` gcov / lcov 集成 | 声明 | 无 |
| `test.fw.gtest` GoogleTest 适配 | 声明 | `gtest` 纯清单插件 |
| `test.fw.catch2` Catch2 适配 | 声明 | `catch2` 纯清单插件 |
| `test.fw.boost` Boost.Test 适配 | 声明 | `boost-test` 纯清单插件 |
| `test.fw.ctest` CTest 适配 | 声明 | `ctest` 纯清单插件 |

> 讽刺的是：LightCpp 自己的 633 个 CTest 用例跑得很好，但 IDE 并不提供「跑别人的测试」的能力。

## 十一、文档与帮助（11 条：实现 1 / 骨架 3 / 声明 7）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `doc.shortcuts` 快捷键帮助 | 实现 | 帮助菜单的快捷键列表 |
| `doc.inline` 代码提示文档 | 骨架 | 悬停注释 |
| `doc.api` API 文档浏览 | 骨架 | 只有注释解析的间接效果 |
| `doc.doxygen` Doxygen 注释解析 | 骨架 | 悬停按 Doxygen 风格排版，无独立解析器 |
| `doc.quickhelp` 快速帮助 | 声明 | 无符号速查面板 |
| `doc.stdlib` C/C++ 标准文档 | 声明 | 无离线文档集 |
| `doc.thirdparty` 第三方库文档 | 声明 | 无 |
| `doc.plugin` 插件文档 | 声明 | 无插件文档浏览页 |
| `doc.preview.markdown` Markdown 预览 | 声明 | `*.md` 能作为纯文本打开，无渲染预览 |
| `doc.preview.rst` reStructuredText 预览 | 声明 | 无 |
| `doc.preview.browser` 内置浏览器 | 声明 | 未链接 QtWebEngine，无内置浏览器 |

## 十二、Qt 生态（7 条：实现 0 / 骨架 0 / 声明 7）

| 功能 | 状态 | 说明 |
| --- | --- | --- |
| `qt.project` Qt 项目识别与 `.pro` / `.pri` 解析 | 声明 | `plugins/ide/QtCppPlugin/QtCppBackend.cpp`（421 行）能解析 `.pro`，但作为 Qt 插件编译、未接入 IDE 主流程 |
| `qt.qmake.build` 基于 qmake 构建 | 声明 | 仅有 `qmake` 字符串匹配，无完整构建链路；`qt-cpp-core` 是纯清单插件 |
| `qt.cmake.integration` Qt CMake 目标识别与构建 | 声明 | `qt-cmake` 是纯清单插件 |
| `lang.qml.highlight` QML 语法高亮 | 声明 | `qt-qml` 纯清单插件 |
| `lang.qml.diagnostics` QML 诊断与补全 | 声明 | 无 QML 语言服务 |
| `lang.ui.preview` `.ui` 文件预览 | 声明 | `qt-ui` 纯清单插件 |
| `lang.ui.resource` `.qrc` 资源预览 | 声明 | 无 |

## 复现方法

```bash
# 1. 哪些插件有原生实现、哪些只有清单
lightcpp-pm host                     # 表格：已激活 / 缺少实现库 / 纯清单
lightcpp-pm host --require-native    # 严格模式：缺原生库即 exit 1

# 2. 每个功能归属到哪个插件
lightcpp-pm coverage                 # 按功能集统计
lightcpp-pm info <plugin-id>         # 单个插件的贡献点与能力集

# 3. 代码侧证据
wc -l src/LightCppApp/Source/DebuggerController.cpp          # 906
grep -n "callHierarchy\|typeHierarchy" src/LightCppApp/Source/LanguageServerClient.cpp  # 无输出
grep -rl cppcheck src apps                                    # 无输出
grep -rn "CommandPalette" src                                 # 无输出
```

## 与其它文档的关系

- [FEATURES.md](FEATURES.md) —— 189 条功能的**清单视图**（归属、平台差异、状态字段），由 `lightcpp-pm docs` 自动生成，回答「这条归谁」。
- [PLAN-TRACEABILITY.md](PLAN-TRACEABILITY.md) —— 规划章节到**落地位置**的映射，回答「规划里每一节有没有人接」。
- 本文 —— 回答「接了之后，代码到底跑不跑得起来」。

三份文档刻意分工，任何一份都不能单独当作「已完成证明」。

## 到「lightcpp.1.md 全部完成」还差什么

`0.2.0` 的定位是「插件生态内核 + 可用的 C/C++ IDE」，不是 `lightcpp.1.md` 的完整实现。要宣称完成，至少还需要：

1. **调试器视图层**：变量 / 调用栈 / 线程 / 寄存器 / 内存 / 反汇编六张表 + 断点属性编辑（条件、忽略次数、临时、函数、地址、日志、内存）
2. **测试域从零到一**：`test-core` 原生实现 + GoogleTest / Catch2 / Boost.Test / CTest 四个适配器 + 覆盖率（gcov / lcov）
3. **Clang 静态分析三件套**：Cppcheck / scan-build / clang-tidy 汇总面板
4. **Git 分支视图与冲突解决**：分支树、三方合并编辑器、blame、行内 gutter
5. **QML / `.ui` / `.qrc` 与 Markdown / RST 预览**：需要引入 QtWebEngine 或自绘渲染器
6. **包管理器集成**：vcpkg / conan / Hunter / 系统包管理
7. **其余语言服务补齐**：语义高亮（semanticTokens）、调用层级、类型层级、宏展开、Include 排序

按当前代码量（`src/` + `apps/` 约 3.3 万行）估算，以上合计约为现有仓库的 1.5 倍工作量。
