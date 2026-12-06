# 架构说明

本文件描述 LightCpp 插件生态的结构与硬性规则。功能条目见 [FEATURES.md](FEATURES.md)，
组件清单见 [PLUGINS.md](PLUGINS.md)，与原始规划的对应关系见 [PLAN-TRACEABILITY.md](PLAN-TRACEABILITY.md)。

## 1. 分层与依赖方向

```
扩展包 (pack)                 ← 只声明依赖，无业务逻辑
    │
    ├── 语言层 (language)      clang-core / ccls / rust / go / python / zig / java<br/>    │                          html / css / javascript / typescript<br/>    │                          json / yaml / ini / qt-qml / qt-ui / asm
    ├── 框架层 (build-framework) build-core
    ├── 构建系统层 (build-system) cmake / meson / qmake / bazel / make / ninja
    │                            vs-project / devcpp / xcodebuild
    │                            compile-commands / custom-command
    ├── 调试器层 (debugger)     gdb / lldb / cdb / vs-debugger
    └── 工具层 (tooling)        git / terminal / test-* / docs-* / pkg-*
                │
                └──────────────┴── 核心层 (core)  cpp-base
```

依赖只允许自上而下，`lightcpp-pm validate` 通过不变量 `layerDependency` 强制：

| 约束 | 规则 ID |
| --- | --- |
| 每个 `build-system` 插件必须依赖 `build-core` 与 `cpp-base` | `build-system-depends-core` |
| 每个 `debugger` 插件必须依赖 `cpp-base` | `debugger-depends-base` |
| `devcpp` 必须依赖 `make` | `devcpp-requires-make` |
| `cmake` / `meson` 必须自动连带安装 `ninja` | `cmake-pulls-ninja` / `meson-pulls-ninja` |
| `cpp-extension-pack` 成员固定（含 ninja） | `cpp-pack-members` |
| `qt-pack` 成员固定 | `qt-pack-members` |
| `rust-pack` / `go-pack` / `python-pack` / `zig-pack` / `java-pack` 成员固定 | `rust-pack-members` / `go-pack-members` / `python-pack-members` / `zig-pack-members` / `java-pack-members` |
| clangd 与 ccls 属于同一互斥组 | `lsp-engine-exclusive` |

## 2. 核心层：只有 `cpp-base`

`cpp-base` 提供三件事，其他插件不得重复实现：

1. C/C++ 语法高亮；
2. 编译器接入（libclang / gcc / llvm / msvc 含 clang-cl）；
3. 调试底层能力 —— 仅当安装了调试器插件时才会激活。

它是硬依赖链的终点，`dependencies` 为空。

### 2.1 扩展点：清单声明什么，谁来实现

清单里的 `contributes` 只有在有代码实现它时才是真的。当前六个扩展点与实现者的对应关系：

| 扩展点 | 头文件 | 声明者 | 实现者 | 宿主降级行为 |
| --- | --- | --- | --- | --- |
| `ProjectBackend` | `Plugin/ProjectBackend.hpp` | `devcpp` / `vs-project` / `go` / `rust` / `python` / `zig` / `java` 等 | 各项目插件 | 该格式不算项目，Open Project 列不出它 |
| `SyntaxHighlighterProvider` | `Plugin/LanguageSupport.hpp` | `cpp-base`（`contributes.syntaxHighlighters`） | `CppBasePlugin` | 编辑器退回纯文本 |
| `DocumentFormatter` | `Plugin/LanguageSupport.hpp` | `clang-core`（`contributes.formatters`） | `ClangCorePlugin` | Format 动作报告"未安装格式化器" |
| `DiagnosticsParser` | `Plugin/LanguageSupport.hpp` | `cpp-base`（`contributes.diagnosticsParsers`） | `CppBasePlugin` | 构建日志不再产生 Problems 条目 |
| `LanguageServerProvider` | `Plugin/LanguageServer.hpp` | `clang-core` / `ccls`（`contributes.languageServers`） | `ClangCorePlugin` / `CclsPlugin` | 无语言服务器：无补全、跳转、实时诊断 |
| `DebuggerSupportProvider` | `Plugin/Debugger.hpp` | `gdb` / `lldb` / `cdb`（`contributes.debuggers`） | `GdbPlugin` / `LldbPlugin` / `CdbPlugin` | 无调试器：Start Debugging 报告"未找到调试器" |

