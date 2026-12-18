# LightC++ 测评系统（OJ）插件可行性报告 · 问题清单

- 目标仓库：https://github.com/SuddenCast03405/LightCpp
- 核对基线：本地 `LightCpp/`，master 提交 `fbfa38a`（2026-12-18 20:54 +0800）
- 许可证：GPL-3.0
- 本文档由代码逐条核对生成，**不采信 `docs/plugin-api.md` 的接口清单**（原因见第 2 节）

---

## 1. 结论

| 目标 | 结论 | 一句话理由 |
|---|---|---|
| C++ 插件做完整 OJ | ✅ **可行**（需自建判题运行时） | 插件是进程内原生 dll，有完整 Qt 与 OS 权限；宿主只负责挂界面 |
| Lua 插件做完整 OJ | ❌ **不可行** | 缺文件 IO / 进程 / HTTP POST / UI 容器 / 模块加载五整类能力，外加 5 秒硬超时 |
| Lua 做"薄壳"（菜单 + 调外部 exe） | ❌ 也不行 | 唯一网络能力是 `tools.download`，逐个弹保存对话框且不给完成回调；且无法启动进程 |
| 内核侧插件（`core/`、`lightcpp-pm`） | ❌ 不能 | C ABI 只有 2 个函数指针：`registerContribution` / `log` |

统计：OJ 所需 13 类能力中，**C++ 可达成 9 类（其中 4 类需自建），宿主完全没有 4 类；Lua 只达成 1 类**。

---

## 2. 核对基线与文档不符（精简）

`docs/plugin-api.md` 声称 `IdeServices` 有 98 个虚函数、Lua 侧 94 个 `addFunction` / 10 个命名空间。**代码实际**：

```
Plugin.hpp         IdeServices = 30 个虚函数（13 个纯虚），Plugin 基类 5 个
LuaPluginHost.cpp  17 个 addFunction，6 个命名空间
                   ide / editor / ui / tools / commands / snippets
```

Lua 侧**全部**函数（`LuaPluginHost.cpp:301-407`）：

- `ide.log(...)`
- `ide.editor.*` → `activePath` `text` `setText` `insert` `gotoLine`
- `ide.ui.*` → `actionText` `setActionText` `menuTitle` `setMenuTitle` `notify`
- `ide.tools.*` → `directory` `download` `openExternal`
- `ide.commands.*` → `register` `registerShortcut`
- `ide.snippets.*` → `register`

文档里的 `ide.settings.*` / `ide.output.*` / `ide.view.*` / `ide.layout.*` / `ide.status.*` / `ide.ui.addMenu` / `ide.ui.setWidgetTexts` **一行都没有**。项目自带的 `plugins/ide/lua/zh-cn.lua:210` 就在用 `if type(ui.setWidgetTexts) ~= "function"` 做特性检测。

> 结论：照文档写插件会当场失败（读不存在的成员得到 `nil`，写则抛 Lua 错误）。一律以 `Plugin.hpp` 与 `LuaPluginHost.cpp` 为准。

---

## 3. 能力对照（精简表）

| # | OJ 必需能力 | C++ 插件 | Lua 插件 |
|---|---|---|---|
| 1 | 编译提交代码 | ⚠️ 间接（`ProjectBackend::buildSteps`）或自己 `QProcess` | ❌ 无进程 |
| 2 | 资源限制（CPU/内存/墙钟/输出） | ❌ 宿主无任何限制 API | ❌ |
| 3 | 喂 stdin / 收 stdout/stderr | ❌ `BuildStep` 无 stdin/超时/捕获 | ❌ |
| 4 | 读测试数据 | ⚠️ 无 `readFile`，靠 `QFile` 绕过 | ❌ IO 沙箱封死 |
| 5 | HTTP POST / 鉴权 | ⚠️ 只有 GET `downloadFile` | ❌ 只有 `tools.download` |
| 6 | 判定 AC/WA/TLE/MLE/RE/CE | ✅ | ✅ 纯逻辑（但拿不到数据） |
| 7 | 结果表格 / diff 展示 | ⚠️ 可做，但要改 CMake 且无范例 | ❌ 只有纯文本 notify |
| 8 | 后台跑 + 进度 + 取消 | ❌ 无原语 | ❌ |
| 9 | 当前项目路径 | ❌ 无 `projectPath()` | ❌ |
| 10 | 事件订阅 | ❌ 全库无订阅机制 | ❌ |
| 11 | 持久化配置 | ✅ `PluginStorage` + SettingsSchema | ❌ `ide.settings` 不存在 |
| 12 | 自有输出频道 | ❌ `openOutputChannel` 不存在 | ❌ |
| 13 | 不可信代码隔离 | ❌ 须自建外部进程 | ❌ 沙箱只限制脚本自己 |

