# 插件 API 参考（IDE 侧）

> **先分清两套"插件 API"，它们没有一行代码共用：**
>
> | | IDE 侧（本文档） | 内核侧（`core/`） |
> | --- | --- | --- |
> | 接口 | `LightCpp::Plugin::Plugin`（C++ 抽象类）+ `IdeServices`（白名单虚接口） | **C ABI**：`lightcpp_plugin_entry()` + `LightCppApi` 的 2 个函数指针 |
> | 加载 | `QPluginLoader`（dll）+ 沙箱 Lua 宿主 | `dlopen` / `LoadLibrary` + 清单驱动 |
> | 文档 | **本文档** + `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp` | [PLUGIN-AUTHORING.md](PLUGIN-AUTHORING.md) + [ARCHITECTURE.md](ARCHITECTURE.md) |
>
> `docs/PLUGIN-AUTHORING.md` 讲的是**内核的插件清单**（`manifests/*/plugin.json` 的字段、
> 版本约束、校验规则），**不是**这里说的 `ide.*` API。

---

## 0.5.1 新增接口（本节以 0.5.1 代码为准）

### 窗口透明度、Surface 材质与主题 Token

```cpp
// 宿主窗口透明度（0.2–1.0；默认 1.0）
[[nodiscard]] virtual double windowOpacity() const { return 1.0; }
virtual void setWindowOpacity(double opacity) { (void)opacity; }

// 分区域 Surface 样式（背景图 / 透明度 / 模糊等）
[[nodiscard]] virtual SurfaceRoleStyle surfaceStyle(SurfaceRole role) const;
virtual void setSurfaceStyle(SurfaceRole role, const SurfaceRoleStyle& style);

// 当前主题语义 Token
[[nodiscard]] virtual QString themeToken(const QString& key) const;
[[nodiscard]] virtual QJsonObject themeTokens() const { return {}; }
virtual void repaintSurface(SurfaceRole role) { (void)role; }
```

Lua 侧对应新增（位于 `ide.ui` 命名空间，均参与卸载回滚）：

- `ide.ui.windowOpacity()` / `ide.ui.setWindowOpacity(opacity)`
- `ide.ui.surfaceStyle(role)` / `ide.ui.setSurfaceStyle(role, style)`
- `ide.ui.themeToken(key)` / `ide.ui.themeTokens()`
- `ide.ui.repaintSurface(role)`

宿主同时新增两个事件：`theme.changed` 与 `surface.backgroundChanged`（均在 `MainWindow.cpp` 中发出）。

> **提示**：当前 `LuaPluginHost.cpp` 共包含 16 个 `beginNamespace` 块（顶层 `ide` + 15 个子命名空间：`editor` / `fs` / `context` / `ui` / `output` / `task` / `event` / `net` / `process` / `tools` / `commands` / `snippets` / `settings` / `storage` / `sandbox`），共计 93 处 `addFunction`/`addCFunction` 注册；`IdeServices` 共 69 个业务虚函数（含析构 70 个，其中 13 个纯虚）。

---

## 0.5 新增接口（本节以 0.5.0 代码为准）

### C++ `IdeServices` 新增

```cpp
// 插件自己的输出通道（首次使用时出现在输出区下拉列表末尾）
void appendOutput(const QString& channel, const QString& text);
void clearOutput(const QString& channel);

// 状态栏后台任务：进度条 + Cancel 按钮；id <= 0 表示宿主没有任务 UI
int beginTask(const QString& pluginName, const QString& title,
              std::function<void()> onCancel = {});
void reportTaskProgress(int taskId, int percent, const QString& message = {});
void finishTask(int taskId, bool success = true, const QString& message = {});
bool isTaskCancelled(int taskId) const;

// 宿主事件；订阅未知事件返回 0
int subscribe(const QString& pluginName, const QString& event,
              std::function<void(const QJsonObject&)> callback);
void unsubscribe(int subscriptionId);

// 宿主托管的右侧面板（HTML 内容），panelId 相同即更新同一页
void showPluginPanel(const QString& pluginName, const QString& panelId,
                     const QString& title, const QString& html);
void closePluginPanel(const QString& pluginName, const QString& panelId);
```

宿主当前发出的事件：`file.saved` / `file.opened` / `file.closed`（`{path}`）、
`project.opened`（`{path, descriptor}`）、`build.finished`
（`{success, exitCode, executable}`）、`run.finished`（`{exitCode, crashed}`）、
`editor.activeChanged`（`{path}`）。所有回调都在 UI 线程执行，不得阻塞。

### Lua 新增

```lua
ide.output.append(channel, text)
ide.output.clear(channel)

ide.task.begin(title, callbackOrNil)   --> id（0 表示宿主无任务 UI）
ide.task.progress(id, percent, message)
ide.task.finish(id, success, message)
ide.task.isCancelled(id)               --> boolean

ide.event.on(name, function(payload) end) --> subscriptionId
ide.event.off(subscriptionId)

ide.net.request(url, function(status, body, error) end)        -- GET
ide.net.post(url, body, function(status, body, error) end)     -- POST
ide.process.run(program, {args}, function(exitCode, stdout, stderr, error) end)

ide.ui.showPanel(id, title, html)
ide.ui.closePanel(id)

require("helper")        -- 仅解析插件自身目录内的 <插件目录>/helper.lua
require("lib.util")      -- 点号换成目录分隔符：<插件目录>/lib/util.lua
```

`ide.net.*` 需要 `network` 声明，`ide.process.run` 需要 `process.execute` 声明；
宿主逐调用检查并拒绝未声明的请求。回调仍受沙箱指令数/时间预算约束，
插件卸载后尚未返回的异步回调会变成空操作。

### SDK

`cmake --install` 现在同时安装 `LightCpp::Settings` 目标与
`LightCpp/Plugin`、`LightCpp/Settings` 头文件，独立编译的插件可直接链接配置模型。
`QPluginLoader` 加载失败时会报出二进制实际的接口 IID 与宿主期望的 IID，
不再只给一句“不是 LightC++ 插件”。

### 仍然存在的限制

- 这是“清单声明 + 宿主中介”的警告机制，不是安全边界：原生 C++ 插件仍可直接
  使用 `QFile` / `QProcess` 绕过清单。
- Lua 沙箱在宿主进程内运行，资源上限只防死循环和内存膨胀；真正的安全隔离
  需要把不可信插件放进独立 worker 进程，目前尚未实现。

---

## 0.4 新增接口（本节以 0.4.0 代码为准）

这一节保留 0.4.0 新增能力的原始记录；当前 0.5.1 新增接口见顶部 §0.5.1，下面旧章节的快照数字以实时 `Plugin.hpp` / `LuaPluginHost.cpp` 为准。

### 权限声明

插件在 C++ `metadata.json` 或 Lua 文件头声明：

```json
"permissions": ["filesystem.read", "filesystem.write", "process.execute", "network"]
```

```lua
-- lightcpp.permissions: filesystem.read, process.execute, network
```

- `filesystem.read` / `filesystem.write` / `process.execute` 属于外部文件或程序访问：
  首次加载/启用时逐条警告，用户拒绝则不加载；批准结果按“相对路径#版本”持久化，
  插件升级后重新询问。
- `network` 只声明、不触发安装警告；宿主 `httpRequest()` 会检查它。
- Lua 的 `ide.fs.*` 按声明逐调用拦截；未声明时返回空值或 `false` 并写入插件日志。
- 这是“声明 + 宿主中介”的警告机制，不是沙箱：原生 C++ 插件仍可直接使用
  `QFile` / `QProcess`，需要强隔离时应把不可信代码放到独立 worker 进程。

### C++ `IdeServices` 新增

```cpp
// 编辑器状态
bool isActiveEditorModified() const;
bool saveActiveEditor(QString* error);

// 文件读取 / 目录
bool readFile(const QString& path, QByteArray* data, QString* error);
QStringList listDirectory(const QString& path) const;

// 项目上下文
QString activeProjectPath() const;
QStringList workspaceFolders() const;
QString pluginConfigRoot() const;   // 与 PluginStorage 的 root 参数一致

// 外部程序（需 process.execute）
void runProcess(const QString& pluginName, const ProcessRequest& request,
                std::function<void(const ProcessResult&)> done);

// HTTP（需 network；只允许 http/https）
void httpRequest(const QString& pluginName, const HttpRequest& request,
                 std::function<void(const HttpResponse&)> done);
```

`ProcessRequest` / `ProcessResult` / `HttpRequest` / `HttpResponse` 定义在
`LightCpp/Plugin/Plugin.hpp`。回调都在 UI 线程执行；超时、重定向和响应体上限由宿主统一处理。

### 编辑器外壳扩展

`LightCpp/Plugin/UiExtensions.hpp` 新增：

- `EditorTopBarProvider`：在编辑器列顶部、标签栏之上（零边距）返回一个控件，
  可放插件自己的菜单栏、按钮和状态行。
- `StatusBarProvider`：向 IDE 状态栏左侧或右侧放置插件控件。
- `MenuBarActionProvider`：向主菜单栏添加纯按钮（非下拉菜单）。

需要真实控件的插件用 `lightcpp_add_widget_plugin()` 构建（已链接 Widgets + Network）。

### Lua 新增

```lua
ide.editor.isModified()      --> boolean
ide.editor.save()            --> boolean
ide.fs.read(path)            --> string（失败为空串）
ide.fs.write(path, text)     --> boolean
ide.fs.exists(path)          --> boolean
ide.fs.list(dir)             --> {names}
ide.context.projectPath()    --> string|""
```

`ide.fs.read/write/exists/list` 需要 `filesystem.read` / `filesystem.write` 声明；
`ide.context.*` 不需要额外权限。

---

## 0. 快照与时效性（**先读这一段**）

撰写本文档时（**2026-12-07 10:30 UTC+8**），`Plugin.hpp` / `LuaPluginHost.cpp` /
`MainWindow.cpp` / `LuaPluginHostTests.cpp` 的**结构级 UI 与数据视图**刚刚补齐
（`ide.ui.addMenu` / `addMenuItem` / `addToolBarAction` / `addTextPanel` /
`addDialogText`、`ide.view.*`，以及 `restoreActionIcon` / `removeWidgetTexts`
两个 Lua 绑定），所以下面所有清单和数字仍是**快照**。

**唯一权威来源是代码。重新生成清单：**

```sh
# IdeServices 全部虚函数（带行号）
grep -nE '^\s*(\[\[nodiscard\]\]\s*)?virtual ' \
    src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp

# 其中纯虚（= 0）的
grep -nE 'virtual .*= 0;' src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp

# Lua 侧实际注册的函数名（按注册顺序）
grep -o '\.addFunction("[a-zA-Z]*"' src/LightCppLua/Source/LuaPluginHost.cpp

# Lua 侧命名空间
grep -o 'beginNamespace("[a-z]*")' src/LightCppLua/Source/LuaPluginHost.cpp

# 哪些函数注册成了 lua_CFunction（而不是 LuaBridge lambda）
grep -n 'static_cast<lua_CFunction>' src/LightCppLua/Source/LuaPluginHost.cpp
```

**快照数字**：`IdeServices` **98 个虚函数**（其中 **13 个纯虚**）、
`MainWindow.hpp` **102 个 `override`**、`LuaPluginHost.cpp` **94 个 `addFunction`**、
`LuaPluginHostTests.cpp` **49 个 `TEST`**、`MainWindow.cpp` **13498 行**、
Lua 命名空间 **10 个**（`ide` / `editor` / `ui` / `output` / `settings` / `layout` /
`status` / `view` / `commands` / `snippets`）。