一个插件可以同时实现多个扩展点（`cpp-base` 即高亮 + 诊断），加载时对每个实例分别做
`qobject_cast`，任一扩展点初始化失败会逐项回滚已登记的指针。

`ProjectBackend::descriptorPriority()` 决定同一目录下多个项目描述文件谁优先（大者胜，同分按文件名字母序）。
这张"格式优先级表"曾经硬编码在 IDE 里（`vcxproj > vcproj > dsw > dsp > dev`），
后果是 `dsw`/`dsp` 排在唯一有实现的 `dev` 之前，且 `dev` 在没有 Dev-C++ 插件时仍被判为项目。
现在由插件自己声明，IDE 不持有任何格式知识。


## 3. 语言层：clangd 与 ccls 共存但互斥

语言层不只服务 C/C++：`rust`、`go`、`python`、`zig`、`java`、`html`、`css`、
`javascript`、`typescript`、`json`、`yaml`、`ini` 是独立语言生态插件，各自提供
`languages` / `syntaxHighlighters` / `projectBackends` / `buildSystems` /
`languageServers` / `formatters` / `diagnosticsParsers` / `testFramework`，并分别以
`rust-analyzer`、`gopls`、`pyright`、`zls`、`jdtls`、`vscode-html-language-server`、
`vscode-css-language-server`、`typescript-language-server`、`vscode-json-language-server`、
`yaml-language-server`、`ini-language-server` 作为 LSP 引擎。它们只硬依赖
`build-core` 以复用构建调度，不依赖 `cpp-base` —— 这也是“语言层不强制 C/C++ 基础”的
边界示例。调试侧：Rust / Zig 复用 `lldb` / `gdb`（内存、寄存器、反汇编由这两个调试器
插件提供），Go 由 Delve、Python 由 debugpy、Java 由 JDI / jdb、JavaScript / TypeScript
由 js-debug 提供断点、变量与线程视图。

C/C++ 的两套 LSP 实现都声明 `contributes.lsp.exclusiveGroup = "cpp-lsp"`：

| 插件 | engine | 可执行文件 |
| --- | --- | --- |
| `clang-core` | `clangd` | `clangd`（可配置路径） |
| `ccls` | `ccls` | `ccls` |

- 安装层面：二者可以同时存在于 `cpp-extension-pack` 中，互不影响。
- 运行层面：同一项目只启用一个引擎，`lightcpp.lsp.engine`（clangd / ccls）由宿主设置提供。
- 工具层面：`lightcpp-pm resolve` 会打印 `互斥组 cpp-lsp … 运行时仅启用其一`；`lightcpp-pm engines` 可单独查看。

### 3.1 LSP 的边界：宿主留协议，插件给配置

把 `LanguageServerClient` 整体搬进插件是行不通的：它持有长生命周期进程、负责 JSON-RPC 分帧、
文档同步与请求簿记，这些都是**与具体 server 无关**的代码，插件若自己实现，接口会膨胀成一个
套接字 API。所以边界划在"协议 vs 策略"：

| 关注点 | 归属 |
| --- | --- |
| JSON-RPC 分帧、initialize 握手、didOpen/didChange、请求 id 簿记、进程生命周期 | IDE（`LanguageServerClient`） |
| 启动哪个可执行文件、命令行参数、`initializationOptions`、编译数据库怎么传 | 插件（`LanguageServerProvider::launch()`） |

`LanguageServerContext` 是宿主交给插件的**数据**：项目根、当前文件、用户配置的路径、找到的
compile_commands.json 目录、工具链头文件参数、可写临时目录、该引擎的设置段。插件不重新发现
这些，也不返回命令行片段以外的任何东西。

由此得到两个直接结果：

1. **禁用 `clang-core` 就没有 C/C++ 语言服务器**——不是退回 IDE 内的副本，而是真的没有引擎；
2. **clangd 与 ccls 是两个插件、一个接口**，`languageServerFor(path, preferredEngine)` 对用户
   点名的 engine 原样返回（哪怕它没装，宿主据此如实报"找不到"）；没有偏好时先看 `isAvailable()`，
   再比 `priority()`——两个引擎同权，否则"装了 clangd 没装 ccls"的机器会一致地选中 ccls。
   首选引擎的 launch 无效时，宿主用空偏好再问一次，拿到的是确实可用的那个引擎，
   而不是让语法检查静默失效。