---

## 4. C++ 插件的问题（精简）

### 4.1 必须自建的三件事

1. **判题运行时 / 资源限制** —— 宿主零支持。
   Windows：`CreateProcess` + Job Object（`ProcessMemoryLimit` / `PerProcessUserTimeLimit` / `ActiveProcessLimit=1` / `LimitKillOnJobClose`）+ 受限令牌或 AppContainer。
   Linux：`setrlimit` + cgroup v2 + `seccomp` + 单独 uid。
   **必须做**，否则等于让不可信代码在 IDE 的桌面会话里跑。
2. **HTTP 客户端** —— `downloadFile` 是 GET-only、无 header、无 body（`MainWindow.cpp:2811-2814`）。OJ 的 `POST /submit` 要自己写 `QNetworkAccessManager`（并给插件加 `Qt6::Network`）。
3. **线程与进度** —— `registerCommand` 回调是 `std::function<void()>`，跑在 UI 线程；所有判题必须自己开线程 + `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` 回主线程。

### 4.2 需要绕行的缺口（不阻塞，但加成本）

无 `readFile` / 无 `activeProjectPath` / 无 `openOutputChannel` / 无 `runProcess(spec, timeout)` / 无 `httpRequest` / 无事件订阅 / 无任务进度原语。

### 4.3 真实硬约束

1. **无热卸载**：`PluginManager.hpp:1-4` 明写 "deliberately no hot reload"；`unloadRegistered()` 只对 Lua 插件有效（`PluginManager.hpp:80`）。→ 迭代要每次重启 IDE。
2. **ABI 无稳定承诺**：IID 带版本（`/1.0` → `/1.1`，见 `LanguageSupport.hpp:125-135`），不匹配时**静默降级**而非报错。→ 必须与 IDE 版本绑定发布。
3. **GPL-3.0 传染**：`Q_DECLARE_INTERFACE` + 共享 vtable 意味着插件须 GPL-3.0 兼容。→ 后端要闭源只能做成"薄客户端 + 独立 worker 进程"。
4. **插件 = 完全信任**：无权限声明、无沙箱，任何插件可写任意路径、发任意请求。

---

## 5. Lua 插件的问题（精简）

| 卡点 | 后果 |
|---|---|
| **无进程创建**（`os` 只剩 time/clock/date；`io`/`package`/`debug` 从不打开；`load`/`loadfile`/`dofile`/`require` 置 nil，`LuaSandbox.cpp:136-176`） | 无法编译、无法运行提交代码 |
| **无文件读写**（`writeFile` 未绑定给 Lua；Lua 侧零文件函数） | 读不到测试数据，写不出临时源文件 |
| **无 HTTP 提交**（只有 `tools.download`，内部弹 `QFileDialog::getSaveFileName`，`done` 传 `nullptr`，`MainWindow.cpp:3131-3149`、`LuaPluginHost.cpp:360-369`） | 每文件一次人工确认，且无完成通知 |
| **5 秒硬超时**（每次受保护调用重置预算；`LuaSandbox.cpp:224-247`） | **最致命**：即使补了进程接口，多点判题循环也会被 `luaL_error` 杀掉。同步阻塞模型与预算模型根本冲突 |
| **无 UI 容器**（只有 `ui.notify`） | 结果表 / 用例 diff 无处展示 |
| **单文件限制**（`require` 被删） | 完整 OJ 必须写成几万行单文件，无法模块化 |
| **无事件** | 只能靠用户点菜单触发 |