> **2026-12-07 复核**：上面的数字已按当前代码重新生成，并补入三组新能力 ——
> 结构级 UI（§2.14）、数据视图（§2.15 / §3.11）、以及更精确的回滚（§4.4）。
> `setWidgetTexts` 不再是"未提供的特性"：它在 §2.13 已实现，语言包第 216 行
> 也真实调用了它；旧文档里的"特性检测跳过"只作为旧版本 IDE 的兼容路径保留。

---

## 1. 插件的两种形态

| | C++ 插件 | Lua 脚本插件 |
| --- | --- | --- |
| 形态 | dll / so / dylib，实现 `Plugin`（可选再实现 `ProjectBackend`） | `plugins/lua/*.lua`，定义全局 `plugin` 表 |
| 加载 | `PluginManager::loadSharedPlugins()`，`QPluginLoader`，启动时一次 | `LuaPluginHost::loadPluginsFromDirectory()`，每个脚本一个独立沙箱 `lua_State` |
| 接口标识 | `Q_DECLARE_INTERFACE(LightCpp::Plugin::Plugin, "org.lightcpp.Plugin/1.0")` | 无（同一个 `Plugin` 接口，适配器是 `LuaPlugin`） |
| 元数据 | `metadata.json`（`name` / `version` / `publisher` / `description`）；publisher 从 `QPluginLoader::metaData().MetaData.publisher` 读 | `plugin.name` / `plugin.version` / `plugin.publisher`（缺省 = 文件名 stem / `"0.0"` / 空） |
| 生命周期 | `initialize(services)` → … → `shutdown()` | 加载时**立即执行整个脚本**（`ide` 从这时起可用）→ `initialize()` 跑 `plugin.onInit()` → `shutdown()` 跑 `plugin.onShutdown()` |
| **热卸载** | ✘ **不支持。** dll 留在进程里，禁用要重启 | ✔ `PluginManager::unloadRegistered(source)`：跑 `onShutdown` → `restoreUiTexts()` → 关 `lua_State` → 从注册表移除 |
| 撤销能力 | ✘（没有卸载，也就没有回滚） | ✔（`UiTextUndo`，见第 4 节） |
| 能实现 `ProjectBackend` | ✔（`qobject_cast` 跨插件边界可用） | ✘（`PluginManager::registerPlugin()` 的注释明确说动态注册的插件永不带 backend） |
| 沙箱 | 无（就是进程内原生代码） | ✔（内存上限 / 指令预算 / 时间预算 / 标准库白名单，见第 5 节） |

**关键差异**：C++ 插件**没有热卸载**，所以它对 IDE 做的任何改动都**不会**被撤销 ——
禁用一个 C++ 插件只是"下次启动不加载它"，本次运行期间它的改动会一直留着。
`MainWindow::onPluginDisable()` 会区分这两种情况，日志分别是
`Plugin disabled (unloaded)` 和 `Plugin disabled — takes effect after a restart`。

---

## 2. `IdeServices` 全部虚函数

`IdeServices` 是**白名单**：`Plugin.hpp` 里这段注释说明了设计意图：

> The IDE's face towards plugins. Implemented by MainWindow; every method here is a
> whitelisted capability — plugins can do exactly this and nothing else. The interface
> grows with the IDE; new capabilities are added here, never by reaching into the
> window's internals.

`MainWindow` 同时继承 `QMainWindow` 和 `IdeServices`，是**唯一**实现。

**16 个纯虚（`= 0`）** —— 任何 host / stub 都必须实现：
`log`、`activeEditorPath`、`editorText`、`setEditorText`、`insertAtCursor`、`gotoLine`、
`actionIds`、`actionText`、`setActionText`、`menuIds`、`menuTitle`、`setMenuTitle`、
`registerCommand`、`Plugin::~Plugin` / `name` / `version` / `initialize` / `shutdown`
（后 5 个属于 `Plugin` 基类，不属于 `IdeServices`）。

**其余全部带默认 no-op 实现** —— 这是刻意的，理由写在 `removePluginCommands` 的注释里：
*"The default does nothing, so simple hosts and test stubs stay unaffected."*
把新能力写成 `= 0` 会让 `LuaPluginHostTests.cpp` 里所有 stub host 立刻编译不过。

### 2.1 logging

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `void log(const QString& message)` **纯虚** | 往 Plugins 输出通道追加一行。实现：`outputPanel_->appendPluginOutput(message)` | — |

### 2.2 活动编辑器（editor）

全部针对**当前活动标签页的 `CodeEditor`**；没有活动编辑器时全部退化为空操作。

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QString activeEditorPath() const` **纯虚** | 活动标签页的文件路径；未命名缓冲区返回空串 | 空串 = "未命名"，不是"没有编辑器" |
| `QString editorText() const` **纯虚** | 活动编辑器的**全文**（`toPlainText()`） | 大文件上很贵；不是选区 |
| `void setEditorText(const QString&)` **纯虚** | 替换全文（`setPlainText()`），标记缓冲区为已修改 | 无撤销日志（`UiTextUndo` 不记这个）—— 插件卸载不会还原编辑器内容 |
| `void insertAtCursor(const QString&)` **纯虚** | 在光标处插入，不移动光标 | 同上，无撤销日志。注意 `insertAtCursor` 也是 `ide.snippets` 的落点 |
| `void gotoLine(int line)` **纯虚** | 跳到 `line`（**0-based**）。实现用 `document()->findBlockByNumber(line)` | 行号无效时**静默返回**（`block.isValid()` 为假）。0-based 容易和 Lua 侧的 1-based 习惯搞混 |

### 2.3 UI 定制：action / menu

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QStringList actionIds() const` **纯虚** | 所有 `objectName` 非空的 `QAction`（`findChildren<QAction*>()`） | **是运行时枚举，不是静态表**：包含 65 个内置 id（`createActions()` 末尾的 `actionNames` 哈希表）+ 插件注册的命令（`pluginCommand.<plugin>.<id>`）+ 各个面板/对话框里带 objectName 的 action。所以数量会随 UI 状态变化 |
| `QString actionText(id) const` **纯虚** | 该 action 的 `text()`；未知 id 返回空串 | 空串同时意味着"未知 id"和"文本真的是空" |
| `void setActionText(id, text)` **纯虚** | 设 `text()` **和 `iconText()`**（工具栏 TextBesideIcon 模式会显示 iconText，必须一起改） | 未知 id → 写一条日志 `Plugin: no action named <id>`，不报错 |
| `QStringList menuIds() const` **纯虚** | 所有 `objectName` 非空的 `QMenu` | 内置 11 个：`menuFile` / `menuEdit` / `menuView` / `menuProject` / `menuDebug` / `menuGit` / `menuTools` / `menuExternalTools` / `menuFolding` / `menuHelp` / `menuPlugins`（后者懒创建） |
| `QString menuTitle(id) const` **纯虚** | 该菜单的 `title()`；未知 id 返回空串 | |
| `void setMenuTitle(id, title)` **纯虚** | 设 `title()` | 未知 id → 日志 |
| `void setActionIcon(id, iconFile)` | 从路径设图标。空路径 → 清空图标。读不到的文件 → 日志 + **保持原图标不变** | **第一次改之前 host 会快照原 `QIcon`**（`pluginIconSnapshot_`）。`QIcon` 无法从路径反推，所以撤销只能靠这个快照 |
| `void restoreActionIcon(id)` | 把 host 快照里那个 `QIcon` 放回去，并**从快照表里删掉** | 只对"曾被插件改过"的 id 有效；没改过则静默返回。`removePluginCommands()` 删 action 时会顺手清掉对应快照（否则永远不会被 restore，泄漏） |
| `void setActionVisible(id, visible)` | 显示/隐藏一个 action，**或者一个菜单**（菜单的 objectName 在 `QMenu` 上，不在拥有它的 action 上，所以两个都要查） | 未知 id → 日志。**隐藏不是删除**：id 仍然可寻址，之后 `setActionVisible(id, true)` 能把同一个条目找回来 |
| `QString actionShortcut(id) const` | 该 action 的键位，`QKeySequence::PortableText` 形式（`"Ctrl+S"` / `"F5"`）；没有键位或未知 id → 空串 | |
| `void setActionShortcut(id, sequence)` | 重新绑键。空 `sequence` = 解除绑定 | **判据不是 `QKeySequence::isEmpty()`**：`QKeySequence("nonsense")` 和 `QKeySequence("Ctrl+")` 都**不是** empty（`count() == 1`），但序列化回来是空串 —— 用 `isEmpty()` 当守卫会让"重绑成功但一个键都没绑上"静默通过。实现要求 **round-trip 回非空文本**，否则拒绝并写日志。**与别的 action 撞键不拒绝**：Qt 按焦点裁决歧义快捷键，IDE 没有更好的答案 |
| `QString actionToolTip(id) const` | 该 action 的 `toolTip()`；未知 id → 空串 | |
| `void setActionToolTip(id, text)` | 设 `toolTip()` | **空串不会清空提示**：`QAction` 把空 tooltip 当"未设置"，会用 action 自己的文字重新生成（**去掉助记符 `&`，且不追加快捷键**）。所以清空提示得到的是 IDE 自己生成的提示，而不是没有提示 —— 读回来才知道用户看到什么 |

### 2.4 appearance（主题 / 字体 / 纸墨）

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QHash<QString,QColor> syntaxColors() const` | 完整的语法配色表，角色 → 颜色。角色就是 `CppSyntaxHighlighter::colorRoles()`，当前 **8 个**：`keyword` / `type` / `string` / `comment` / `preprocessor` / `number` / `function` / `todo` | **永远返回完整表**（`syntaxColors_` 为空时返回 `defaultColors()`）。注释说明了原因：返回空表会让插件侧"快照→改→还原"的把戏变成 no-op，因为还原一张空表什么都不会发生。`Plugin.hpp` 头注释说"Empty when the host has no editor open"，但 `MainWindow` 的实现总是返回完整表 —— **头注释与实现不一致，以实现为准** |
| `void setSyntaxColors(const QHash<QString,QColor>&)` | 给所有打开的编辑器重新上色。**未知角色名被忽略**（不是致命），无效颜色也被忽略 | 白名单就是当前表自身的 key 集合（`syntaxColors_` 以内置表起步，所以它兼作白名单）。为更新的 IDE 写的插件仍能加载，多余角色被丢弃而不会永久堆积 |
| `QString editorFontFamily() const` | 当前字体族 | 空串 = 内置默认 |
| `double editorFontPointSize() const` | 当前字号（pt） | **0 = 内置默认**。实现里 `editorFont_.family().isEmpty() ? 0.0 : pointSizeF()` —— 因为空 `QFont` 的 `pointSizeF()` 会报 -1 |
| `void setEditorFont(family, pointSize)` | 给所有打开的编辑器设字体 | **空族 或 `pointSize <= 0` = 回到内置默认**（不是"保持不变"）。会设 `QFont::Monospace` style hint |
| `QColor editorBackground() const` | 编辑器背景 | 无效 `QColor` = 插件没碰过，此时返回**编辑器实际显示的颜色**（没有编辑器则 `palette().color(QPalette::Base)`） |
| `QColor editorForeground() const` | 编辑器前景 | 同上，回退 `palette().color(QPalette::Text)` |
| `void setEditorColors(bg, fg)` | 设纸墨色 | **无效颜色 = 那一半不动**；两个都无效 = 什么都不会发生（这也是插件"撤销自己设置"的方式） |

### 2.5 panels（面板显隐）

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QStringList panelIds() const` | 可寻址的面板 id。**动态**：所有 `sideTabs_` 里 objectName 非空的页面（前缀 `side.`）+ `"output"` + `"classes"`（`classBrowserDock_` 存在时） | **不要硬编码 id 列表** —— 调试面板是首次使用才创建的，所以脚本跑在它之前时 `panelIds()` 里没有它。未知 id 被 setter **忽略**（不致命） |
| `bool panelVisible(id) const` | 当前可见性 | 侧栏页的判定是 `sideTabs_->isVisible() && sideTabs_->isTabVisible(i)` —— **栏本身关着时，页也算隐藏**，即使页自己的 flag 还开着。未知 id 返回 `false`（不是报错） |
| `void setPanelVisible(id, visible)` | 显示/隐藏 | 显示一个侧栏页时，**如果栏本身是关的会顺带把栏打开**（否则调用会"成功"但屏幕上什么都不会变）。未知 id → 日志。**隐藏不是删除**：widget 和状态都留着 |