`LanguageServerClient::sendInitialize()` 由 `QProcess::started` 触发而非在 `start()` 里直接写入：
`sendJsonRpc()` 只接受 Running 状态的进程，而 `start()` 返回时状态仍是 Starting——握手请求会被
丢弃，server 永远等不到 initialize。

### 3.2 格式化策略（clang-core 专属）

| 场景 | 实现 |
| --- | --- |
| 单文件格式化 | 先发 clangd 的 `textDocument/formatting`；服务器未运行、文档未打开或返回空编辑时，回退到独立 `clang-format` |
| 多文件 / 项目级格式化 | 调用独立 `clang-format` 可执行文件批量处理 |

回退是必要的而不是防御性代码：`clangd` 可能编译时未链接 clang-format 库，此时它对
`textDocument/formatting` 返回空数组，与"文件已经格式化"无法区分。宿主只在 clang-format
确实可用时回退，否则报"已是格式化状态"，避免为一次成功的格式化弹出"找不到可执行文件"。

配置发现：打开项目时扫描项目根目录及其父目录的 `.clang-format` 与 `.clang-tidy`
（`ClangConfigDiscovery`，最近者胜、允许三者来自不同层级）；存在 `.clang-format` 时不再传
`--fallback-style=<预设>`，因为项目文件本来就优先。发现结果写入语言服务器日志，例如
`clang-format: /proj/.clang-format`——"自动应用"因此是可核对的，而不是只能相信的承诺。

设置页「Language services」是五项开关加一个风格下拉，避免把 IDE 做成编译器前端配置器：

| 设置键 | 设置页文案 | 作用点 |
| --- | --- | --- |
| `languageService.clangd.enabledByDefault` | Enable clangd by default for C/C++ files | 宿主：启动时是否开启语法检查 |
| `languageService.clangd.completion` | Completion | 宿主：是否把补全请求发给服务器 |
| `languageService.clangd.diagnostics` | Diagnostics | 宿主：是否把 publishDiagnostics 显示到 Problems |
| `languageService.clangd.indexing` | Navigation (go to definition) | 宿主：是否发 definition / references 请求 |
| `languageService.clangd.tidy` | clang-tidy live checks | 插件：`true` 时把 `--clang-tidy` 而不是 `--clang-tidy=false` 交给 clangd（默认关，重启服务器生效） |
| `languageService.clangd.fallbackStyle` | Clangd fallback style | 插件：无 `.clang-format` 时的 `--fallback-style=` |

`lightcpp.clangCore.executable.clangTidy` 仍留在清单里，但实时检查用的是 clangd 编译进的
clang-tidy 库，不需要独立可执行文件；"用独立 clang-tidy 做整项目静态分析"尚未实现，
因此设置页没有这一项。

### 3.3 调试器的边界：宿主留会话，插件给调试器

调试和 LSP 是同一个形状的问题。`DebuggerController` 持有 QProcess、MI / 经典控制台命令、
输出解析、断点簿记——这些与具体调试器无关，950 行代码搬进插件只会得到一个更宽的接口。
真正属于"某个调试器"的知识只有三件：叫什么、怎么识别、怎么启动。

| 关注点 | 归属 |
| --- | --- |
| 会话进程、MI 命令、输出解析、断点增删、方言选择（MI / 经典控制台） | IDE（`DebuggerController`） |
| 有哪些调试器（gdb / lldb / cdb）、可执行文件名、启动参数 | 插件（`DebuggerSupportProvider`，一个调试器一个插件） |

`DebuggerProfile` 只描述**前缀参数**（gdb 的 `--interpreter=mi2 --quiet`、cdb 的 `-lines`），
被调试程序路径始终由宿主追加，插件不需要知道在调试谁。`resolveExecutable()` 先查宿主给出的
目录（kit 的 bin、已配置 clangd 的目录、IDE 自身目录、MSVC 的 SDK Debuggers），再查 PATH。

三个调试器各是一个插件（`gdb` / `lldb` / `cdb`），正因为它们不是同一件事：宿主要给
MSVC kit 找 cdb、给 MinGW kit 找 gdb，而用户可以只装其中一个。`cpp-base` 的
`contributes.debugSupport` 只声明"这些插件依赖本插件"，不提供任何 profile——把三家塞进
`cpp-base` 会让"禁用 gdb 插件"变得没有意义。