> Lua 不是"少几个接口"，是缺一整个能力层：要补 5 类基础设施 + 改预算模型 + 开模块白名单。

---

## 6. 缺失接口清单（完整）

### P0 — C++ 也绕不开，Lua 缺了就零功能

```cpp
// 1. 宿主上下文
virtual QString     activeProjectPath() const;        // 现在只能靠 activeEditorPath() 猜
virtual QStringList workspaceFolders() const;
virtual QString     pluginConfigRoot() const;          // 见 7.3：现在插件无官方途径拿到

// 2. 读文件（IdeServices 只有写）
virtual bool        readFile(const QString& path, QByteArray* data, QString* error);
virtual QStringList listDirectory(const QString& path) const;

// 3. 带限制的进程执行 —— OJ 的心脏，宿主完全没有
struct ProcessRequest {
    QString     program;
    QStringList arguments;
    QString     workingDirectory;
    QByteArray  stdinData;
    int         timeoutMs        = 1000;
    qint64      memoryLimitBytes = 256ull << 20;
    qint64      outputLimitBytes = 16ull << 20;
    int         cpuTimeMs        = 1000;
};
struct ProcessResult {
    int        exitCode;
    bool       timedOut;
    bool       memoryExceeded;
    bool       crashed;
    QByteArray stdoutData, stderrData;
    qint64     wallMs;
};
virtual void runProcess(const QString& pluginName,
                        const ProcessRequest& request,
                        std::function<void(const ProcessResult&)> done) = 0;  // UI 线程回调

// 4. HTTP 全动词（现在是 GET-only 的 downloadFile）
struct HttpRequest  { QString method, url; QJsonObject headers; QByteArray body; int timeoutMs; };
struct HttpResponse { int status; QByteArray body; QString error; };
virtual void httpRequest(const HttpRequest&,
                         std::function<void(const HttpResponse&)> done) = 0;
```

### P1 — C++ 有绕行方案但成本高，Lua 完全不可替代

```cpp
// 5. 插件自有输出频道（doc §2.11 写了，代码没有）
virtual bool openOutputChannel(const QString& pluginName, const QString& id,
                               const QString& title);
virtual void appendOutput(const QString& pluginName, const QString& id,
                          const QString& text);
virtual void showOutputChannel(const QString& pluginName, const QString& id);
virtual void closeOutputChannel(const QString& pluginName, const QString& id);

// 6. 后台任务 + 进度 + 取消（现在只能自己开线程）
virtual quint64 runTask(const QString& pluginName, const QString& label,
                        std::function<void()> body);
virtual void    reportProgress(quint64 taskId, int percent, const QString& text);
virtual void    cancelTask(quint64 taskId);

// 7. 事件订阅（全库无任何订阅机制）
virtual void subscribe(const QString& pluginName, const QString& event,
                       std::function<void(const QJsonObject&)> handler);
// 事件名示例："file.saved" / "build.finished" / "project.opened" / "editor.changed"
virtual void unsubscribe(const QString& pluginName, const QString& event);
```

### P2 — 体验与生态

```cpp
virtual QString addTextPanel(const QString& pluginName, const QString& id,
                             const QString& title, const QString& text);
virtual bool    setTextPanelText(const QString& panelId, const QString& text);
virtual void    removePluginUi(const QString& pluginName);
virtual bool    setMenuBarOrder(const QStringList& ids);
virtual bool    setToolBarActionOrder(const QStringList& ids);
virtual void    showHtmlPanel(const QString& pluginName, const QString& title,
                              const QString& html);   // 宿主已有 openPluginPage，但没人能调
```

### Lua 侧最小可行接口集（8 项，缺一不可）