### 2.6 layout（分割器 / 页签位置）

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QStringList layoutIds() const` | 可寻址的分割器：`"main"`（侧栏 \| 编辑器）、`"outer"`（main \| 输出面板），存在才列出 | 未知 id 被 setter 忽略 |
| `QList<int> layoutSizes(id) const` | 各 pane 的像素尺寸，顺序同 `QSplitter::sizes()` | 未知 id → 空列表 |
| `void setLayoutSizes(id, const QList<int>&)` | 设 pane 尺寸 | **列表长度必须正好等于 pane 数，且无负数** —— 短列表会被 Qt 静默重排成插件没要求的样子，所以 host 拒绝而不是照做。**尺寸只反映"此刻"**：用户之后拖动手柄会覆盖它；想要持久布局，插件应该写进自己的设置 |
| `QString sidePanelTabPosition() const` | 侧栏页签位置：`"west"`（默认）/ `"north"` / `"south"` / `"east"` | `sideTabs_` 不存在时返回空串 |
| `void setSidePanelTabPosition(position)` | 设页签位置 | 未知字符串 → 日志 + 不变 |

### 2.13 dialog text（对话框文本映射）

| 虚函数 | 语义 |
| --- | --- |
| `setWidgetTexts(pluginName, texts)` | 提交 `{ 英文原文 → 译文 }`。**对话框是打开时才在槽函数里栈上构造的**，插件加载时它还不存在，所以映射存在 host 里，等下次构造对话框时套用。空 map 或含受保护键 `"(built-in default)"` → 整次拒绝（那是 `fontSpecOf()` 用来做值比较的，翻了会把假字体名写进配置） |
| `removeWidgetTexts(pluginName)` | 卸载时撤回映射。幂等。**已打开对话框上的文本不还原** —— 对话框是模态的，它开着时用户无法触发卸载 |

**应用规则**：只处理此刻控件树里已有的控件（`QLabel` / `QGroupBox` / `QAbstractButton` / `QComboBox` 表项 / `QTableWidget` 表头 / 窗口标题）。按 key 精确匹配，所以动态文本（kit 名、路径、生成的列表项）不会被误伤。多个插件翻译同一 key 时**后提交的赢**，卸载后回落到前一个。**每个新建对话框只应用一次** —— key 是英文原文，应用后文本已变，同一控件树上再应用一次就匹配不上了。

### 2.12 menu bar / tool bar order（菜单栏与工具栏顺序）

| 虚函数 | 语义 |
| --- | --- |
| `menuBarIds()` | **只在菜单栏上**的顶级菜单，按栏内顺序。**不含嵌套子菜单**（`menuFolding` / `menuExternalTools`），那是 `menuIds()` 的范围。host 懒创建的菜单（Plugins 菜单在第一次注册命令时才出现）在出现前不在列表里 |
| `setMenuBarOrder(ids)` | 点名的 id 按给定顺序排到最前，**没点名的保持原有相对顺序排在后面**。任何一个 id 未知或重复 → **整次调用作废，什么都不动**（半个重排会留下双方都没要的状态） |
| `toolBarActionIds()` | 主工具栏上**有 objectName 的 action**，按栏内顺序。分隔符和 host 自己的控件（弹性占位、kit 与构建配置下拉框）没有 id，不列出、不可重排 |
| `setToolBarActionOrder(ids)` | 契约同上。**分隔符与宿主控件不动** —— 可重排的 action 被重新填进它们原本占据的槽位 |

**为什么不能直接用 `menuIds()`**：`menuIds()` 走的是 `findChildren<QMenu*>()`，会把嵌套子菜单一起列出来，而子菜单不在栏上、无法重排。混用两者会让插件拿到一个"能读不能写"的 id。

**工具栏重排为什么不用"逐槽插到占用者前面"**：把一个动作插进某个槽位会挤走后面槽位仍要引用的占用者，两个条目互换会得到反序。实现是先摘出全部可重排项（只留下不许动的条目），再按"该槽位原本后面跟着哪个固定条目"作锚点插回。

### 2.7 status bar（状态栏）

内置项 id：**`"file"`**（左侧可伸展）、**`"language"`**、**`"cursor"`**、**`"git"`**、
**`"eol"`**、**`"encoding"`**（后 5 个在右侧 permanent 侧；`"eol"` / `"encoding"` 是
`QComboBox`，其余是 `QLabel`）。

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `bool statusBarVisible() const` | 状态栏本身是否显示 | |
| `void setStatusBarVisible(bool)` | 显示/隐藏整条状态栏 | 隐藏只是回收那一行，**各项状态都留着** |
| `QString statusMessage() const` | 当前瞬时消息（`QStatusBar::currentMessage()`） | **空串通常意味着"已超时过期"，不是"从没设过"** |
| `void showStatusMessage(text, timeoutMs)` | 显示 `timeoutMs` 毫秒；**0 = 一直显示**到 `clearStatusMessage()` 或下一条消息 | **和 IDE 自己的命令共用同一行**：新的覆盖旧的，**不排队** |
| `void clearStatusMessage()` | 清空瞬时消息 | |
| `QStringList statusItemIds() const` | 全部可寻址项 id（内置 + 插件加的），**已排序** | **`"git"` 只在有仓库时才列出**（`gitSlotInserted_`），否则插件会"显示"一个不在栏里的东西 |
| `QString statusItemText(id) const` | 该项文本 | 对下拉框返回 `currentText()`（只读） |
| `void setStatusItemText(id, text)` | 设该项文本 | **只对 `QLabel` 生效**。`"eol"` / `"encoding"` 是下拉框，代表用户的选择，host **拒绝**写入并写日志 —— 覆盖它是在跟用户刚做的选择打架 |
| `bool statusItemVisible(id) const` | 该项是否在栏里 | 未知 id → `false` |
| `void setStatusItemVisible(id, visible)` | 显示/隐藏一项 | **隐藏 = 从栏里 `removeWidget()`，不是 `hide()`** —— 隐藏一个 permanent widget 会留下它的分隔符。恢复时按 `statusItemIsPermanent(id)` 放回原来那一侧。已经是目标状态时**直接返回，不重复插入** |
| `bool addStatusItem(pluginName, id, text, permanent)` | 加一个本插件自己的 `QLabel`。`permanent=true` → 右侧指示区，否则左侧可伸展区 | **id 会被 host 用插件名加命名空间**（真实 id 是 `"<pluginName>.<id>"`），所以脚本传进去的 id 和之后要寻址的 id 不是同一个。返回 `false` = id 已被占用 或 参数为空 |
| `void removeStatusItem(pluginName, id)` | 移除 `addStatusItem()` 加的项 | **移不动 IDE 自己的槽位** |

### 2.8 settings（偏好设置，按点路径）

> 值**以紧凑 JSON 文本跨界**，不是类型化变体。理由写在 `Plugin.hpp`：
> *"one mechanism covers strings, numbers, booleans, null, arrays and objects, and a host
> that grows a new preference does not need a new virtual."*
> 合法值示例：`"scroll"`、`30`、`true`、`null`、`[]`、`{"id":"sh"}`。
> **不能解析成"恰好一个 JSON 值"的文本一律拒绝。**

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QStringList settingKeys() const` | 偏好文档的**每个叶子键**的点路径，**已排序去重** | **数组和对象算叶子**，不是容器（合并规则就是"数组整体替换"，所以数组内部没有可寻址的东西）。文档头 `"type"` / `"id"` **不列出**（它们标识文档，不是设置）。来源是两处合并：`toJson(settings_->preferences())`（有效视图）+ IDE 自己那一层的原始文档（模型表示不了的键），去重后排序 |
| `QString settingValue(key) const` | `key` 处的**有效值**（所有配置层合并后的结果），紧凑 JSON 文本 | **空串 = 该路径什么都不指**。这个约定无歧义，因为 JSON 字符串值回来是带引号的（`""` 是 2 个字符）。路径格式非法（空 key / 空段 `files..mode` / 首尾点）也返回空串。实现先查序列化模型（权威、UI 显示的就是它），未命中再回退到原始层 —— 因为模型会丢掉它表示不了的东西（插件自己的块、未设置的 `FontSpec`），回退保证"写后能读回"，但又不会让 loader 拒绝过的手写值冒充有效值 |
| `bool settingIsSet(key) const` | **IDE 自己那一层**是否显式声明了 `key` | **和 `settingValue` 是两个不同的问题**：值可以存在（来自更低层或结构体默认值）而这一层并没有声明它。`clearSettingValue()` 撤销的正是"已声明"这个状态。`readOwnPreferencesDocument()` 失败（没有 `preferences.json`）→ `false` |
| `bool setSettingValue(key, jsonValue)` | 写入 IDE 自己那一层，然后**重新读配置并重新应用**（`settings_->reload()` + `applyPreferences()`），所以改动立刻可见 | 返回 `false` 且**什么都不改**的情况：路径格式非法 / 值不是合法 JSON / 路径不可写。**不可写的两类**：① 顶层 `"type"` / `"id"`（文档头，删了它文件就不是偏好文档了）；② **`plugins.*` 整块**（`plugins.disabled` / `plugins.pendingDeletes`）—— 哪些插件运行是用户的决定，插件不能决定自己和邻居的生死。写失败会写日志 |
| `bool clearSettingValue(key)` | 从 IDE 自己那一层移除 `key`，让更低层或内置默认重新生效 | **移除一个这一层从未声明过的键不算失败**（调用方要的就是"这一层对此设置不发声"，而这已经成立）。同样的拒绝规则 |

`MainWindow` 里 settings 的**实现支撑**（都在 `MainWindow.cpp` 的匿名 namespace）：
`compactJson()` / `parseJsonValue()`（用"包一层数组再脱括号"处理裸标量，并要求结果
**恰好一个元素**，否则 `"1,2"` 会混过去）/ `splitSettingPath()` / `valueAtPath()`（未找到
必须返回 `Undefined` 而不是 `Null`，因为 `null` 是一个合法的设置值）/ `setAtPath()`
（从叶子往上重建，因为 `QJsonObject` 的非 const `operator[]` 返回代理而不是引用，无法把
指针带下去）/ `removeAtPath()`（**父对象即使变空也留着**，空对象被宽松 loader 读成
"什么都没声明"，往上剪枝会误删插件没看过的兄弟键）/ `collectSettingKeys()` /
`isWritableSettingPath()`。

`readOwnPreferencesDocument()` / `writeOwnPreferencesDocument()` 处理
`<baseConfigDirectory>/preferences.json`：文件可能是单个文档也可能是文档数组，
实现挑 `"type" == "preferences"` 的那个；**没有头的裸对象也接受**（手写配置就是这样），
写回时把头补上。