结果同样是可验证的：三个插件都不加载时 `PluginManager::debuggerProfiles()` 为空，
`resolveDebuggerPath()` 返回空，Start Debugging 直接报"未找到调试器"。
探测逻辑里不再保留 `gdb` / `lldb` / `cdb` 字面量，只剩"MSVC kit 必须是 cdb"这一条业务规则。
`DebuggerController::backendForPath()` 仍按文件名选择方言（MI / 经典控制台）——那决定的是解析器，
不是去哪里找可执行文件，属于协议层。

#### 3.3.1 检查能力：第三个边界

"能起调试器、能下断点"和"能读出变量的值"是两件事。前者只要一个进程和一把命令，后者要求
**知道某个调试器怎么拼命令、怎么解析回答**——而这正是插件该知道的事。于是同一条原则再用一次：

| 关注点 | 归属 |
| --- | --- |
| 会话进程、一问一答的时序、超时、请求覆盖、状态标志 | IDE（`DebugInspector`） |
| 问局部变量 / 寄存器 / 栈 / 线程 / 求值 / 内存 / 反汇编用哪条命令，回答怎么解析成值 | 插件（`DebuggerInspectorProvider` + `DebuggerDialect`） |
| 四张表怎么显示、用户点了哪一行 | IDE（`DebugView`） |

`DebuggerDialect` 的每个方法都有默认实现（返回空表示"做不到"），所以 gdb 只实现它擅长的
MI 命令、cdb 只实现控制台命令、lldb 用它的经典控制台——一个调试器插件可以不实现检查，
此时面板明确说"这个调试器没有检查方言"，而不是显示一张空表。

**一问一答怎么配对。** MI 的输出是异步流水：`=library-loaded`、`~"..."`、`*stopped` 会随时插入。
`DebugInspector` 在每批命令前先发一行 `echo ##lightcpp-inspect-<n>##`，标记之后到提示符之间
的输出就是这一问的回答。这里踩过两个真实缺陷，都由真实 gdb 的端到端测试抓出来：

- **标记会被回显两次。** gdb 把 `echo X` 回显成 `&"echo X"`，又把结果打印成 `~"X"` 和裸的 `X`。
  只认"第一次看到标记"会把后来的裸标记当成"别人更新的标记"，于是每个请求都错误地报
  "the debugger answered a newer request first"。修法是按**本次请求的完整标记文本**识别，
  出现几次都算自己。
- **一批命令必须一条一条发。** gdb 为每条命令各回一个提示符，若一次性写入整批，就无法把
  "一个回答"和"一条命令"对上，而第二轮取值正是靠这个对应关系把展开结果写回正确的名字。

**聚合值需要第二轮。** `-stack-list-variables --simple-values` 对 `std::string` / `std::vector` /
结构体只给名字和类型、不给值。方言的 `fullValuesCommands()` 对这些行再发一次
`-data-evaluate-expression "<name>"`，宿主把结果写回对应槽位。没有这一轮，面板上就是
`<aggregate>`——这正是端到端测试断言的那两行。

`DebugView` 之所以是独立控件而不是 Output 通道的多几行：Output 是**流水**（滚动、追加、
最新一行有意思），检查是**表格**（每次停下重写同一批行，有意思的是光标下那一格）。
把局部变量当文本打印，十步之后就没人读得下去了。

#### 3.3.2 执行控制、附加与日志：三家方言的一次压力测试

`pause`、`attach`、`interrupt` 是同一类问题——**同一个意图，三家调试器三种拼法**——所以它们
都走 `DebuggerDialect`，宿主只负责「什么时候问」：

| 动作 | gdb | lldb | cdb |
| --- | --- | --- | --- |
| 中断运行中的目标 | `-exec-interrupt`（**需先 `-gdb-set mi-async on`**） | `process interrupt` | `Break` |
| 附加到进程 | `-interpreter-exec console "attach <pid>"` | `process attach --pid <pid>` | `.attach <pid>` |
| 加载 core | `file` + `core-file`（顺序不可换） | `process attach --core` | `.opendump` |
| 远程 | `-target-select remote host:port` | `gdb-remote host:port` | `.remote tcp:...` |

`mi-async` 那一条是实测出来的，不是查来的：gdb 15.1 在默认同步模式下，目标运行时写入的
`-exec-interrupt` **完全不产生任何 MI 记录**（命令排在 `-exec-run` 后面）；开启 mi-async 后目标
收到 SIGINT 并停下。因此它必须放在启动批次里，而不是随着中断一起发。