```lua
ide.fs.read(path)                            --> string|nil
ide.fs.write(path, text)                     --> boolean
ide.fs.list(dir)                             --> {names}
ide.process.run{ prog=, args={}, cwd=, stdin=,
                 timeoutMs=, memoryMb= }     --> {code, out, err, tle, mle, wallMs}
ide.process.runAsync{...}, function(result) end   -- 走事件循环，不计入 5s 预算
ide.net.request{ method=, url=, headers=, body= } --> {status, body}
ide.ui.panel(id, title)                      --> 可更新文本/表格的容器
ide.context.projectPath()                    --> string|nil
```

配套必须改的两处：

1. **预算模型**：给异步回调一条"不计时"的路径，否则判题循环永远过不去（`LuaSandbox.cpp:237-247`）。
2. **模块化**：给插件私有目录开一条受控的 `require` 白名单（现在 `require`/`load` 全 nil，`LuaSandbox.cpp:140-146`）。

---

## 7. 其他工程 / 合规 / 生态问题（完整）

### 7.1 构建侧

| 编号 | 问题 | 证据 | 影响 |
|---|---|---|---|
| B-1 | 插件模板只链 `Qt6::Core` + `Qt6::Gui`，**没有 Widgets、没有 Network** | `plugins/ide/CMakeLists.txt:47-52` | 想用 `SidebarPanelProvider` / `EditorProvider` 返回 QWidget 必须改构建；想发 HTTP 必须加 Network |
| B-2 | 缺 `lightcpp_add_widget_plugin()` 变体 | 同上，只有 `lightcpp_add_language_plugin` / `lightcpp_add_project_plugin` 两种 | 没有正式的"带界面插件"构建入口 |

### 7.2 SDK 侧

| 编号 | 问题 | 证据 | 影响 |
|---|---|---|---|
| S-1 | SDK 只安装 `Core / Text / Project / Plugin / Warnings`（+内核） | `cmake/LightCppSdk.cmake:17-46` | 独立构建的插件拿不到 `LightCppSettings`、`LightCppLua`、`LightCppWorkbench`、`LightCppTesting` |
| S-2 | `Q_DECLARE_INTERFACE` 的 IID 带版本，跨版本不兼容是**静默降级** | `LanguageSupport.hpp:125-135` | 插件与 IDE 版本必须绑死，否则表现为"功能无声消失"而不是报错 |

### 7.3 插件拿不到自己的存储根

`PluginStorage` 需要一个 `root` 参数（`PluginStorage.hpp:28-33`），而唯一能算出这个根的函数是 `LightCpp::Settings::SettingsStore::baseConfigDirectory()`（`LightCppSettings/Source/SettingsStore.cpp:128`）——**该库不在 SDK 安装列表里**（见 S-1）。`IdeServices` 也没有暴露配置目录。

→ 插件要么硬编码路径推断，要么自己再链一遍 `LightCppSettings`。**OJ 插件要缓存题目/提交历史，这是必踩的坑。**

### 7.4 扩展点有 header 无范例

`SidebarPanelProvider` / `SettingsPageProvider` / `EditorProvider` / `MenuBarProvider` / `StartupPageProvider` / `FileDialogProvider` 在 `plugins/` 下**零个官方实现**（全库 grep 无命中）。

宿主侧确实接线了（`MainWindow.cpp:3349-3390` 挂 side panel、`6761-6766` 挂 plugin editor），但整条路径没有经过真实插件验证，OJ 插件会是第一个吃螃蟹的。

### 7.5 文档腐化

- `docs/plugin-api.md` 整篇描述的是**不存在的接口**（见第 2 节），且第 0 节自己承认"唯一权威来源是代码"。
- `docs/README-PLUGIN-ECOSYSTEM.md:28` 描述内核 `host` 用 ctypes 调 `lightcpp_plugin_entry` —— 但该 C ABI 只有 2 个函数（`core/include/lightcpp/plugin_api.h:23-30`），做不了任何实质工作。

### 7.6 无热卸载 / 无沙箱 / 无权限模型