### 2.9 commands（注册命令）

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `void registerCommand(pluginName, id, label, shortcut, std::function<void()> callback)` **纯虚** | 在 Plugins 菜单下注册一项，触发时调 `callback`。空 `shortcut` = 不绑快捷键。id 在插件内唯一 | 实现会**懒创建 `menuPlugins`**（插在 Help 之前），并把 action 的 objectName 设成 `pluginCommand.<pluginName>.<id>`。**注意：`registerCommand` 也是 `ide.snippets` 的落点** |
| `void removePluginCommands(pluginName)` | 移除该插件名下注册的**所有**命令 | **必须调用**：回调指向即将被释放的内存，幸存的菜单项被点击时会崩。实现会顺手清掉 `pluginIconSnapshot_` 里对应的条目（action 要被销毁了，快照永远不会被 restore），并在菜单变空时把 Plugins 菜单本身也删掉 |

### 2.10 editor options（编辑器显示开关）

作用范围**与偏好设置对齐**：既改所有已开缓冲区，也记住给之后新开的标签页用
（`createEditorTab()` 里读成员）。否则插件的选择只会作用在"碰巧开着的那些编辑器"上。

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QStringList editorOptionNames() const` | 当前可用的开关名 | 5 个：`syntaxHighlighting` / `semanticHighlighting` / `longLinesWrap` / `showWhitespaces` / `showIndentGuides` |
| `bool editorOption(name) const` | 当前值。**未知 name → `false`** | |
| `void setEditorOption(name, enabled)` | 设开关 | **未知 name 被忽略并写日志，不存储** —— 为更新的 IDE 写的插件仍能加载，不会长出一个什么都不做的开关。两个已知限制：够大的文件会**为自己**关掉语法高亮（性能限制优先于这个开关）；`applyPreferences()` 会在用户保存设置对话框时覆盖其中三个 —— **两个高亮开关刻意不进偏好设置**，所以插件的选择能活下来 |

### 2.11 output channels（插件自有输出频道）

`log()` 写的是共享的 Plugins 频道。要成段输出（自己跑的构建、测试）就得有自己的频道。

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QStringList outputChannelIds() const` | 已开的频道 id | **只列插件频道**：IDE 自己那 10 个固定频道不在其中，也不通过这条路径可写 —— 插件无法伪造构建输出或诊断 |
| `bool openOutputChannel(pluginName, id, title)` | 开一个纯只读日志频道（无输入行），标题进下拉框 | id 按 `<plugin>.<id>` 加命名空间。**同 id 第二次 open 被拒绝**（不覆盖第一个）；空 pluginName / 空 id 拒绝 |
| `void appendOutput(pluginName, id, text)` | 追加一行 | **未知 id 被忽略，不是错误** —— 脚本在关掉频道后还写日志，不能把 IDE 弄崩 |
| `void clearOutputChannel(pluginName, id)` | 清空但保留频道 | 同上，未知 id 忽略 |
| `void showOutputChannel(pluginName, id)` | 把频道切到前台 | 同上 |
| `void closeOutputChannel(pluginName, id)` | 关频道并移除下拉框条目 | 只能关自己插件的；关不属于自己的会写日志 |

`OutputPanel` 侧按**不透明 id** 寻址，不按索引：关掉一个频道会让它后面所有条目前移，
调用方手里的索引会悄悄指向另一个频道。widget 是位置的真相来源，id 在索引漂移下仍然有效。

`outputChannelContent(pluginName, id)` / `setOutputChannelContent(pluginName, id, text)`
是给 Lua 宿主回滚用的：脚本第一次往某个频道写之前记下内容，卸载时先放回原内容再关频道。
只对**本插件自己的频道**生效，读不到共享的 Plugins 频道。

### 2.14 结构级 UI（菜单 / 工具栏 / 面板 / 对话框）

在 2.3 之前，插件只能改 IDE 已经建好的 action；这一组允许**新增**。所有对象都用
`pluginMenu.<plugin>.<id>` / `pluginCommand.<plugin>.<id>` / `pluginToolBar.<plugin>.<id>` /
`pluginPanel.<plugin>.<id>` 命名，所以既能在 `actionIds()` / `menuIds()` / `panelIds()`
里枚举到，也能被 2.3 的 setter 继续定制。

| 虚函数 | 语义 | 坑 |
| --- | --- | --- |
| `QString addMenu(pluginName, id, parentMenuId, title)` | 建菜单；空 parent 是顶层（插在 Help 前），否则是子菜单 | 同 id 幂等；返回完整 id |
| `bool addMenuItem(pluginName, menuId, id, label, shortcut, callback)` | 往指定菜单加命令 | 菜单不存在 → `false`；回调生命周期由 `CommandApi` 持有 |
| `bool addToolBarAction(pluginName, id, label, iconFile, callback)` | 往主工具栏加按钮 | 相对路径由 Lua host 按脚本目录解析；坏图标只记日志 |
| `QString addTextPanel(pluginName, id, title, text)` | 加一个只读文本页到左侧活动栏 | 同 id 幂等（更新文本）；页面会显示 |
| `bool setTextPanelText(panelId, text)` | 更新文本页 | 接受带 `side.` 前缀的 id |
| `bool addDialogText(pluginName, dialogId, text)` | 给以后构造的对话框追加标签 | 对话框是栈上临时对象，只能预约；`dialogId` 为空按窗口标题匹配，`"*"` 匹配全部 |
| `void removePluginUi(pluginName)` | 删除该插件创建的全部菜单/命令/工具栏按钮/面板/对话框标签 | 幂等；Lua 卸载路径调用 |

`registerCommandIn(pluginName, menuId, id, label, shortcut, callback)` 是
`registerCommand` 的定向版本：未知 / 空 `menuId` 回退到 Plugins 菜单，所以旧宿主
（默认实现）和旧脚本都还能加载。

### 2.15 数据视图快照

`projectTreeJson()` / `outlineJson()` / `classBrowserJson()` 返回紧凑 JSON 文本；
`tabTitles()` / `breadcrumbs()` 返回字符串列表；`completionStateJson()` /
`debuggerStateJson()` 返回状态对象。写操作只有 `setTabTitle` / `moveTab` /
`setFindQuery` / `setActiveEncoding` / `setActiveLineEnding`，越界或未知值一律返回
`false` 而不是抛错。视图模型指针**不跨接口暴露**，插件拿到的是值快照。

---

## 3. Lua 侧 `ide.*` 函数表

> **本表与 `src/LightCppLua/Source/LuaPluginHost.cpp` 的 `registerIdeApi()` 逐个核对过**
> （快照：94 个 `addFunction`，10 个命名空间）。重新生成：
> `grep -o '\.addFunction("[a-zA-Z]*"' src/LightCppLua/Source/LuaPluginHost.cpp`

**调用形式：点号。** `ide.ui.setMenuTitle(...)`。**冒号形式（`ide.ui:setMenuTitle(...)`）
不被支持**，会变成参数错误 —— LuaBridge 的 *类* 成员只能通过实例 userdata 的 `__index`
用冒号调用，而这里全部注册成 LuaBridge *命名空间* 上的自由函数。
`LuaPluginHost.hpp` 顶部注释说明了这点："the colon form ... is not supported and fails
as an argument error"。

**参数转换由 LuaBridge 负责**：字符串和数字都能当字符串用（`LUABRIDGE_STRICT_STACK_CONVERSIONS`
保持上游默认的 0），而 **table 或 nil 出现在该放 id 的位置上是 Lua 错误**。

**读一个不存在的成员得到 `nil`**（脚本就是这样特性检测的，例如
`type(ui.setWidgetTexts) ~= "function"`）；**写一个不存在的成员抛可捕获的 Lua 错误**。

**这里的任何东西都不许抛 C++ 异常**：上游默认配置（`LUABRIDGE_SAFE_LUA_C_EXCEPTION_HANDLING = 0`）
会让异常直接穿过 Lua C 栈帧，所以被拒绝的参数走 `luabridge::raise_lua_error`，
和它替换掉的 `luaL_error` 是同一条 longjmp 路径。

**返回数组的函数**返回 **1-based** 的 Lua 数组（`ipairs` 能用）。

**`lua_CFunction` 列**标 ✔ 的函数是注册成原生 Lua C 函数的（不是 LuaBridge lambda），
原因见第 3.9 节。

### 3.1 `ide.*`（顶层）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `ide.log` | `log(...)` | 无 | **变参**，自己读栈。用 `luaL_tolstring` 把**任何**值（数字、布尔、nil、甚至 table）字符串化，参数间用 `\t` 分隔，合成一行写进 Plugins 通道。这是唯一一个类型签名描述不了的成员 | |

### 3.2 `ide.editor.*`（14 个）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `activePath` | `activePath()` | string | 活动标签页路径；未命名 = `""` | |
| `text` | `text()` | string | 整个缓冲区文本 | |
| `setText` | `setText(text)` | 无 | 替换整个缓冲区（标记已修改） | |
| `insert` | `insert(text)` | 无 | 在光标处插入 | |
| `gotoLine` | `gotoLine(line)` | 无 | **0-based** 行号；无效行号静默不动 | |
| `fontFamily` | `fontFamily()` | string | 当前字体族；`""` = 内置默认 | |
| `fontSize` | `fontSize()` | number | 当前字号；**`0` = 内置默认** | |
| `setFont` | `setFont(family, size)` | 无 | **空族或 `size <= 0` = 回内置默认**。会先快照旧值进撤销日志（只快照一次） | |
| `background` | `background()` | string | `"#rrggbb"`（`QColor::name(QColor::HexRgb)`）；无效时返回实际显示色 | |
| `foreground` | `foreground()` | string | 同上 | |
| `setColors` | `setColors(bg, fg)` | 无 | 两个都是**无法解析的颜色 → 直接返回，什么都不做**。只要有一个有效就先快照（一次）再写 | |
| `optionNames` | `optionNames()` | array\<string\> | 5 个开关名，1-based | ✔ |
| `option` | `option(name)` | boolean | 未知 name → `false` | |
| `setOption` | `setOption(name, bool)` | 无 | **每个 name 只快照第一次**（`editorOptionsBefore` 是 `QHash`，已存在就不覆盖）—— 同一个开关翻五次仍然只改了一件事，回放必须回到脚本运行之前。未知 name → host 忽略并写日志 | |