**core 文件不发 `*stopped`。** 同样是实测：gdb 加载 core 后只打印
`~"Core was generated by ..."` 加一个 `^done`。控制器据此判定"已停在 post-mortem"，否则面板
会一直显示"运行中"——而进程其实已经死了。

**一个被修掉的显示缺陷。** `handleLine()` 曾经把同一行发两次：原始 MI 记录（`~"..."`）和
解包后的文本。日志看起来正常，但 `DebugInspector` 把两种都收进应答，于是内存转储每行重复
一次、反汇编带着 `~"..."` 包装。修复是**在源头分开两条信号**：`rawLine()` 只给日志窗口，
`logLine()` 只给语义解析。这也让 `formatMemoryDump()` 需要同时接受包装形态和裸制表符形态。

### 3.4 测试域的边界：宿主留执行器，插件给框架方言

测试和调试是同构的问题，边界也照抄：**一个进程、一个超时、一棵树**是宿主的，
**怎么列举、怎么只跑一个、怎么读回结果**是插件的。

| 动作 | gtest | Catch2 | Boost.Test | CTest |
| --- | --- | --- | --- | --- |
| 列举 | `<bin> --gtest_list_tests` | `<bin> --list-tests` | `<bin> --list_content` | `ctest -N` |
| 只跑一个 | `--gtest_filter=<Suite.Case>` | 位置参数 `<name>` | `--run_test=<Suite/Case>` | `-R '^<name>$'` |
| 过滤语法 | 通配（`.` 分隔） | 测试名 / 标签表达式 | `/` 分隔的路径 | **正则**（需转义并锚定） |
| 结果形态 | `[ RUN ]/[ OK ]/[ FAILED ]` + `file:line: Failure` | 三条 `---` 之间的块 + `file:line: FAILED:` | `Entering/Leaving` + `file(line): error: in "路径"` | `N/M Test #K: 名称 ...***Failed 0.01 sec` |

宿主侧（`TestController` + `TestExplorer` + `Tests` 菜单）负责：一次只跑一个进程、
stdout/stderr 合并按到达顺序、超时后 `kill()`（`terminate()` 对卡在 syscall 的子进程无效）、
输出上限 8 MB、逐行流式进日志、双击失败行跳到 `file:line`、覆盖率汇总行。
插件侧（`TestFrameworkProvider`）只回答上面那张表。

解析接口收的不是字符串而是 `TestRunOutput{text, exitCode, timedOut, crashed}`：一个连
`[ RUN ]` 都没来得及打印就被信号杀掉的二进制，只能靠退出状态判定，光看文本会把它读成"零个用例"。

四条实测得来的规则，都写在对应适配器的注释里：

* **gtest 的收尾复述没有 `(N ms)`。** 结尾会再打一遍 `[  FAILED  ] Suite.Case`，只按方括号
  匹配就会把每个失败记两次；判据是那对括号里的耗时。
* **Catch2 的用例名夹在两条 `---` 之间。** 按"规则行之后的第一行是名字"来读，会在失败用例
  上把 `file:line: FAILED:` 当成名字——所以必须前后各看一行。
* **CTest 用点号填充。** 名字和结论之间那串 `....` 不属于任何字段，名字本身也可能以点结尾，
  因此结论是从行尾往前匹配的；`-R` 是正则，`Math[a].Adds` 必须转义并加 `^...$`，否则会选中
  `Matha`。
* **Boost.Test 默认只打印错误。** 不加 `--log_level=test_suite` 就没有 `Entering/Leaving`，
  通过的用例对解析器完全不可见——一个"全绿"的报告其实什么都没读到。

覆盖率（`test.coverage.*`）走另一个扩展点 `CoverageProvider`，`test-core` 实现 lcov `.info`
与 gcov `.gcov` 两种格式：`DA:line,count` 与 `count:line:source`，`-` 是"不是代码"（不计入
分母），`#####`/`=====` 是"是代码但没执行"（计入分母、记为未覆盖）。真实 gcov 输出
（`g++ --coverage` 跑一个小程序）读数 `2/3 = 66.7%`，与 `gcov` 自己打印的
`Lines executed:66.67% of 3` 一致。

本机验证：加载 4 个适配器，gtest 对 IDE 自己的测试二进制列出 **233** 个用例并成功跑通一个；
ctest 对 `/tmp/b2` 列出 **669** 个测试并用 `-R` 跑通一个；一个故意失败的小程序被读成
`ProbeMath.Divides Failed at fail_test.cpp:9`。

