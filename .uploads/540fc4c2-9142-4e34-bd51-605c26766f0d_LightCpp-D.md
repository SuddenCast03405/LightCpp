## 缺陷总览

| 编号 | 级别 | 类别 | 摘要 |
|---|---|---|---|
| D1 | 严重 | LSP | 所有非 C++ 语言 LSP 被 clangd 劫持（实测打开 .py 启动 `/bin/clangd`） |
| D2 | 严重 | LSP | Python LSP 三重不一致：pyright / pyright / pylsp，且缺 `--stdio` |
| D3 | 高 | LSP | 7 个 SimpleLanguage 的 serverId 与 manifest `lsp.engine` 不一致 |
| D4 | 高 | LSP | `serverId="java"` 使 jdtls `-data` 工作区逻辑成为死代码 |
| D5 | 高 | LSP | initialize 能力声明严重不足，缺 `workspaceFolders`、`processId`、配置通知 |
| D6 | 中 | LSP | 未实现 hover、workspace/symbol 等常用 LSP 方法 |
| D7 | 中 | LSP | INI 插件在 GUI 中完全缺失（.ini 识别为 Plain Text） |
| D8 | 中 | LSP | 启动无文件时误报 "No clang language server is available" |
| D9 | 中 | LSP | 缺失语言服务器通知硬编码中文设置页标题 `"C/C++ 工具链"` |

> 另：Plugins 面板中 Boost.Test / Catch2 / ccls / Clang Core / CMake 显示 `0.1.0`，而对应 manifest 为 `0.2.0`；顶层 CMake 项目版本 `0.5.1`，`core/` 子项目输出 `0.2.0`，版本号存在漂移。

### D. 各语言插件的 LSP 完整性（最严重领域）

**D1 [严重] 非 C++ 语言 LSP 全部被 clangd 劫持**
- 复现：把 `pylsp / gopls / rust-analyzer / zls / jdtls / typescript-language-server / ...` 的桩程序置于 `PATH` 最前方并重启 IDE，逐一切换 `.py/.go/.rs/.zig/.java/.js/.ts/.json/.yaml/.css/.html/.ini`，桩程序日志**零调用**；打开 `sample.py` 时进程列表出现 `/bin/clangd`（父进程为 IDE），状态栏报 `Symbol list failed: invalid AST`。
- 根因：`MainWindow::configureLanguageServer()` 将 `context.toolPath` 设为 `languageServerToolPath(engine)`（即 clangd 路径 `/bin/clangd`），而 `PythonBackend::launch`、`GoBackend::launch`、`RustBackend::launch`、`ZigBackend::launch`、`SimpleLanguage::launch` 全部写成 `!context.toolPath.isEmpty() ? context.toolPath : findTool(自己的服务器)`。于是无论什么语言，最终启动的都是 clangd。
- 补充：`LanguageServerClient` 的输出通道固定写 "Clangd Output"，即使服务的是 Python/Go 文件。

**D2 [严重] Python LSP 三重不一致**
- `manifests/python/plugin.json`：`lsp.engine = "pyright"`、`executable = "pyright-langserver"`。
- `plugins/kernel/PythonPlugin/PythonPlugin.cpp`：注册 `"lsp": "pyright"`。
- `plugins/ide/PythonPlugin/PythonBackend.cpp`：`id() = "pylsp"`，`isAvailable()/launch()` 查找 `pylsp`，且 `launch()` 未设置 `out.arguments`（`PythonSpec::lspArguments()` 的 `{"--stdio"}` 未被使用）。
- `plugins/ide/LanguageBasics/python.cpp` 的 `SimpleLanguage` 描述符甚至没有 `serverProgram`。

**D3 [高] SimpleLanguage serverId 与 manifest 不一致**
| 语言 | manifest `lsp.engine` | IDE `serverId` | 实际 `serverProgram` |
|---|---|---|---|
| CSS | `vscode-css-language-server` | `css` | `vscode-css-language-server` |
| HTML | `vscode-html-language-server` | `html` | `vscode-html-language-server` |
| Java | `jdtls` | `java` | `jdtls` |
| JavaScript | `typescript-language-server-js` | `javascript` | `typescript-language-server` |
| JSON | `vscode-json-language-server` | `json` | `vscode-json-language-server` |
| TypeScript | `typescript-language-server-ts` | `typescript` | `typescript-language-server` |
| YAML | `yaml-language-server` | `yaml` | `yaml-language-server` |

**D4 [高] jdtls 工作区参数逻辑永不触发**
- `plugins/ide/LanguageBasics/SimpleLanguage.cpp:130`：`if (result.id == "jdtls" && !context.scratchDirectory.isEmpty())` 追加 `-data <jdtls-workspace>`。
- 但 `java.cpp` 设置 `d.serverId = "java"`，导致 `result.id` 恒为 `"java"`，该分支永远为 false；Eclipse JDT LS 缺少工作区目录参数。

**D5 [高] LSP initialize 能力声明不足**
- `LanguageServerClient.cpp:365-395` 仅声明 `textDocument.synchronization` 与 `textDocument.completion`，未声明 definition/declaration/implementation/references/documentSymbol/rename/codeAction/formatting/publishDiagnostics 等客户端实际会使用的能力；`processId: null`（应为真实 PID）；只给 `rootUri` 无 `workspaceFolders`；从不发送 `workspace/didChangeConfiguration`，修改设置后服务器配置不会更新。

**D6 [中] 缺失常见 LSP 方法**
- 已实现：`initialize/shutdown/exit`、`didOpen/didChange/didClose`、`completion`、`definition`、`declaration`、`implementation`、`references`、`signatureHelp`、`documentSymbol`、`rename`、`codeAction`、`formatting`、`publishDiagnostics`。
- 未实现：`textDocument/hover`、`workspace/symbol`、`rangeFormatting`、`documentHighlight`、`foldingRange`、`semanticTokens`、`inlayHint`。

**D7 [中] INI 语言支持在 GUI 中完全缺失**
- `manifests/ini/plugin.json` 声明 languages、syntaxHighlighters、compilers、lsp=`ini-language-server`、formatters、diagnosticsParsers，`plugins/kernel/IniPlugin/` 已编译部署 `libini.so`。
- 但 `plugins/ide/` 无对应语言插件，状态栏语言下拉无 INI；实测打开 `sample.ini` 显示 `Plain Text`、无语法高亮、无 LSP。

**D8 [中] 启动时的误导性 LSP 报错**
- 未打开文件时 `configureLanguageServer()` 使用 `path = "untitled"`，无插件认领，于是在 Clangd Output 打印 `No clang language server is available — completion and syntax checking stay off until it is installed` 与 `no language server is configured for this file`。实测 clangd 已安装且打开 .cpp 后正常启动，该提示属于误报。

**D9 [中] 硬编码中文设置页标题**
- `MainWindow.cpp:13227` 缺失服务器通知的 `Locate clangd...` 动作 payload 为 `QStringLiteral("C/C++ 工具链")`，英文界面下按此 title 定位设置页会失败。