### 3.3 `ide.ui.*`（31 个）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `actionText` | `actionText(id)` | string | 未知 id → `""` | |
| `setActionText` | `setActionText(id, text)` | 无 | **每次改写都记进撤销日志**（不是每个 id 只记第一次），卸载时逆序回放 | |
| `menuTitle` | `menuTitle(id)` | string | | |
| `setMenuTitle` | `setMenuTitle(id, title)` | 无 | 同上，每次都记 | |
| `setActionIcon` | `setActionIcon(id, iconFile)` | 无 | **相对路径相对脚本所在目录解析**（`QDir(scriptDir).filePath(...)`），所以 host 不依赖进程工作目录。旧图标快照留在 host 的 `pluginIconSnapshot_` 里；脚本也可主动调 `restoreActionIcon(id)` 立即还原 | |
| `restoreActionIcon` | `restoreActionIcon(id)` | 无 | **主动还原**到脚本第一次改图标之前的值。没有快照（从未改过）→ 静默无操作。卸载时 host 内部也走同一条路径 | |
| `setActionVisible` | `setActionVisible(id, bool)` | 无 | 先通过 `actionVisible(id)` 读取**真实旧值**再写，撤销时逆序恢复旧值（不是一律可见）。`id` 也可以是菜单 id（会作用到 `menuAction()`） | |
| `actionVisible` | `actionVisible(id)` | boolean | 未知 id → `true`。用 `isHidden()`，不受主窗口本身是否显示影响 | |
| `actionIds` | `actionIds()` | array\<string\> | 运行时枚举，1-based | ✔ |
| `syntaxColors` | `syntaxColors()` | table: role → `"#rrggbb"` | 永远完整（8 个角色） | ✔ |
| `setSyntaxColors` | `setSyntaxColors(table)` | 无 | **参数不是 table → `luaL_error`**。table 里**无法解析的颜色被跳过，不致命**（一个坏条目不能把另外七个丢掉）。非字符串 key 被跳过。空表 → 直接返回（不写也不快照）。快照是**整张表一次** | ✔ |
| `menuIds` | `menuIds()` | array\<string\> | | ✔ |
| `panelIds` | `panelIds()` | array\<string\> | 动态 | ✔ |
| `panelVisible` | `panelVisible(id)` | boolean | 未知 id → `false` | |
| `setPanelVisible` | `setPanelVisible(id, bool)` | 无 | 第一次碰到该 id 时记录**当时的真实可见性**（`panelVisible(id)`），之后每次改写都记；卸载时逆序恢复。所以脚本"显示"一个原本隐藏的面板，卸载后它仍是隐藏的 | |
| `addMenu` | `addMenu(id, parentMenuId, title)` | string | 创建菜单；`parentMenuId` 为空是顶层菜单（插在 Help 前），否则是子菜单。返回 `pluginMenu.<plugin>.<id>`，可直接喂给 `setMenuTitle` / `setActionVisible`。重复调用同 id 幂等 | |
| `addMenuItem` | `addMenuItem(menuId, id, label, shortcut, fn)` | 无 | 往菜单加命令；`shortcut` 可为 `""`。回调在沙箱预算里运行。菜单不存在 → 写日志、不注册 | |
| `addToolBarAction` | `addToolBarAction(id, label, iconFile, fn)` | 无 | 往主工具栏加按钮。`iconFile` 相对路径相对脚本目录；读不到图标只记日志，按钮仍以文字显示 | |
| `addTextPanel` | `addTextPanel(id, title, text)` | string | 往左侧活动栏加只读文本页，返回 `pluginPanel.<plugin>.<id>`；面板会显示出来。同 id 幂等（更新文本） | |
| `setTextPanelText` | `setTextPanelText(panelId, text)` | boolean | 接受带或不带 `side.` 前缀的 id；未知 / 非文本页 → `false` | |
| `addDialogText` | `addDialogText(dialogId, text)` | boolean | 注册一条对话框标签；`dialogId` 是对话框 objectName，空时按窗口标题匹配，`"*"` 匹配所有。对话框下次构造时追加到其布局 | |
| `removeWidgetTexts` | `removeWidgetTexts()` | 无 | 立即撤回本插件的对话框文本映射（卸载路径内部也调用）；下次新建对话框恢复原文 | |
| `actionShortcut` | `actionShortcut(id)` | string | 键位文本；无键位 / 未知 id → `""` | |
| `setActionShortcut` | `setActionShortcut(id, seq)` | 无 | **每次改写都记**（`actionShortcuts`，同 `actionTexts`）—— 两个脚本先后重绑同一个 action，回放要穿过两者。空串 = 解绑。无法 round-trip 的序列被 host 拒绝 | |
| `actionToolTip` | `actionToolTip(id)` | string | 未知 id → `""` | |
| `setActionToolTip` | `setActionToolTip(id, text)` | 无 | 每次都记（`actionToolTips`）。**空串不会清空**（见 §2.3） | |

### 3.4 `ide.settings.*`（5 个，**全部是 `lua_CFunction`**）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `keys` | `keys()` | array\<string\> | 叶子点路径，已排序去重，不含文档头 `type` / `id` | ✔ |
| `get` | `get(key)` | **原生 Lua 值** 或 `nil` | 字符串 / 整数 / 浮点 / 布尔 / `nil` / 数组 table / 映射 table。**不是 JSON 文本**：`get("files.longLineMode")` 返回 Lua 字符串 `scroll`，不是五个字符 `"scroll"`。未知 key → `nil`（不是错误、不是空串）。**整数值回来是 Lua integer**（`|n| < 9e15` 且无小数部分时用 `lua_pushinteger`），所以 `autoSaveSeconds` 能直接做算术而不走浮点往返。**路径指向容器而非叶子时返回 table** | ✔ |
| `set` | `set(key, value)` | boolean | `value` 是原生 Lua 值。`nil` → **JSON `null`，不是删除键**（删除是 `clear` 的事）。整数写成 `45` 而不是 `45.0`（Qt 写整 double 不带小数点）。**值是 JSON 装不下的东西（function / userdata / 非字符串 key 的 table / 嵌套超过 32 层）→ 抛可捕获的 Lua 错误**，而不是写一半。host 拒绝（路径非法 / 不可写 / 不是单个 JSON 值）→ 返回 `false`，什么都不写 | ✔ |
| `clear` | `clear(key)` | boolean | 从 IDE 自己那一层移除；移除一个从未声明的键**返回 `true`** | ✔ |
| `isSet` | `isSet(key)` | boolean | IDE 自己那一层是否显式声明了它 | ✔ |

**JSON ↔ Lua 转换规则**（`LuaPluginHost.cpp` 的 `ide.settings` 段）：

- `kMaxSettingDepth = 32` —— 防止自引用 table 无限递归。
- `isLuaArray()`：key 恰好是 `1..n` 才算数组；**空 table 算数组**（里面没有东西能说不是，而 `[]` 是唯一能往返的读法）；**序列上叠了命名 key 的 table 算 map**（JSON 装不下两者，丢掉任何一半都是静默丢数据）。
- `luaValueToJson()`：`nil`→`Null`、boolean、number、string、table→array/object；其它类型返回 `false`。**非字符串 key → 返回 `false`**（拒绝比编造一个 key 好）。
- `compactJson()` / `parseJsonValue()`：同样用"包一层数组再脱括号"处理裸标量；空串 → `Undefined` → `pushJsonAsLua` 推 `nil`。
- `luaSettingGet` / `luaSettingSet` / `luaSettingClear` / `luaSettingIsSet` 都用 `luaL_checkstring(L, 1)` 取 key，**非字符串 key 是 Lua 错误**。

### 3.5 `ide.layout.*`（5 个）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `ids` | `ids()` | array\<string\> | `"main"` / `"outer"` | ✔ |
| `sizes` | `sizes(id)` | array\<integer\> | 未知 id → 空数组 | ✔ |
| `setSizes` | `setSizes(id, table)` | 无 | **参数不是 table → `luaL_error`**；**某个元素不是数字 → `luaL_error`（带下标和 id）**。host 侧还要求长度正好等于 pane 数且无负数，否则拒绝并写日志 | ✔ |
| `tabPosition` | `tabPosition()` | string | `"west"` / `"north"` / `"south"` / `"east"` | |
| `setTabPosition` | `setTabPosition(position)` | 无 | 未知字符串 → host 写日志、不变 | |

撤销：每个 id 的尺寸**只快照第一次**（`layoutSizesBefore` 是 `QHash`，已存在则不覆盖）；
`tabPositionBefore` 只在为空时快照。

### 3.6 `ide.status.*`（12 个）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `itemIds` | `itemIds()` | array\<string\> | 内置 + 插件加的，已排序。`"git"` 只在有仓库时出现 | ✔ |
| `itemText` | `itemText(id)` | string | 下拉框返回当前选项文本 | |
| `setItemText` | `setItemText(id, text)` | 无 | **每次都记撤销日志**（两个脚本改同一项要能一路退回）。对 `"eol"` / `"encoding"` 无效（host 拒绝 + 日志） | |
| `itemVisible` | `itemVisible(id)` | boolean | | |
| `setItemVisible` | `setItemVisible(id, bool)` | 无 | **只有隐藏才记日志，且每个 id 只记一次** | |
| `barVisible` | `barVisible()` | boolean | | |
| `setBarVisible` | `setBarVisible(bool)` | 无 | 首次改动前快照 | |
| `message` | `message()` | string | 空串通常 = 已超时 | |
| `show` | `show(text, timeoutMs)` | 无 | `timeoutMs = 0` → 一直显示。记下"最后一条消息"用于卸载时清理 | |
| `clear` | `clear()` | 无 | **同时把"需要撤销"标记清掉** —— 脚本清掉自己的消息后没什么要撤销的了 | |
| `addItem` | `addItem(id, text [, permanent])` | **完整 id 字符串** 或 `nil` | **host 用插件名给 id 加命名空间**，所以脚本传进去的 id 和之后要寻址的 id 不是同一个 —— 把真实 id 返回去是脚本之后能改/删自己那一项的唯一办法。`permanent` **缺省 `true`**（右侧指示区是插件状态通常该待的地方）。失败（id 被占 / 参数空 / host 拒绝）→ `nil` | ✔ |
| `setWidgetTexts` | `setWidgetTexts({ english = translated, ... })` | boolean | 108 条译文一次提交；空表 / 非字符串键或值 / 受保护键 → `false`（`pcall` 可捕获）。见 §2.13 | ✔ |
| `removeItem` | `removeItem(id)` | 无 | **两种形式都收**：带命名空间的完整 id（`addItem` 的返回值）和裸 id。内部会先剥掉本插件的前缀再交给 host —— 否则 `removeItem(addItem(...))` 这个最自然的往返会去删 `<plugin>.<plugin>.<id>` 并静默失败。同时从撤销日志里删掉对应条目（否则卸载时会再删一次） | |

### 3.7 `ide.commands.*`（3 个）

| 函数 | 签名 | 返回 | 语义 / 坑 |
| --- | --- | --- | --- |
| `register` | `register(id, label, function)` | 无 | 在 Plugins 菜单下加一项。回调以 `LUA_REGISTRYINDEX` 引用保存（保持 Lua 函数存活）。**回调不是函数 → 抛可捕获的 Lua 错误**（报在调用行上，而不是留下一个永远触发不了的命令）。**回调在沙箱预算内执行**（`sandbox->callFunction`），失败会写日志 `[Lua <name>] <error>` |
| `registerShortcut` | `registerShortcut(shortcut, id, label, function)` | 无 | 同上，带快捷键 |
| `registerIn` | `registerIn(menuId, id, label, shortcut, function)` | 无 | 注册到指定菜单（`ide.ui.addMenu` 的返回值或任何 `menuIds()` 里的 id）。空 / 未知菜单**回退到 Plugins 菜单**，不丢命令 |

**所有者名是脚本文件名（stem）**，不是 `plugin.name` —— 因为命令可能在加载时注册，那时
`plugin.name` 还不知道。`LuaPlugin::initialize()` 失败时会用这个 stem 调
`removePluginCommands()`。

### 3.8 `ide.snippets.*`（1 个）

| 函数 | 签名 | 返回 | 语义 / 坑 |
| --- | --- | --- | --- |
| `register` | `register(id, body)` | 无 | 注册一个"在光标处插入 `body`"的命令（底层还是 `registerCommand`，id 变成 `snippet.<id>`，label 是 `id`，无快捷键）。**回调不持有 Lua 状态**，所以它本可以在脚本消失后继续工作 —— 因此它共享一个 `std::shared_ptr<bool> active` 生命周期令牌：卸载后回调变成 no-op，而不是穿过一个正在消失的插件写 IDE |

### 3.9 为什么有些函数必须注册成 `lua_CFunction`

`LuaPluginHost.cpp` 里 `registerIdeApi()` 的注释说得很清楚：

> Enumeration. Registered as a plain Lua C function (not a LuaBridge lambda) because
> **LuaBridge3 has no `std::vector` converter** and a C function may push a table and
> return its length — exactly the 1-based array `ipairs` needs. Being inside the builder
> chain is what keeps the member writable: once the chain closes, LuaBridge seals the
> namespace.

`ide.settings.*` 同理，理由不同：

> Registered as plain Lua C functions: the values they move are **JSON text on the host
> side and native Lua values on the script side, and neither has a LuaBridge converter**.