在真实界面上把这条链路走了一遍（Xvfb 里跑 IDE，`--gtest_filter` 全跑）：树按套件分组列出
233 条，状态列逐例落成 `Passed 410 ms` 这样的值，日志区保留 gtest 原始输出，汇总行读作
`232 passed, 1 skipped — 5.69 s`。gtest 自己的复述 `[  PASSED  ] 232 tests.` 与
`[  SKIPPED ] 1 test, listed below:` 都留在了日志里，但没有被当成用例。

走查中撞到三个只在真实运行里才暴露的问题，都已修掉并补了回归：

* **面板状态被写到了别处。** `tests/framework` 等三项原先走 `QSettings`，落在
  `~/.config/LightCpp`；而 IDE 的其余配置（`preferences.json`/`kits.json`/`session.json`）
  都在**便携目录** `<exe>/config`，输出面板第一行也这么印。两处并存的结果是手改配置永远读不到。
  现改为同目录的 `tests.json`，并在 `SettingsStore` 里登记 `"type": "tests"`——否则配置目录的
  `*.json` 全量扫描每启动一次就报一条 `unknown document type`。
* **"恢复"变成了"清空"。** 逐个调用 setter 恢复时，`setCurrentFramework()` 触发了
  `setupChanged`，持久化回调随即把**尚未恢复**的执行路径（空串）写回文件；两行之后才
  `setExecutable()` 填入真值，但那时已不再落盘。于是路径只能活过一次启动。现在收敛为
  `TestExplorer::restoreSetup()`：期间不发信号，结束时只发一次完整状态。
* **`Tests` 菜单没有键盘入口。** `&Tests` 与 `&Tools` 都想占 `Alt+T`，而 Tools 先创建，
  于是 `Alt+T` 永远开到 Tools。其它菜单的助记符已占 F/E/P/T/D/V/G/H，`S` 空着，遂改为
  `Te&sts`（`Alt+S`）。顺带一提：Xvfb 下没有合成器时弹出菜单会渲染成黑块，这是截图伪影，
  不影响功能——就是靠状态栏那行 `Ask the test binary for its list of cases` 确认菜单确实开对了。


## 4. 框架层：能力由 `build-core` 定义，行为由构建系统插件提供
`build-core` 独占 28 条构建功能（项目模型、构建配置、工具链参数、执行、诊断、高级特性）。
具体构建系统插件只声明"我能构建什么"（`contributes.buildSystems`）与文件关联，
不重复声明这些能力 —— 这样新增构建系统时不需要复制 28 条功能描述。

例外是**离群能力**：`compile-commands` 与 `custom-command` 以"无构建系统"方式工作，
它们仍然依赖 `build-core` 以复用任务调度与输出解析。

### 4.1 所有项目格式一律走 `ProjectBackend`（含 CMake）

CMake 曾经是 IDE 里唯一的特例：`MainWindow` 自持一个 `CMakeProject` 成员，在六处按
`projectKind_ == CMake` 分支，并直接拼 cmake/make 命令行。后果是"通用"项目路径只有插件在走，
而用户最常用的格式走另一条路，两条路逐渐分叉（配置步骤只有 CMake 有、输出解析只有插件有）。

现在 CMake 由 `cmake` 插件的 `CMakeProjectPlugin` 提供 `ProjectBackend` 实现：

| 关注点 | 归属 |
| --- | --- |
| 构建树布局、configure/build 命令行、可执行文件解析 | `cmake` 插件 |
| 工具链（编译器 / make）、构建配置、运行产物 | IDE（与格式无关） |
| "这个目录是不是项目"、"哪个描述文件优先" | 已加载的插件 |

`ProjectKind` 因此收敛为 `None | Plugin`：IDE 不再区分具体格式。禁用 `cmake` 插件后，
CMakeLists.txt 目录等同普通目录 —— 与禁用其他格式插件的行为一致。
`LightCppProject` 里的 `CMakeProject` 仍保留为参数与布局库，只被插件使用；
IDE 可执行文件不再包含 `CMakeProject.hpp`。

## 5. 调试器层的平台边界