| 编号 | 问题 | 证据 |
|---|---|---|
| P-1 | C++ 插件常驻进程，禁用需重启 | `PluginManager.hpp:1-4`、`Plugin.hpp:4-7` |
| P-2 | 插件无权限声明、无沙箱，完全信任 | `Plugin.hpp:49-53` 注释即设计说明 |
| P-3 | 唯一的"沙箱"是 Lua 沙箱，且它限制的是**判题逻辑自己**（32 MiB / 2 亿指令 / 5 秒），对 OJ 是负资产 | `LuaSandbox.cpp` 全文 |

### 7.7 合规

**GPL-3.0**。OJ 若涉及闭源后端或商业题库，插件不能用 `Q_DECLARE_INTERFACE` 形态直接分发 —— 必须采用"薄客户端（GPL）+ 独立 worker 进程（另行授权）"的架构，让两者只通过管道/HTTP 通信。

---

## 8. 建议的落地架构（C++ 路线）

```
[LightC++]
  └─ JudgePlugin.dll  (GPL-3.0, QPluginLoader)
       ├─ EditorProvider        → 结果标签页（用例表 / diff / 时间内存曲线）
       ├─ SidebarPanelProvider  → 题目列表 + 提交历史
       ├─ SettingsPageProvider  → 服务器地址 / 编译器 / 限制参数
       ├─ 菜单命令              → 提交当前文件 / 跑样例 / 重新评测
       ├─ HTTP 客户端           → POST /submit, GET /result   (Qt6::Network)
       └─ QProcess ──► 外部 judge worker（独立进程，可闭源）
                          ├─ 编译：g++ -O2 -std=c++20 -static ...
                          ├─ 运行：Job Object / rlimit + cgroup，stdin/stdout 重定向
                          └─ 比对：wc / 浮点误差 / special judge
```

关键决定：**把"跑不可信代码"放在插件进程之外**。同时解决资源限制、GPL 传染、以及判题崩溃拖死 IDE 三个问题。

---

## 9. 证据索引

| 主题 | 文件:行 |
|---|---|
| `IdeServices` 30 个虚函数 | `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp:53-227` |
| 只写不读的文件 API | `Plugin.hpp:113-143` |
| GET-only 下载 | `src/LightCppApp/Source/MainWindow.cpp:2805-2837` |
| `openPluginPage` 实现 | `MainWindow.cpp:3090-3115` |
| `downloadTool` 弹保存框 | `MainWindow.cpp:3131-3149` |
| `toolsDirectory` | `MainWindow.cpp:2839-2845` |
| Lua 完整 API 注册 | `src/LightCppLua/Source/LuaPluginHost.cpp:297-409` |
| Lua `tools.download` 传 nullptr | `LuaPluginHost.cpp:360-369` |
| Lua 沙箱白名单 | `src/LightCppLua/Source/LuaSandbox.cpp:132-177` |
| 预算（指令/时间/hook） | `LuaSandbox.cpp:224-247` |
| 无热卸载 | `src/LightCppPlugin/Include/LightCpp/Plugin/PluginManager.hpp:1-4, 76-80` |
| 扩展点接口定义 | `src/LightCppPlugin/Include/LightCpp/Plugin/UiExtensions.hpp` |
| 扩展点宿主接线 | `MainWindow.cpp:3349-3390, 6761-6766` |
| `BuildStep` 无 timeout/stdin | `PluginTypes.hpp:17-22` |
| `ProjectBackend` | `Plugin/ProjectBackend.hpp` |
| `PluginStorage` 需 root | `Plugin/PluginStorage.hpp:28-33, 40-47` |
| `baseConfigDirectory` 归属 | `src/LightCppSettings/Source/SettingsStore.cpp:128` |
| SDK 安装列表 | `cmake/LightCppSdk.cmake:11-54` |
| 插件 CMake 链接项 | `plugins/ide/CMakeLists.txt:47-52` |
| 内核 C ABI（仅 2 函数） | `core/include/lightcpp/plugin_api.h:23-30` |
| 文档不符实例（特性检测） | `plugins/ide/lua/zh-cn.lua:210` |
| 插件目录解析 | `src/LightCppPlugin/Source/PluginPaths.cpp:41-59` |