**`lua_CFunction` 怎么拿到 `LuaPlugin::Impl*`**：`addCFunction` 不能带 upvalue，所以
`registerIdeApi()` 把 `impl` 以 light userdata 存进 `LUA_REGISTRYINDEX` 的固定键
`"lightcpp.lua.impl"`，`implOf(L)` 再去取。**代价**：这个键是每个 `lua_State` 一份，
但 `implOf()` 不校验类型，任何能写 registry 的代码都能换掉它 —— 在这个沙箱里
（`debug` 库没开）没有脚本能碰到 registry，所以是安全的。

当前注册成 `lua_CFunction` 的（快照）：
`ui.actionIds` / `ui.syntaxColors` / `ui.setSyntaxColors` / `ui.menuIds` / `ui.panelIds`、
`ui.menuBarIds` / `ui.setMenuBarOrder` / `ui.toolBarActionIds` / `ui.setToolBarActionOrder` / `ui.setWidgetTexts`、
`settings.keys` / `settings.get` / `settings.set` / `settings.clear` / `settings.isSet`、
`layout.ids` / `layout.sizes` / `layout.setSizes`、
`status.itemIds` / `status.addItem`、
`output.channelIds`、
`editor.optionNames`。

`ui.menuBarIds` / `ui.toolBarActionIds` 与其它枚举同理（`std::vector` 没有转换器）。
两个 order setter 也必须走 `lua_CFunction`：它们**接收** `std::vector<std::string>`，
LuaBridge 同样没有转换器，所以 `idListArgument()` 直接读 Lua table。
它对非字符串元素报 `expects an array of strings`。

`status.addItem` 走 `lua_CFunction` 的理由和 `settings.*` 一样但更具体：host 侧把 id 加上
插件名前缀，所以**脚本传进去的 id 不是它之后要寻址的 id**；返回完整 id 是脚本之后能改自己
那一项的唯一办法，而 `std::string` 返回值不如"推一个字符串或 `nil`"直接。
`editor.optionNames` 与其它枚举同理（`std::vector` 没有转换器）。

### 3.10 `ide.output.*`（6 个）

| 函数 | 签名 | 返回 | 语义 / 坑 | C |
| --- | --- | --- | --- | :-: |
| `channelIds` | `channelIds()` | array\<string\> | 只含插件自己的频道（已加命名空间） | ✔ |
| `openChannel` | `openChannel(id, title)` | boolean | 同 id 第二次 → `false`；空 id → `false` | |
| `append` | `append(id, text)` | 无 | 未知 id 忽略 | |
| `clearChannel` | `clearChannel(id)` | 无 | 未知 id 忽略 | |
| `showChannel` | `showChannel(id)` | 无 | 未知 id 忽略 | |
| `closeChannel` | `closeChannel(id)` | 无 | 会从撤销日志里 `removeAll` 掉 —— 脚本自己关掉的频道，卸载时不能再关一次 | |

**命名空间用的是脚本文件名 stem，不是 `plugin.name`**（与 `ide.commands`、状态栏项一致）。
`openChannel` 只返回 boolean，想拿到完整 id 就读 `channelIds()`。

**六个函数都同时接受裸 id 和带命名空间的完整 id。** `channelIds()` 给的是
`<plugin>.<id>`，所以 `closeChannel(channelIds()[1])` 必须能用 —— 五个 mutator 都会先
剥掉本插件的前缀（`bareId()`），否则会去操作 `<plugin>.<plugin>.<id>` 并静默失败。
裸 id 不变，旧脚本照跑。

### 3.11 `ide.view.*`（16 个）

数据视图过去没有专门接口，脚本只能改 action 的文字/图标/快捷键。这一组是**只读快照 +
少量导航写操作**；视图对象（模型指针）不跨 Lua 边界。

| 函数 | 签名 | 返回 | 语义 / 坑 |
| --- | --- | --- | --- |
| `projectTree` | `projectTree()` | JSON string | `{"root": "...", "name": "..."}`；未打开文件夹 → `{}` |
| `outline` | `outline()` | JSON string | 当前文件的大纲数组 `{name, detail, kind, line, endLine, depth}`；没有 LSP 结果 → `[]` |
| `classBrowser` | `classBrowser()` | JSON string | 类浏览器数组 `{name, detail, kind, line, members:[...]}` |
| `tabTitles` | `tabTitles()` | array\<string\> | 按页签顺序；1-based |
| `setTabTitle` | `setTabTitle(index, title)` | boolean | `index` 是 0-based（和 `editor` 的页签接口一致）；越界 → `false`。只改标题，不改文件路径 |
| `moveTab` | `moveTab(from, to)` | boolean | 0-based；越界 → `false` |
| `completion` | `completion()` | JSON string | `{"visible": bool, "items": [{label}]}`；关闭时也返回该结构 |
| `debugger` | `debugger()` | JSON string | `{"running": bool, "paused": bool, "backend": "...", "target": "..."}` |
| `findBarVisible` | `findBarVisible()` | boolean | 查找栏是否打开 |
| `findQuery` | `findQuery()` | string | 查找框文本；关闭时为空 |
| `setFindQuery` | `setFindQuery(query)` | boolean | 打开查找栏并填入文本，**不执行搜索**；没有活动编辑器 → `false` |
| `breadcrumbs` | `breadcrumbs()` | array\<string\> | 光标所在符号链，最外层在前；面包屑不可见 → 空表 |
| `encoding` | `encoding()` | string | 当前编辑器编码名（如 `UTF-8`） |
| `setEncoding` | `setEncoding(name)` | boolean | 名字未知 / 无活动编辑器 → `false`；走状态栏同一路径重载缓冲区 |
| `lineEnding` | `lineEnding()` | string | `LF` / `CRLF` |
| `setLineEnding` | `setLineEnding(name)` | boolean | 名字未知 / 无活动编辑器 → `false` |

> `tabTitles` / `breadcrumbs` 和 `ui.actionIds` 一样是 `lua_CFunction`（LuaBridge 没有
> `QStringList` 转换器），其余是普通 lambda。

---

## 4. 撤销 / 回滚机制（**本项目最容易踩坑的地方**）

### 4.1 为什么需要它

Lua 插件可以**热卸载**（`PluginManager::unloadRegistered()`）。如果脚本改了菜单标题、
隐藏了面板、换了主题、写了设置，卸载时必须把这些改动**还原**，否则禁用一个语言包之后
IDE 会一直保持半翻译状态直到下次启动。

**C++ 插件没有这一层**：dll 留在进程里，禁用要重启，所以它做的改动在本次运行期间
**永不撤销**。这是"哪些能力可回滚"的第一条分界。

### 4.2 `UiTextUndo` 结构

定义在 `LuaPluginHost.cpp`，**归 `LuaPlugin::Impl` 所有**（`impl->uiUndo`）。
`EditorApi` / `UiApi` / `SettingsApi` / `LayoutApi` / `StatusApi` 各持一个 `UiTextUndo*` 指针。

| 字段 | 类型 | 记什么 | 记账策略 |
| --- | --- | --- | --- |
| `menuTitles` | `QList<Entry{id,text}>` | 菜单标题 | **每次改写都记**（不是每个 id 只记第一次） |
| `actionTexts` | `QList<Entry{id,text}>` | action 文本 | 同上 |
| `actionShortcuts` | `QList<Entry{id,sequence}>` | action 快捷键 | **每次改写都记**。`setActionShortcut()` 在**写入前**调 `services->actionShortcut(id)` 取旧值 —— 快捷键有 getter，所以这里记的是真旧值（与 `visuals` 相反） |
| `actionToolTips` | `QList<Entry{id,text}>` | action 提示 | **每次改写都记**。注意：记下的旧值可能**本来就是空的**（`QAction::setToolTip("")` 不清空，Qt 会用 action 文字重新生成），回放时照样调 `setActionToolTip` —— 还原到"Qt 自己生成"的状态，而不是留一条过期的提示 |
| `visuals` | `QList<VisualEntry{kind, id, visible}>` | 图标 / 可见性 | 每次都记。`Kind::Icon` 靠 `restoreActionIcon(id)`（原 `QIcon` 在 host 手里）；`Kind::Visibility` 在写入**前**用 `actionVisible(id)` 取真旧值，回放恢复该值 —— 不再总是 `true` |
| `syntaxColorsBefore` + `haveSyntaxSnapshot` | `QHash<QString,QColor>` + bool | **整张语法配色表** | **只快照一次**。理由：表要作为整体还原，因为一个改了六个角色、留了两个的插件仍然改了主题 |
| `fontFamilyBefore` / `fontSizeBefore` + `haveFontSnapshot` | `QString` / `double` + bool | 编辑器字体 | 只快照一次 |
| `backgroundBefore` / `foregroundBefore` + `haveColorSnapshot` | `QColor` ×2 + bool | 纸墨色 | 只快照一次。**无效 `QColor` = 没碰过** |
| `panelVisibility` + `panelVisibilitySeen` | `QList<BoolEntry{id,value}>` + `QSet<QString>` | 被改过可见性的面板 | **每个 id 只记第一次**，记的是写入前 `panelVisible(id)` 的真实值（显示也记）。回放逆序恢复该值，不再一律可见 |
| `editorPathBefore` / `editorTextBefore` / `editorTextAfter` + `haveEditorSnapshot` | QString ×3 + bool | 第一次编辑器写入前的文档 | 只快照一次；每次写后更新 `editorTextAfter`。回放仅当路径未变且当前文本 == `editorTextAfter` 时恢复 |
| `outputSnapshots` + `outputSnapshotKeys` | `QList<ChannelEntry{key,textBefore}>` + `QSet<QString>` | 频道第一次被写前的内容 | 每个完整键只记一次；回放先 `setOutputChannelContent` 再关频道 |
| `settings` + `settingKeysSeen` | `QList<SettingEntry{key, jsonBefore, existedBefore}>` + `QSet<QString>` | 写过的设置 | **每个 key 只记第一次**：`noteSetting()` 见到已见过的 key 直接返回。理由：脚本两次写同一个 key，回放必须回到**脚本运行之前**的值，不是脚本自己的第一次尝试。**`existedBefore` 和 `jsonBefore` 必须在写之前问**（写完之后 `isSet` 永远是 true） |
| `layoutSizesBefore` | `QHash<QString, QList<int>>` | 分割器尺寸 | 每个 id 只快照第一次 |
| `tabPositionBefore` | `QString` | 侧栏页签位置 | 只在为空时快照 |
| `editorOptionsBefore` | `QHash<QString,bool>` | 编辑器显示开关 | **每个开关只记第一次**（`!contains()` 才插）。取值在**写入前**问 `editorOption(name)` —— 与 `layoutSizesBefore` 同理，同一个开关翻五次也只算改了一件事 |
| `openedOutputChannels` | `QStringList` | 插件打开的输出频道（**`<plugin>.<id>` 完整键**） | 打开成功才 append；脚本自己 `closeChannel()` 时 `removeAll` 掉 —— 否则卸载时会去关一个已经不在的频道 |
| `menuBarOrderBefore` + `haveMenuBarOrder` | `QStringList` + bool | 菜单栏顺序 | **只快照一次**（整张表） |
| `toolBarOrderBefore` + `haveToolBarOrder` | `QStringList` + bool | 工具栏 action 顺序 | 只快照一次 |
| `widgetTextOwners` | `QStringList` | 提交过对话框文本映射的插件 | **每个 owner 只记一次**（第二次提交是替换）；回放时按 owner 撤回 |
| `statusItemTexts` | `QList<StatusItemEntry{id,text}>` | 状态栏项文本 | 每次都记 |
| `hiddenStatusItems` + `hiddenStatusItemIds` | `QList` + `QSet` | 被隐藏的状态栏项 | 只有隐藏才记，每 id 一次 |
| `addedStatusItems` | `QStringList` | 插件加的项（**已加命名空间的完整 id**） | 加成功才记；`removeItem()` 会 `removeAll` 掉 |
| `statusBarVisibleBefore` + `haveStatusBarSnapshot` | bool ×2 | 状态栏整体可见性 | 只快照一次 |
| `lastStatusMessage` + `haveStatusMessage` | `QString` + bool | 最后一条瞬时消息 | `show()` 记，`clear()` **清掉 `haveStatusMessage`** |