| 插件 | 后端 | 平台 | 典型工具链 |
| --- | --- | --- | --- |
| `gdb` | GDB | linux, win32 | GCC / MinGW |
| `lldb` | LLDB | linux, darwin, win32 | Clang / LLVM |
| `cdb` | CDB / WinDbg | win32 | MSVC / MSBuild |
| `vs-debugger` | Visual Studio Debugger | win32 | MSVC / Visual Studio |

能力差异通过功能条目的 `plugins` / `except` 表达：pretty-printer、STL 容器展开、智能指针展开只归 GDB / LLDB；
natvis 可视化器只归 CDB / VS Debugger；日志断点在 CDB 与 VS Debugger 上不提供。
这样"功能目录"既不会假装人人都有，也不会因为个别平台缺失而整体缺项。

推荐组合由扩展包承担：

- `gnu-pack` = `cpp-base` + `make` + `gdb`
- `llvm-pack` = `cpp-base` + `clang-core` + `make` + `lldb`
- `msvc-pack` = `cpp-base` + `vs-project` + `cdb` + `vs-debugger`

## 6. 扩展包：零逻辑，只声明依赖

扩展包 `kind = "pack"`，Schema 层面禁止 `contributes` 与 `capabilitySets`，校验器另有 `E017` / `E018` / `E019` 兜底：

| 扩展包 | 成员 |
| --- | --- |
| `cpp-extension-pack` | cpp-base, clang-core, ccls, build-core, cmake, make, meson, bazel, ninja, compile-commands, custom-command, asm |
| `gnu-pack` | cpp-base, make, gdb |
| `llvm-pack` | cpp-base, clang-core, make, lldb |
| `msvc-pack` | cpp-base, vs-project, cdb, vs-debugger |
| `qt-pack` | qt-cpp-core, qt-cmake, qt-qml, qt-ui |
| `rust-pack` | rust, lldb, git, terminal |
| `go-pack` | go, git, terminal |
| `python-pack` | python, git, terminal |
| `zig-pack` | zig, lldb, git, terminal |
| `java-pack` | java, git, terminal |
| `web-pack` | html, css, javascript, typescript, git, terminal |
| `config-pack` | json, yaml, ini, git, terminal |

**Qt 生态刻意不进入 `cpp-extension-pack`**：Qt 相关插件按规划属于"特定生态插件"，需用户按需手动安装。

## 7. 依赖的三个等级

| 等级 | 字段 | 语义 | 例子 |
| --- | --- | --- | --- |
| 硬依赖 | `dependencies` | 缺失则无法安装，解析时自动补齐 | `cmake` → `build-core` |
| 自动连带 | `recommends[].autoInstall = true` | 随插件一并安装，`resolve` 会带入并标注 | `cmake` → `ninja` |
| 建议安装 | `recommends[].autoInstall = false` | 仅提示，不自动安装 | `vs-debugger` → `vs-project` |

## 8. 状态标记

功能条目支持三种状态，`coverage` 命令按域统计：

- `required`：v0.1 验收范围内，必须至少有一个归属插件（否则 `E023`）；
- `planned`：规划中但明确暂不支持（远程构建），不参与验收；
- `known-issue`：已有归属但当前不可用（内置终端），需在 `note` 里写明兜底方案。

## 9. 校验规则索引

| 代码 | 含义 |
| --- | --- |
| `E001`–`E009` | 字段完整性、字段类型（对象/数组写错会被规整并报出）、ID 与目录一致、kind/layer/platform 取值、版本格式 |
| `E010`–`E015` | 依赖不存在、版本不满足、约束非法、依赖扩展包、推荐目标非法、autoInstall 缺 reason |
| `E016` | 引用未定义的功能集 |
| `E017`–`E019` | 扩展包声明 contributes / 无成员 / 声明 capabilitySets |
| `E020` | 依赖环 |
| `E021`–`E023` | 功能集无人使用、功能归属插件不存在、必需功能无归属 |
| `E024`–`E025` | 互斥组成员不足、engine 重名 |
| `E026` | 插件清单出现未知字段（多为拼写错误） |
| `E027` | `description` 少于 8 个字符 |
| `E028` | 层级成员越界（`core` 只能是 `cpp-base`，`build-framework` 只能是 `build-core`） |
| `E029`–`E032` | 功能集 id 重复、未知功能域、空功能集、`except` 指向不存在的插件 |
| `E100`–`E105` | 规划不变量未满足（依赖 / 自动安装 / 扩展包成员 / 层级依赖 / 互斥组） |