### 4.3 回放：`LuaPlugin::Impl::restoreUiTexts()`

调用点有三处：
1. `LuaPlugin::shutdown()` —— 正常卸载。
2. `LuaPlugin::initialize()` 里 `onInit` 失败 —— 脚本可能在失败前已经改了菜单，必须还原
   （否则 IDE 一直显示一个没真正加载、也无法被禁用的语言包）。
3. `LuaPluginHost::loadPlugin()` 里脚本执行失败 —— 同理，且**额外**调
   `removePluginCommands(stem)`（中途注册的命令捕获了随加载作用域一起死掉的 `impl` 内部）。

**回放顺序（快照，实测自 `LuaPluginHost.cpp`）**：

```
 0. openedOutputChannels → setOutputChannelContent(原内容) → closeOutputChannel  （**最先**）
 1. menuTitles          逆序 → setMenuTitle
 2. visuals             逆序 → Visibility: setActionVisible(原值) / Icon: restoreActionIcon
 3. actionTexts         逆序 → setActionText
 4. actionShortcuts     逆序 → setActionShortcut
 5. actionToolTips      逆序 → setActionToolTip
 6. 语法配色快照         → setSyntaxColors(syntaxColorsBefore)          （整表）
 7. 字体快照             → setEditorFont(fontFamilyBefore, fontSizeBefore)
 8. 纸墨快照             → setEditorColors(backgroundBefore, foregroundBefore)
 9. panelVisibility     逆序 → setPanelVisible(id, 原可见性)           （不再一律可见）
10. settings            逆序 → existedBefore ? setSettingValue(jsonBefore)
                                          : clearSettingValue(key)
11. addedStatusItems    → removeStatusItem(...)                        （先删加的）
12. statusItemTexts     逆序 → setStatusItemText
13. hiddenStatusItems   → setStatusItemVisible(id, true)
14. 状态栏可见性快照      → setStatusBarVisible(statusBarVisibleBefore)
15. layoutSizesBefore   → setLayoutSizes(id, sizes)
16. tabPositionBefore   → setSidePanelTabPosition(...)                 （非空才）
17. editorOptionsBefore → setEditorOption(name, value)
17b. menuBarOrderBefore  → setMenuBarOrder(...)                 （有快照才）
17c. toolBarOrderBefore  → setToolBarActionOrder(...)            （有快照才）
17d. widgetTextOwners   → removeWidgetTexts(owner)                 （逐个撤回）
18. editorSnapshot      → 仅当路径未变且 editorText() == editorTextAfter 时 setEditorText(原内容)
19. removePluginUi(plugin) → 删除该插件新建的菜单/命令/工具栏按钮/面板/对话框标签
20. 状态消息             → 仅当 services->statusMessage() == lastStatusMessage 时 clearStatusMessage
21. uiUndo = UiTextUndo()                                               （整体清空）
```

**每一处顺序都有理由**（代码注释里写了）：

- **0 最先**：一个留在下拉框里的频道，会让用户看到一个刚被关掉的插件还"活着"。
  频道没有"原值"可恢复 —— 它加载前根本不存在，所以删掉就是恢复；但**内容先放回**
  脚本第一次写之前的值，万一频道对象被复用也不残留死插件的输出。
- **1–5 逆序**：改写是链式的（两个语言包先后改同一个菜单），从最后一条往回退才落在原值上。
  `visuals` 和 `actionTexts` 之间也是"最后改的先退" —— 一个脚本既隐藏了按钮又改了它的名字，
  两方面都要回到原状。快捷键与提示排在文本之后同理：同一批 action 属性的改写一起逆序退。
- **6–8 在 1–5 之后**：它们是整文档级的改写，而上面的按 id 改写很便宜、真要重放也容易。
- **10 逆序 + `clear` vs `set` 的区分**：这一层原本没声明过的 key 用 `clearSettingValue`
  而不是写回一个值 —— 这样下面那层继续生效，而不是被钉在一个用户从没选过的值上。
- **11 在 12 之前**：脚本既加了某项又改了它的样式，必须先把它删掉，否则会在它消失之后还去
  改它的样式。
- **18 的条件**：IDE 自己的命令和插件共用状态栏那一行。卸载时如果用户刚触发的消息已经被
  插件的文本覆盖了，清掉它是应该的；如果那一行现在说的是**别的**东西（用户动作设的），
  清掉它比留一条过期的更糟。
- **18 的编辑器恢复**也是条件式的：只在路径未变、且当前文本仍等于脚本最后一次写入时
  才还原。用户在脚本之后手动改过，就说明"撤销脚本"不该覆盖用户的新内容。
- **19 最后**：结构对象（菜单/工具栏按钮/面板）必须等所有按 id 的 setter 回放完再删，
  否则 `setActionVisible("pluginCommand...")` 会找不到对象。

### 4.4 哪些可回滚、哪些不能

| 能力 | 可回滚？ | 机制 / 原因 |
| --- | :-: | --- |
| `ide.ui.setActionText` / `setMenuTitle` | ✔ | 逐次记账 + 逆序回放 |
| `ide.ui.setActionIcon` | ✔ | 靠 host 的 `pluginIconSnapshot_` + `restoreActionIcon()` |
| `ide.ui.setActionVisible` | ✔ | 写之前用 `actionVisible(id)` 读真实旧值，逐次记账 + 逆序回放；不再假定"原本可见" |
| `ide.ui.setPanelVisible` | ✔ | 第一次碰到该 id 时记 `panelVisible(id)` 的真实旧值；脚本显示过的面板卸载后仍隐藏，用户自己关掉的面板不会被"恢复"成可见 |
| `ide.ui.addMenu` / `addMenuItem` / `addToolBarAction` / `addTextPanel` / `addDialogText` | ✔ | 全部记在 `pluginCreated*` 里，卸载最后一步 `removePluginUi()` 删除 |
| `ide.editor.setText` / `insert` | ✔（条件式） | 第一次写入前快照路径 + 全文；卸载时仅当路径未变、当前文本 == 脚本最后写入时才还原，绝不覆盖用户后来的编辑 |
| `ide.output.append` / `clearChannel` | ✔（内容） | 第一次写前快照频道文本；卸载时先 `setOutputChannelContent(原内容)` 再关频道。频道本身是插件新建的，删除即恢复 |
| `ide.ui.setSyntaxColors` | ✔ | 整表快照 |
| `ide.ui.setActionShortcut` | ✔ | 每次记账 + 逆序回放；**记的是真旧值**（快捷键有 getter）。注意空串是合法旧值 —— 回放会把它设回去，从而让 Qt 重新生成默认键位 |
| `ide.ui.setActionToolTip` | ✔ | 每次记账 + 逆序回放。旧值为 `""` 时回放把提示交回 Qt 重建；文本先于提示恢复，所以重建用的是脚本前的 action 文字 |
| `ide.editor.setFont` | ✔ | 族 + 字号快照 |
| `ide.editor.setColors` | ✔ | 两个 `QColor` 快照 |
| `ide.editor.setOption` | ✔ | 每开关首次快照（`editorOptionsBefore`），回放调 `setEditorOption` |
| `ide.ui.setPanelVisible` | ✔ | 第一次碰到该 id 时用 `panelVisible(id)` 记录真实旧值；卸载时逆序恢复，不再无条件设为可见 |
| `ide.settings.set` / `clear` | ✔ | 每 key 首次记账 + `existedBefore` 区分"写回"与"清除" |
| `ide.layout.setSizes` / `setTabPosition` | ✔ | 每 id 首次快照 |
| `ide.status.setItemText` / `setItemVisible` / `setBarVisible` / `addItem` / `show` | ✔ | 见上表 |
| **`ide.output.openChannel` / `append` / `clear` / `show` / `close`** | ✔ | 频道 id 记在 `openedOutputChannels`，卸载时**最先**处理：先把第一次写之前的内容 `setOutputChannelContent` 放回，再 `closeOutputChannel`。频道本身删除即恢复 |
| `ide.ui.setMenuBarOrder` / `setToolBarActionOrder` | ✔（**有一处已知有损**） | 各快照一次，卸载时整表写回。**有损之处**：菜单栏快照不可能知道 host 之后才创建的菜单（Plugins 菜单），所以卸载时那种菜单会留在它当时的位置 —— 这是刻意的：让 host 恢复一个含已不存在 id 的顺序会被整次拒绝，反而把插件的顺序留在原地 |
| `ide.ui.setWidgetTexts` | ✔（**有损**） | 按 owner 撤回映射，下一个新建对话框恢复原文。**已打开对话框不还原** —— 模态对话框打开时无法触发卸载 |
| **`ide.editor.setText` / `insert`** | ✔（条件式） | 第一次写入前快照路径 + 全文；卸载时仅当路径未变且文本仍等于脚本最后写入时还原。`gotoLine` 只移动光标，不记日志也不需要回滚 |
| **`ide.editor.setText` / `insert`（旧行为）** | — | 旧版本不记日志、卸载后保持修改；该缺陷已由上一条修复 |
| **`ide.commands.register` / `registerShortcut`** | ✔（**但不在 `restoreUiTexts()` 里**） | 靠 `MainWindow::onPluginDisable()` / `onPluginUninstall()` 在 `unloadRegistered()` 成功后**显式**调 `removePluginCommands(<stem>)`。`PluginManager::unloadRegistered()` 本身**不**调它 —— 这是 host 侧的责任 |
| **`ide.snippets.register`** | ✔ | 同上（它就是 `registerCommand`）；额外靠 `shared_ptr<bool> active` 让幸存回调变 no-op |
| **`ide.log`** | n/a | 只写日志 |
| **C++ 插件做的任何事** | ✘ | 没有热卸载 |
| **C++ 插件注册的命令** | ✘ | dll 不卸载，命令继续有效；禁用要重启 |

### 4.5 记账的通用规则（写新能力时照抄）

1. **先记账，再写。** 而且要在写之前问"现在是什么"—— 写完之后有些问题（`settingIsSet`）
   答案就永远变了。
2. **链式改写（文本类）每次都记，回放逆序。** 两个插件改同一个 id 时才能一路退回。
3. **整文档级改写（主题 / 字体 / 纸墨 / 状态栏可见性 / 页签位置）只快照一次。**
4. **"隐藏"类操作只记隐藏，且每个 id 去重。** 否则回放会来回切换。
5. **"每 key 只记第一次"（设置）** —— 回放要回到脚本运行**之前**，不是脚本自己的第一次尝试。
6. **不能把旧值写回去的（`QIcon`、可见性）就记"发生了什么"，回放时调专用的 restore 调用。**
7. **回放结束后 `uiUndo = UiTextUndo()` 整体清空** —— 所以 `restoreUiTexts()` 是幂等的。
8. **任何"恢复"都要考虑用户在此期间自己改过** —— 状态栏消息那一条做了这个检查（比对当前
   文本），面板显隐那一条**没有**做。
9. **插件自建的资源（状态栏项、输出频道）没有"原值"，回放就是删除** —— 所以它们在回放里
   排在最前面（0 和 11），避免后面还有步骤去操作一个已经消失的对象。
10. **脚本主动撤销的，要从日志里 `removeAll` 掉**（`closeChannel` 对 `openedOutputChannels`）——
    否则回放会对一个已经不存在的对象再调一次删除。
11. **区分"记真旧值"和"记发生了什么"** —— 快捷键/提示/设置/编辑器选项有 getter，记真旧值；
    `QIcon` 和可见性没有，记"发生了什么"并在回放时调专用 restore 调用。

---

## 5. Lua 沙箱

实现：`src/LightCppLua/Source/LuaSandbox.cpp` + `Include/LightCpp/Lua/LuaSandbox.hpp`。
**每个脚本一个独立的 `lua_State`**（`lua_newstate(&LuaSandbox::luaAlloc, &budget_)`）。

### 5.1 硬限制（`SandboxLimits` 的默认值）

| 项 | 默认值 | 强制方式 |
| --- | --- | --- |
| **内存上限** `memoryCeilingBytes` | **32 MiB**（`32 * 1024 * 1024`） | 自定义 `lua_Alloc`。`realloc` 记账时**先释放旧块大小再记新块**，所以上限内的增长是允许的；超限返回 `nullptr` → Lua 报 `LUA_ERRMEM` |
| **指令预算** `instructionBudget` | **200 000 000** | `lua_sethook(L, hook, LUA_MASKCOUNT, hookInterval)`。`beginCall()` 把 `hookTicksLeft_` 设为 `instructionBudget / hookInterval` = **2000 次 hook 触发** |
| **时间预算** `timeBudgetMs` | **5000 ms** | 每次 hook 检查 `nowMs() - callStartMs_ > timeBudgetMs`。这是给"指令计数器走得很慢的昂贵 C 内部"兜底用的 |
| **hook 间隔** `hookInterval` | **100 000** 条指令 | `LUA_MASKCOUNT` 的 count |

**预算的作用范围是"每次受保护调用"**（`runString` / `callGlobal` / `callFunction`），
`beginCall()` 每次重置 `hookTicksLeft_` / `callStartMs_` / `limitHit_`，`endCall()` 摘掉 hook。
所以：**脚本加载本身**、**`plugin.onInit()`**、**每一个命令回调**（`CommandApi::trigger` 走
`sandbox->callFunction`）**各自**有一份完整预算。

超预算 → `raiseLimit()` 置 `limitHit_ = true` 并 `luaL_error("script aborted: instruction or time budget exceeded")`；
结果里 `stepOrTimeLimitHit = true`。

**测试用更紧的值**（`LuaPluginHostTests.cpp` 的 `tightLimits()`）：`instructionBudget = 1'000'000`、
`timeBudgetMs = 5'000`（内存上限保持 32 MiB）。

### 5.2 标准库白名单

**打开的**：

| 库 | 说明 |
| --- | --- |
| `_G`（base） | 但**移除了** `load` / `loadfile` / `dofile` / `require` / `package`（`lua_pushnil` + `lua_setglobal`） |
| `string` | |
| `table` | |
| `math` | |
| `utf8` | |
| `coroutine` | |
| `os`（**缩减版**） | 只有 `os.time()` / `os.clock()` / `os.date(fmt [, t])`。`os.date` 支持 `!` 前缀（UTC）、`%c` 被强制成稳定的 `"%Y-%m-%d %H:%M:%S"`（`%c` 依赖 locale）、第二参数是时间戳 |
| `print` | **重定向**到 `printSink_` → `services->log("[lua print] <line>")`；`services == nullptr`（无头加载）时是 no-op（不是空指针解引用） |

**从不打开的**：`io`（没有文件句柄）、`debug`（没有 VM 内省）、`package`（没有 `require`）。

**加载模式**：`luaL_loadbufferx(..., "t")` —— **只接受文本 chunk**。
`luaL_loadbuffer` 会接受首字节是 `0x1b` 签名的 chunk 并交给 undumper，那是白名单要堵的
最后一个逃逸口。

### 5.3 错误处理与栈深度守恒

`endCall(status)`：

| status | 处理 |
| --- | --- |
| `LUA_OK` | `ok = true` |
| `LUA_ERRMEM` | `memoryLimitHit = true`，错误文本 `out of memory (sandbox ceiling is %1 bytes)`，**`lua_pop(L_, 1)`** —— Lua 5.4 在内存错误时也会展开栈、只留下消息对象；不 pop 会让沙箱栈每次 OOM 上移一格，调用方自己的 pop 就会读错槽位 |
| `LUA_ERRRUN` / `LUA_ERRSYNTAX` / `LUA_ERRERR` | 用 `luaL_tolstring` 把抛出的**任何**值（数字、布尔也算）字符串化，`lua_pop(L_, 2)`，然后用正则 `^\[string "[^"]*"\]:\d+:\s*` **去掉位置前缀** —— 调用方要的是抛出的值，不是它的源位置 |
| 其它 | `Lua error status %1`，`lua_pop(L_, 1)` |

**栈深度守恒是硬契约**：`LuaSandbox::stackDepth()` 存在的唯一理由是让测试断言"每次调用
留下的栈深度和它找到的一样"。注释写得很直白：*"an error path that forgets to drop its
message shifts it by one every time, and the caller's own pops then read the wrong slots."*

**chunk 名**：`loadPlugin()` 用 `QStringLiteral("@%1").arg(info.absoluteFilePath())`，
`@` 前缀让 Lua 把错误位置报在文件里而不是 `[string "..."]`。

### 5.4 沙箱**不**防什么

- **不防 C++ 侧绑定对象出错**：`ide.*` 的实现直接调 `IdeServices*`；如果 `MainWindow`
  的实现有 bug，沙箱拦不住。
- **不防逻辑炸弹**：32 MiB / 2 亿指令 / 5 秒对一个恶意脚本来说足够做很多事（虽然做不了
  IO）。
- **不防 `LUA_REGISTRYINDEX` 里的 `impl` 指针被换掉** —— 但沙箱里没有 `debug` 库，
  脚本碰不到 registry。
- **`implOf()` 不校验类型**：任何能写 registry 的代码都能换掉那个 light userdata。

---

## 6. 快速索引：想做什么 → 用哪个函数

| 我想… | Lua | `IdeServices` |
| --- | --- | --- |
| 写日志 | `ide.log(...)` | `log` |
| 读/改当前文件内容 | `ide.editor.text()` / `setText` / `insert` | `editorText` / `setEditorText` / `insertAtCursor` |
| 跳到某行 | `ide.editor.gotoLine(n)`（0-based） | `gotoLine` |
| 改菜单/按钮文字 | `ide.ui.setMenuTitle` / `setActionText` | 同名 |
| 改快捷键 | `ide.ui.actionShortcut(id)` / `setActionShortcut(id, "Ctrl+Shift+K")` | 同名 |
| 改悬停提示 | `ide.ui.actionToolTip(id)` / `setActionToolTip(id, text)` | 同名 |
| 知道有哪些 id 可用 | `ide.ui.actionIds()` / `menuIds()` / `panelIds()` / `ide.status.itemIds()` / `ide.layout.ids()` / `ide.output.channelIds()` / `ide.editor.optionNames()` | `actionIds` / `menuIds` / `panelIds` / `statusItemIds` / `layoutIds` / `outputChannelIds` / `editorOptionNames` |
| 换图标 | `ide.ui.setActionIcon(id, file)`（相对脚本目录） | `setActionIcon` |
| 隐藏/显示按钮、菜单、面板、状态栏项 | `ide.ui.setActionVisible` / `setPanelVisible` / `ide.status.setItemVisible` / `setBarVisible` | 同名 |
| 换主题 | `ide.ui.setSyntaxColors{role=color}` | `setSyntaxColors` |
| 换编辑器字体 / 纸墨 | `ide.editor.setFont` / `setColors` | `setEditorFont` / `setEditorColors` |
| 开关编辑器的显示选项（行号 / 空白 / 折行等） | `ide.editor.optionNames()` / `option(name)` / `setOption(name, bool)` | `editorOptionNames` / `editorOption` / `setEditorOption` |
| 重排工作区 | `ide.layout.setSizes(id, {...})` / `setTabPosition` | `setLayoutSizes` / `setSidePanelTabPosition` |
| 调整菜单栏 / 工具栏顺序 | `ide.ui.menuBarIds()` / `setMenuBarOrder({...})` / `toolBarActionIds()` / `setToolBarActionOrder({...})` | `menuBarIds` / `setMenuBarOrder` / `toolBarActionIds` / `setToolBarActionOrder` |
| 汉化设置对话框 | `ide.ui.setWidgetTexts({ ["Settings"] = "设置", ... })` → boolean | `setWidgetTexts` / `removeWidgetTexts` |
| 读/写 IDE 偏好设置 | `ide.settings.get` / `set` / `clear` / `isSet` / `keys` | `settingValue` / `setSettingValue` / `clearSettingValue` / `settingIsSet` / `settingKeys` |
| 在状态栏显示一条消息 | `ide.status.show(text, ms)` | `showStatusMessage` |
| 在状态栏加自己的指示器 | `ide.status.addItem(id, text[, permanent])` → 记住返回的完整 id | `addStatusItem` |
| 往输出面板写东西 | `ide.output.openChannel(id, title)` → `append` / `clear` / `show` / `close` | `openOutputChannel` / `appendOutput` / `clearOutputChannel` / `showOutputChannel` / `closeOutputChannel` |
| 加一个菜单命令 | `ide.commands.register(id, label, fn)` / `registerIn(menuId, ...)` | `registerCommand` / `registerCommandIn` |
| 新建菜单 / 工具栏按钮 / 面板 / 对话框标签 | `ide.ui.addMenu` / `addMenuItem` / `addToolBarAction` / `addTextPanel` / `addDialogText` | 同名 `add*` / `removePluginUi` |
| 读项目树 / 大纲 / 类浏览器 / 页签 / 补全 / 调试器 / 查找栏 / 面包屑 / 编码 / EOL | `ide.view.*` | `projectTreeJson` / `outlineJson` / `classBrowserJson` / `tabTitles` / `completionStateJson` / `debuggerStateJson` / `findQuery` / `breadcrumbs` / `activeEncoding` / `activeLineEnding` |
| 主动还原图标 / 对话框译文 | `ide.ui.restoreActionIcon(id)` / `removeWidgetTexts()` | `restoreActionIcon` / `removeWidgetTexts` |
| 加一个代码片段 | `ide.snippets.register(id, body)` | （`registerCommand` + `insertAtCursor`） |

---

## 7. 现成的完整 Lua 插件范例

原 `plugins/ide/lua/zh-cn.lua` 已移除（内置简体中文现已统一迁至原生 Qt `src/LightCppApp/translations/lightcpp_zh_CN.{ts,qm}`）；下面保留它所演示的典型 Lua 语言包写法供第三方插件参考：

- 用 `plugin = { name, version, publisher, description }` 声明元数据；
- 在 `plugin.onInit()` 里遍历 `ide.ui.menuIds()` / `ide.ui.actionIds()` 能对上的 id，
  调 `setMenuTitle` / `setActionText`；
- 在 `applySettingsTexts()` 里调用 **已实现** 的 `ui.setWidgetTexts(settingsTexts)`
  （第 216 行），一次性提交设置对话框的译文；`type(ui.setWidgetTexts) ~= "function"`
  只是旧构建的兼容分支，当前构建不会走到；
- 文件头部的注释详细说明了**哪些 `tr()` 原文有意不收**（`"(built-in default)"` 会被
  `fontSpecOf()` 当成真实字体名写进配置；动态文案覆盖不到；工具名按惯例保留原文）。

设置对话框是打开时才在槽函数里栈上构造的，所以映射存在 host 里、等下次构造时套用；
`removeWidgetTexts(pluginName)` 在卸载时撤回映射，下一个新建对话框恢复原文
（已打开的模态对话框无法在卸载时重绘）。
