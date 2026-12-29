# 新增一项插件能力：操作指南

> 目标读者：要给 IDE 的插件能力面加一项新能力的人。
> 能力面的**现状清单**在 [plugin-api.md](plugin-api.md)；**为什么这样分层**在
> [ide-architecture.md](ide-architecture.md)；**改哪些文件、连带影响**在 [ownership.md](ownership.md)。
> 本文档只讲**怎么做**，并用 `ide.settings` 这一项真实能力作为完整范本走一遍。

---

## 0. 先记住三条铁律

1. **`IdeServices` 是白名单。** 插件能做的**全部**就是 `class IdeServices` 里声明的虚函数。
   `Plugin.hpp` 里写得很清楚：*"every method here is a whitelisted capability — plugins can
   do exactly this and nothing else. The interface grows with the IDE; new capabilities are
   added here, never by reaching into the window's internals."*
   想让插件能做新的事，只有两个选择：加虚函数（本文档），或者不加（插件做不到）。

2. **新增虚函数必须带默认 no-op 实现，不能写 `= 0`。**
   仓库里 13 个纯虚函数只覆盖最核心的一批（`log` / `editorText` / `setEditorText` /
   `actionIds` / `registerCommand` …），其余 50 个全都有默认实现。理由写在
   `removePluginCommands` 的注释里：*"The default does nothing, so simple hosts and test
   stubs stay unaffected."*
   写成 `= 0` 的后果：`tests/LightCppLuaTests/LuaPluginHostTests.cpp` 里的 `StubServices`
   立刻编译不过（它是"照真实契约做的迷你 host"）。

3. **会改 IDE 状态的能力必须记撤销日志。**
   Lua 插件可以热卸载。漏了撤销日志 = 禁用插件后 IDE 停留在被它改过的状态回不去。
   见 [plugin-api.md §4](plugin-api.md)。

---

## 1. 固定的改动面（5 个文件，缺一不可）

| # | 文件 | 角色 |
| --- | --- | --- |
| 1 | `src/LightCppPlugin/Include/LightCpp/Plugin/Plugin.hpp` | **声明**虚函数（带默认实现 + 边界语义注释） |
| 2 | `src/LightCppApp/Include/LightCpp/App/MainWindow.hpp` | **实现声明**（`override`） |
| 3 | `src/LightCppApp/Source/MainWindow.cpp` | **实现**（15670 行的巨型文件，放到同类能力旁边） |
| 4 | `src/LightCppLua/Source/LuaPluginHost.cpp` | **Lua 绑定**（`registerIdeApi()`）+ **撤销日志**（`UiTextUndo` + `restoreUiTexts()`） |
| 4b | `src/LightCppLua/Include/LightCpp/Lua/LuaPluginHost.hpp` | 顶部那段 `ide.*` API 清单注释 —— Lua 插件作者唯一的 API 文档 |
| 5 | `tests/LightCppLuaTests/LuaPluginHostTests.cpp` | **测试**（`StubServices` 加 stub + 加 `TEST`） |

**改漏任何一处的症状：**

| 漏了 | 症状 |
| --- | --- |
| 1 | 能力不存在 |
| 1 写成 `= 0` | 所有 stub host 编译不过 |
| 2 | 链接错误（`MainWindow` 变成抽象类） |
| 3 | C++ 插件能用，Lua 插件不能用 |
| 4 的 `addFunction` | Lua 插件用不了 |
| 4 的撤销日志 | Lua 插件能用，但**禁用后 IDE 回不到原状** |
| 4b | 文档漂移（新增能力必须同步更新，否则 Lua 插件作者看不到它） |
| 5 | 能力没有回归保护 |

---

## 2. 五个步骤

### 步骤 1 —— 在 `Plugin.hpp` 里声明

在 `class IdeServices` 里找到语义最接近的分组注释（`// --- logging ---` /
`// --- the active editor ---` / `// --- UI customization ---` / `// --- appearance ---` /
`// --- panels ---` / `// --- layout ---` / `// --- status bar ---` / `// --- settings ---` /
`// --- commands ---`），把新函数放进去。

```cpp
// --- panels -------------------------------------------------------------
/// The panel ids a plugin may address. Survivable across versions: an id
/// added later simply shows up in this list, and one a plugin does not
/// recognise is ignored by the setters rather than fatal.
[[nodiscard]] virtual QStringList panelIds() const { return {}; }
/// Current visibility, and the setter for it. A hidden panel keeps its
/// widget and its state — this is show/hide, not "remove".
[[nodiscard]] virtual bool panelVisible(const QString& id) const
{
    (void)id;
    return false;
}
virtual void setPanelVisible(const QString& id, bool visible)
{
    (void)id;
    (void)visible;
}
```

**必须做到的四件事：**

1. **默认实现是 no-op。** 参数用 `(void)param;` 消掉未使用警告（仓库里到处是这个写法，
   因为 `-Wall -Wextra -Werror` / `/W4 /WX` 全局开着）。
2. **getter 一律 `[[nodiscard]]`。** `IdeServices` 里无一例外。
3. **注释必须写清边界语义**，因为那是调用方唯一能依赖的契约。三个必须回答的问题：
   - 空返回值表示"未知"还是"未设置"？
   - 返回 `false` 时有没有副作用？
   - 什么输入被**刻意拒绝**？
   好的模板是 `settingValue` 的注释：
   > An empty string is unambiguous here: a JSON string value comes back quoted (`""`),
   > so nothing else produces zero characters.
4. **未知输入应该被忽略，而不是致命。** `setSyntaxColors` 的注释：
   > Unknown role names are ignored, so a plugin written for a newer build still loads.

### 步骤 2 —— 在 `MainWindow.hpp` 里声明 `override`

`MainWindow` 同时继承两个基类：

```cpp
class MainWindow : public QMainWindow, public LightCpp::Plugin::IdeServices {
    Q_OBJECT
public:
    // --- LightCpp::Plugin::IdeServices (the plugin-facing IDE surface) -----
    void log(const QString& message) override;
    ...
```

把新声明放在那个 `// --- LightCpp::Plugin::IdeServices` 注释块下面，按功能分组。
如果实现需要辅助函数（比如 `statusItemWidget()` / `statusItemIsPermanent()`），也在这里声明，
并写清它们是给谁用的。

### 步骤 3 —— 在 `MainWindow.cpp` 里实现

**先 grep 一个同类能力的实现位置，把新函数放到它旁边。** `MainWindow.cpp` 有 12398 行，
`IdeServices` 的实现大致分布（快照，会漂）：

| 行区间 | 内容 |
| --- | --- |
| ~2106–2149 | logging + editor |
| ~2151–2273 | action / menu |
| ~2275–2379 | appearance |
| ~2381–2466 | panels |
| ~2468–2840 | settings（含匿名 namespace 里的 8 个 JSON / 点路径辅助函数） |
| ~2842–2895 | commands |
| ~2890–3230 | status bar + layout |
| ~3332–3420 | `createActions()` |
| ~4020–4086 | action id 表 + `createMenuBar()` |

**实现时的三条纪律：**

1. **未知 id → 写一条日志，不要抛异常、不要崩。** 统一格式：
   `log(tr("Plugin: no <thing> named %1").arg(id));`
2. **"隐藏"不等于"删除"。** id 必须保持可寻址，之后 `set*(id, true)` 能把同一个条目找回来。
   `setActionVisible` 的注释解释了为什么两个都要查：
   > A menu id names the QMenu, not its menuAction — setObjectName() on a menu does not
   > reach the action that owns it. Without this branch,
   > `ide.ui.setActionVisible("menuGit", false)` would silently do nothing.
3. **需要跨调用记住的"原值"要存成成员。** 因为有些东西**无法从结果反推**：
   - `QIcon` 无法从路径反推 → `pluginIconSnapshot_`（`QHash<QString,QIcon>`）
   - 可见性没有 getter → `statusItemsHidden_`（`QSet<QString>`）
   - 状态栏 widget 的 parent 不能告诉你它是否还在栏里（`removeWidget()` 不改变 parent）
     → 也是 `statusItemsHidden_`
   - 插件装的主题要留给之后新开的标签页 → `syntaxColors_` / `editorFont_` /
     `editorBackground_` / `editorForeground_`

### 步骤 4 —— 在 `LuaPluginHost.cpp` 里绑定 + 记账

**4.1 绑定。** 在 `registerIdeApi()` 的 `luabridge::getGlobalNamespace(L)` 链里，
找到合适的子命名空间，加一条 `.addFunction(...)`：

```cpp
.beginNamespace("ui")
    .addFunction("panelVisible",
                 [impl](const std::string& id) {
                     return impl->ui.panelVisible(id);
                 })
    .addFunction("setPanelVisible",
                 [impl](const std::string& id, bool visible) {
                     impl->ui.setPanelVisible(id, visible);
                 })
.endNamespace()
```

- **是点号形式。** LuaBridge *命名空间* 上的自由函数才能 `ide.ui.setMenuTitle(...)`；
  LuaBridge *类* 成员只能通过实例 userdata 的 `__index` 用冒号调用
  （`ide.ui:setMenuTitle(...)`）。冒号形式**不受支持**，会变成参数错误。
- **lambda 捕获 `impl`（`LuaPlugin::Impl*`）是安全的**：`Impl` 是堆分配、永不移动的，
  而且**比 `lua_State` 活得久**（state 在 `releaseState()` 里关闭，`Impl` 之后才析构）。
- **必须在 builder 链关闭之前加。** 链一关，LuaBridge 就把命名空间封住了。
- **这里不许抛 C++ 异常。** 上游默认 `LUABRIDGE_SAFE_LUA_C_EXCEPTION_HANDLING = 0`
  会让异常穿过 Lua C 栈帧；被拒绝的参数要走 `luabridge::raise_lua_error`（和
  `luaL_error` 同一条 longjmp 路径）。

**4.2 什么时候必须注册成 `lua_CFunction` 而不是 lambda。** 两种情况：

| 情况 | 例子 | 原因 |
| --- | --- | --- |
| **要返回一个字符串数组** | `ui.actionIds` / `ui.menuIds` / `ui.panelIds` / `settings.keys` / `layout.ids` / `status.itemIds` | **LuaBridge3 没有 `std::vector` 转换器**。C 函数可以自己 push 一个 table 并返回它的长度 —— 正好是 `ipairs` 需要的 1-based 数组 |
| **要在 JSON 文本和原生 Lua 值之间转换** | `settings.*` 全部 5 个 | 两边都没有 LuaBridge 转换器 |
| **要返回一个"字符串或 nil"**（不是 `std::string`） | `status.addItem` | 需要 `lua_pushnil` 而不是空串 |
| **要返回整数数组** | `layout.sizes` | 同 `std::vector` |

`lua_CFunction` 的写法（以 `luaSettingGet` 为例）：

```cpp
int luaSettingGet(lua_State* L)
{
    LuaPlugin::Impl* impl = implOf(L);
    const char* key = luaL_checkstring(L, 1);
    if (impl == nullptr) {
        lua_pushnil(L);
        return 1;
    }
    pushJsonAsLua(L, QString::fromUtf8(impl->settings.json(key)), 0);
    return 1;
}
```

**`lua_CFunction` 怎么拿到 `Impl`**：`addCFunction` 不能带 upvalue，所以
`registerIdeApi()` 把它以 light userdata 存进 `LUA_REGISTRYINDEX` 的固定键
`"lightcpp.lua.impl"`，`implOf(L)` 去取：

```cpp
LuaPlugin::Impl* implOf(lua_State* L)
{
    lua_pushlightuserdata(L, const_cast<char*>(kImplRegistryKey));
    lua_rawget(L, LUA_REGISTRYINDEX);
    auto* impl = static_cast<LuaPlugin::Impl*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return impl;
}
```

**每个 C 函数都必须处理 `impl == nullptr`**（无头加载 / 卸载后），返回"空"结果而不是解引用。

**4.3 记账（会改 IDE 状态的能力必做）。**

在 `struct UiTextUndo` 里加字段，在 `LuaPlugin::Impl` 的 `restoreUiTexts()` 里加回放，
在 `XxxApi::setXxx()` 里加记账。先选对记账策略（详见
[plugin-api.md §4.5](plugin-api.md)）：

| 情况 | 策略 | 例子 |
| --- | --- | --- |
| 链式文本改写 | **每次都记，回放逆序** | `menuTitles` / `actionTexts` / `statusItemTexts` |
| 整文档级改写 | **只快照一次** | `syntaxColorsBefore` / `fontFamilyBefore` / `backgroundBefore` / `statusBarVisibleBefore` / `tabPositionBefore` |
| "隐藏"类 | **只记隐藏 + 每 id 去重** | `hiddenPanels` + `hiddenPanelIds` / `hiddenStatusItems` + `hiddenStatusItemIds` |
| "写了同一个 key 多次" | **每 key 只记第一次** | `settings` + `settingKeysSeen`（`noteSetting()` 见到已见过的 key 直接返回） |
| 无法把旧值写回去 | **记"发生了什么"，回放时调专用 restore 调用** | `visuals`（Icon 靠 `restoreActionIcon`，Visibility 靠 `setActionVisible`） |

**回放顺序**：文本类逆序 → 整文档快照 → 面板/状态栏项 → 设置（逆序）→
状态栏加的项（**先删**，再回放文本）→ 布局 → 状态消息。
每一处顺序在代码里都有注释解释理由，照抄时把理由一起抄。

**回放结尾必须是 `uiUndo = UiTextUndo();`** —— 这让 `restoreUiTexts()` 幂等
（它有三个调用点：正常 `shutdown()`、`onInit` 失败、脚本加载失败）。

**4.4 接线。** 在 `LuaPluginHost::loadPlugin()` 里把 `services` 和 `undo` 指针接上：

```cpp
impl->settings.services = services;
impl->settings.undo = &impl->uiUndo;
```

（`LogApi` / `EditorApi` / `UiApi` / `CommandApi` / `SnippetApi` / `LayoutApi` /
`StatusApi` 都在这里接。**漏了这一步 = 所有调用静默变成 no-op**，因为每个
`XxxApi` 方法开头都是 `if (services == nullptr) return;`。）

**4.5 更新 `LuaPluginHost.hpp` 顶部的 `ide.*` 清单注释。** 那是 Lua 插件作者唯一的
API 文档 —— 漏了就是能力对脚本作者不存在。清单按命名空间分组，每个函数一行，
签名后跟一句语义或坑。

### 步骤 5 —— 在 `LuaPluginHostTests.cpp` 里加用例

`StubServices` 是"照真实契约做的迷你 host"（文件顶部有 `stubSplitPath` /
`stubParseJson` / `stubCompactJson` / `stubValueAtPath` / `stubSetAtPath` /
`stubRemoveAtPath` / `stubIsWritablePath` / `stubCollectKeys` / `stubMerge`，
还有 `baseLayer` + `ownLayer` 两层配置）。文件顶部的注释说明了标准：

> The real host reads and writes JSON documents; the stub does the same thing in miniature
> so the tests exercise the same contract (dot paths, JSON text values, a writable layer
> distinct from the effective view) instead of a simplified one that would let a wrong
> conversion pass.

**新能力的 stub 必须照这个标准写。** 一个"简化版 stub"（比如把设置存成
`QHash<QString,QString>` 而不是两层 JSON）会让错误的转换蒙混过关。

至少要覆盖的四类用例：

| 类别 | 例子（`ide.settings` 的现成用例） |
| --- | --- |
| **正常读** | `SettingsAreReadAsNativeLuaValues` —— 值回来是原生 Lua 值，不是 JSON 文本；未知路径是 `nil`；整数值是 Lua integer；容器路径返回 table |
| **正常写** | `SettingsAreWrittenFromNativeLuaValues` —— 整数不变成 `45.0`；Lua 数组→JSON 数组、Lua map→JSON 对象；`nil`→JSON `null`（不是删键） |
| **枚举 + 状态** | `SettingsEnumerateLeafPathsAndReportWhatIsStated` —— 只列叶子、不含文档头；`isSet` 与 `get` 是两个不同的问题 |
| **拒绝** | `SettingsRefusePluginManagementAndHeaderWrites`（6 个拒绝路径，一个都没写进去）、`SettingsRejectValuesJsonCannotHold`（`pcall` 能捕获，own 层仍为空） |
| **撤销** | `UnloadingAPluginPutsSettingsBack` —— 未声明过的 key 被 `clear` 而不是被钉住；写了两次的 key 回到脚本运行**之前**的值 |

---

## 3. 完整范本：`ide.settings`

这是仓库里最完整、最值得照抄的一项能力（快照：5 个虚函数 → 5 个 `lua_CFunction` →
`UiTextUndo` 的 `settings` / `settingKeysSeen` + `noteSetting()` → 6 个 `TEST`）。

### 3.1 `Plugin.hpp` 的 `// --- settings ---` 段

```cpp
// --- settings -----------------------------------------------------------
//
// The IDE's preferences document, addressed by dot path: the JSON key
// "files.longLineMode", "languageService.clangd.completion",
// "performance.largeFile.indexDisabledAboveMB". The paths are the ones
// the config files on disk already use, so what a plugin reads here is
// what a user would hand-edit.
//
// Values cross this boundary as **compact JSON text**, not as typed
// variants: one mechanism covers strings, numbers, booleans, null,
// arrays and objects, and a host that grows a new preference does not
// need a new virtual. `"scroll"`, `30`, `true`, `null`, `[]` and
// `{"id":"sh"}` are all valid; anything that is not parseable as a
// single JSON value is refused.

[[nodiscard]] virtual QStringList settingKeys() const { return {}; }
[[nodiscard]] virtual QString settingValue(const QString& key) const { (void)key; return {}; }
[[nodiscard]] virtual bool settingIsSet(const QString& key) const { (void)key; return false; }
virtual bool setSettingValue(const QString& key, const QString& jsonValue)
{ (void)key; (void)jsonValue; return false; }
virtual bool clearSettingValue(const QString& key) { (void)key; return false; }
```

**为什么这一段是范本：**

- **每个 getter 的注释都回答了"空/假是什么意思"**：`settingValue` 解释空串为什么无歧义
  （JSON 字符串回来带引号，所以没有别的东西能产生 0 个字符）；`settingIsSet` 解释
  "unset" 的定义（"the value merely coming from a lower layer or a struct default"
  不算 set）；`setSettingValue` 列出**全部三种拒绝原因**。
- **明确写出被刻意拒绝的东西**：`plugins.disabled` / `plugins.pendingDeletes`
  —— *"which plugins run is the user's decision, not something a plugin gets to decide
  about itself or its neighbours."*
- **边界用 JSON 文本而不是类型化变体，理由写在段首**（见 3.5）。

### 3.2 `MainWindow.hpp`

```cpp
[[nodiscard]] QStringList settingKeys() const override;
[[nodiscard]] QString settingValue(const QString& key) const override;
[[nodiscard]] bool settingIsSet(const QString& key) const override;
bool setSettingValue(const QString& key, const QString& jsonValue) override;
bool clearSettingValue(const QString& key) override;
/// The preferences document the IDE itself writes, as one object; false
/// when the file holds none (which means "this layer states nothing").
[[nodiscard]] bool readOwnPreferencesDocument(QJsonObject& out) const;
/// Apply `mutate` to that document, write it back, re-read the config and
/// re-apply it so the running UI sees the change immediately.
bool writeOwnPreferencesDocument(const std::function<bool(QJsonObject&)>& mutate);
```

注意 `readOwnPreferencesDocument` / `writeOwnPreferencesDocument` **不是** `IdeServices`
的一部分（没有 `override`）—— 它们是 `MainWindow` 的公开辅助，给测试和未来其他调用方用。
**这种"实现细节提升为公开辅助"的做法值得照抄**：它让 `setSettingValue` 的实现保持短，
也让它可测。

### 3.3 `MainWindow.cpp`

**匿名 namespace 里的 8 个辅助函数**（都带解释"为什么"的注释）：

| 函数 | 关键点 |
| --- | --- |
| `compactJson(QJsonValue)` | `Undefined` → 空串。**用"包一层单元素数组再脱括号"** 拿到 Qt 自己的转义和数字格式，不用为每种类型手写序列化器 |
| `parseJsonValue(text, bool* ok)` | 同样包数组。**要求结果恰好一个元素**，否则 `"1,2"` 会混过去 |
| `splitSettingPath(key)` | 空 key / 空段（`files..mode`）/ 首尾点 → 空列表 = "不是路径" |
| `valueAtPath(root, path)` | **未找到必须返回 `Undefined`** —— 默认构造的 `QJsonValue` 是 `Null`，而 `null` 是一个必须保持可达的合法设置值 |
| `setAtPath(root, path, value)` | **从叶子往上重建**：`QJsonObject` 的非 const `operator[]` 返回代理不是引用，指针带不下去。中间层缺失就创建；已存在但不是对象就**替换**（`files.encoding.default` 必须能写，即使文件里 `"encoding": 3`） |
| `removeAtPath(root, path)` | **父对象即使变空也留着** —— 空对象被宽松 loader 读成"什么都没声明"，往上剪枝会误删插件没看过的兄弟键 |
| `collectSettingKeys(object, prefix, out)` | 数组和对象**都算叶子**（合并规则是"数组整体替换"，内部没有可寻址的东西）。文档头 `"type"` / `"id"` 在顶层被跳过 |
| `isWritableSettingPath(path)` | 拒绝空路径、顶层 `"type"` / `"id"`、以及 `path.first() == "plugins"` |

**五个虚函数的实现要点：**

- `settingKeys()`：来源**两处** —— `toJson(settings_->preferences())`（有效视图）
  **加上** `readOwnPreferencesDocument()`（IDE 自己那层的原始文档），因为模型会丢掉它
  表示不了的键。最后 `removeDuplicates()` + `sort()`。
- `settingValue()`：先查序列化模型（**权威**，UI 显示的就是它）；未命中**再回退到原始层**。
  注释解释了这个回退的精确边界：
  > it drops what it cannot represent — a plugin's own block, or a FontSpec left unset —
  > so a plugin that wrote such a key would read back nothing. Falling back to the raw layer
  > for exactly those keys keeps read-your-write, without letting a hand-written value the
  > loader rejected pass for the effective one.
- `settingIsSet()`：**只看 IDE 自己那一层**（`readOwnPreferencesDocument` 失败 → `false`）。
  这是"unset"的定义，也是 `clearSettingValue()` 撤销的东西。
- `setSettingValue()`：先 `isWritableSettingPath`（拒绝 → 日志 + `false`），再
  `parseJsonValue`（失败 → 日志 + `false`），最后 `writeOwnPreferencesDocument(setAtPath)`。
- `clearSettingValue()`：**移除一个这一层从未声明过的键不算失败**：
  > the caller asked for "this layer says nothing about this setting" and that already holds.

**`writeOwnPreferencesDocument()` 的收尾很关键**：

```cpp
if (!LightCpp::Settings::SettingsStore::writeDocument(path, rewritten)) { ... return false; }
if (settings_ != nullptr) {
    settings_->reload();
}
applyPreferences();
return true;
```

注释：*"the UI keeps its own copy and would otherwise keep showing the start-up values
until the next launch."* —— **写盘之后必须重新读 + 重新应用**，否则改动要下次启动才可见。

### 3.4 `LuaPluginHost.cpp`

**`SettingsApi` 绑定对象**（只暴露原始 JSON 文本，转换在 C 函数里做）：

```cpp
class SettingsApi {
public:
    SettingsApi() : services(nullptr), undo(nullptr) {}
    std::vector<std::string> keys() const;
    bool isSet(const std::string& key) const;
    /// The raw JSON text the host holds, or an empty string for an unknown
    /// key. Used by the C functions, which decode it themselves.
    std::string json(const std::string& key) const;
    bool setJson(const std::string& key, const std::string& json);
    bool clear(const std::string& key);

    ::LightCpp::Plugin::IdeServices* services;
    UiTextUndo* undo;
};
```

**为什么 `SettingsApi` 不直接返回/接收原生值**：因为 LuaBridge 没有 JSON 转换器。
它只做"QString ↔ std::string"，把 JSON↔Lua 留给 C 函数。

**`SettingsApi::setJson()` —— 记账的范本：**

```cpp
bool SettingsApi::setJson(const std::string& key, const std::string& json)
{
    if (services == nullptr) { return false; }
    const QString settingKey = QString::fromStdString(key);
    // Journal before writing, and only the first write per key: the unwind
    // has to reach the state from before the script ran, not the script's own
    // earlier attempt. "Was it set?" and "what did it say?" are both asked
    // now, because after the write the answer to the first is always yes.
    if (undo != nullptr) {
        undo->noteSetting(settingKey, services->settingValue(settingKey),
                          services->settingIsSet(settingKey));
    }
    return services->setSettingValue(settingKey, QString::fromStdString(json));
}
```

`clear()` 完全对称（也记 `noteSetting`）。

**`UiTextUndo` 的设置部分：**

```cpp
/// One setting this script wrote, with what the layer said before. Only
/// the first write per key is journaled: a script that sets the same key
/// twice must unwind to the value from before the script ran, not to its
/// own first attempt.
struct SettingEntry {
    QString key;
    QString jsonBefore;      // meaningful only when existedBefore is true
    bool existedBefore = false;
};
QList<SettingEntry> settings;
QSet<QString> settingKeysSeen;

void noteSetting(const QString& key, const QString& jsonBefore, bool existedBefore)
{
    if (settingKeysSeen.contains(key)) { return; }
    settingKeysSeen.insert(key);
    settings.append(SettingEntry{key, jsonBefore, existedBefore});
}
```

**`restoreUiTexts()` 的设置回放（逆序 + `clear` vs `set` 的区分）：**

```cpp
// Settings last, and in reverse order: a script that wrote the same
// key twice unwinds to the value from before the script ran. A key
// the layer did not state before is cleared rather than written, so
// the layer underneath keeps winning instead of being pinned to a
// value the user never chose.
for (auto it = uiUndo.settings.crbegin(); it != uiUndo.settings.crend(); ++it) {
    if (it->existedBefore) {
        services->setSettingValue(it->key, it->jsonBefore);
    } else {
        services->clearSettingValue(it->key);
    }
}
```

**5 个 `lua_CFunction` + JSON↔Lua 转换层**：

```cpp
constexpr int kMaxSettingDepth = 32;   // 防自引用 table 无限递归
QJsonValue parseJsonValue(const QString& text);        // 空串 → Undefined
QString compactJson(const QJsonValue& value);           // Undefined → 空串
bool isLuaArray(lua_State* L, int index);               // key 恰好 1..n；空表算数组
bool luaValueToJson(lua_State* L, int index, int depth, QJsonValue& out);
void pushJsonValueAsLua(lua_State* L, const QJsonValue& value, int depth);
void pushJsonAsLua(lua_State* L, const QString& text, int depth);   // 空串 → nil
int luaSettingKeys(lua_State* L);
int luaSettingGet(lua_State* L);
int luaSettingSet(lua_State* L);
int luaSettingClear(lua_State* L);
int luaSettingIsSet(lua_State* L);
```

注册（**全部 `static_cast<lua_CFunction>`**）：

```cpp
.beginNamespace("settings")
    // Registered as plain Lua C functions: the values they move
    // are JSON text on the host side and native Lua values on
    // the script side, and neither has a LuaBridge converter.
    .addFunction("keys",  static_cast<lua_CFunction>(&luaSettingKeys))
    .addFunction("get",   static_cast<lua_CFunction>(&luaSettingGet))
    .addFunction("set",   static_cast<lua_CFunction>(&luaSettingSet))
    .addFunction("clear", static_cast<lua_CFunction>(&luaSettingClear))
    .addFunction("isSet", static_cast<lua_CFunction>(&luaSettingIsSet))
.endNamespace()
```

**接线**（`LuaPluginHost::loadPlugin()`）：

```cpp
impl->settings.services = services;
impl->settings.undo = &impl->uiUndo;
```

### 3.5 `LuaPluginHostTests.cpp` 的 6 个用例

| 用例 | 断言了什么 |
| --- | --- |
| `SettingsAreReadAsNativeLuaValues` | `mode=scroll`（无引号）、`autoSave=false`（真布尔）、`seconds=30` 且 `math.type(...) == "integer"`、`missing=nil`、`type(s.get("files")) == "table"` |
| `SettingsAreWrittenFromNativeLuaValues` | 6 次 `set` 全部返回 `true`（任何 `=false` 都失败）；`autoSaveSeconds` 写进去是 `45` 不是 `45.0`；Lua 数组→JSON 数组、Lua map→JSON 对象；`nil` → `isNull()`（不是删键） |
| `SettingsEnumerateLeafPathsAndReportWhatIsStated` | `count=6`、精确的排序后 key 列表（不含 `type` / `id`）、`statedBefore=false` → `statedAfter=true`（证明 `isSet` 和 `get` 是两个问题） |
| `SettingsRefusePluginManagementAndHeaderWrites` | 6 个拒绝路径全部 `=false`、`refusedSettings.size() == 6`、`ownLayer.isEmpty()`（**什么都没写进去**） |
| `SettingsRejectValuesJsonCannotHold` | `pcall` 能捕获、错误是字符串、`ownLayer.isEmpty()`（**不是写了一半**） |
| `UnloadingAPluginPutsSettingsBack` | 未声明过的 key 走 `clear`（`clearedSettings` 含它）；写了两次的 key 回到脚本运行**之前**的 `30` |

---

## 4. 踩过的坑（**每一条都有代码注释作证**）

### 坑 1：边界为什么传 JSON 文本而不是类型化变体

`Plugin.hpp` 的 `// --- settings ---` 段首：

> Values cross this boundary as **compact JSON text**, not as typed variants: one
> mechanism covers strings, numbers, booleans, null, arrays and objects, and **a host that
> grows a new preference does not need a new virtual.** `"scroll"`, `30`, `true`, `null`,
> `[]` and `{"id":"sh"}` are all valid; anything that is not parseable as a single JSON
> value is refused.

**收益**：偏好项会不断增长（`files.*` / `languageService.clangd.*` /
`performance.largeFile.*` / `run.terminals` / 插件自己的块 …）。用类型化变体意味着每加一种
形状就要加一个虚函数 + 一个 Lua 绑定 + 一个 stub + 一批测试。用 JSON 文本，**五个虚函数
覆盖了所有形状**，host 加新偏好项时插件侧零改动。

**代价**：需要一层转换，而转换有陷阱：

- **`QJsonDocument` 顶层只解析对象和数组。** 所以裸标量（`"scroll"` / `30` / `true` /
  `null`）要**包一层数组再脱括号**。`MainWindow.cpp` 和 `LuaPluginHost.cpp` 各自实现了
  一份 `compactJson` / `parseJsonValue`。
- **必须要求"恰好一个元素"。** 否则 `"1,2"` 会被解析成两个值混过去。
- **`Undefined` 和 `Null` 必须分清。** 默认构造的 `QJsonValue` 是 `Null`，而 `null` 是
  一个必须保持可达的合法设置值。所以"未找到"必须显式返回
  `QJsonValue(QJsonValue::Undefined)`。
- **空串是无歧义的"没有这个键"**，因为 JSON 字符串值回来带引号（`""` 是 2 个字符），
  没有别的东西能产生 0 个字符。

### 坑 2：Lua 侧为什么要转成原生值

`LuaPluginHost.cpp` 的 `ide.settings` 段：

> The services boundary speaks JSON text (see IdeServices' settings block). **A script must
> not have to**: `ide.settings.get("files.longLineMode")` returns the Lua string `scroll`,
> not the five characters `"scroll"`.

**如果直接把 JSON 文本给脚本**，每个脚本都得自己写 JSON 解析器，而且会写出
`if s.get("general.autoSave") == "false" then` 这种把字符串当布尔的 bug。所以：

- `get` 推**原生 Lua 值**：字符串 / 整数 / 浮点 / 布尔 / `nil` / 数组 table / 映射 table。
- **整数值用 `lua_pushinteger`**（`|n| < 9e15` 且无小数部分时），所以 `autoSaveSeconds`
  能直接做算术，不走浮点往返。
- **未知键推 `nil`**，不是错误也不是空串 —— 这是脚本读缺失设置时期待的东西。
- `set` 收**原生 Lua 值**，所以 `nil` → JSON `null`（**不是删键**，删键是 `clear` 的事）。
- **整数写成 `45` 不是 `45.0`** —— Qt 写整 double 不带小数点，而有些读取方会把 `45.0`
  当字符串、有些当浮点。
- **JSON 装不下的值（function / userdata / 非字符串 key 的 table / 嵌套超过 32 层）
  → 抛可捕获的 Lua 错误**，而不是写一半。理由写在 `luaValueToJson` 的注释里：
  *"A non-string key has no JSON spelling; refusing beats inventing one, and the caller
  sees a Lua error rather than a half-written setting."*

**Lua table 是数组还是对象是 JSON 唯一的歧义**，规则（`isLuaArray`）：

- key 恰好是 `1..n` → 数组。
- **空 table → 数组**（里面没有东西能说不是，而 `[]` 是唯一能往返的读法）。
- **序列上叠了命名 key → 对象**（JSON 装不下两者，丢掉任何一半都是静默丢数据）。

### 坑 3：为什么枚举类函数必须注册成 `lua_CFunction`

`registerIdeApi()` 里 `ui.actionIds` 上方的注释：

> Enumeration. Registered as a plain Lua C function (not a LuaBridge lambda) because
> **LuaBridge3 has no `std::vector` converter** and a C function may push a table and
> return its length — exactly the 1-based array `ipairs` needs. **Being inside the builder
> chain is what keeps the member writable: once the chain closes, LuaBridge seals the
> namespace.**

`settings.*` 上方的注释（理由不同）：

> Registered as plain Lua C functions: the values they move are **JSON text on the host
> side and native Lua values on the script side, and neither has a LuaBridge converter.**

**`lua_CFunction` 的两个额外约束：**

1. **不能带 upvalue**（`addCFunction` 不支持），所以必须通过 `LUA_REGISTRYINDEX` 的固定键
   `"lightcpp.lua.impl"` 找回 `Impl`。
2. **必须自己处理 `impl == nullptr`**（无头加载 / 卸载后），返回"空"结果而不是解引用。
   `luaActionIds` 的写法：`*out = empty`；`luaSettingGet` 的写法：`lua_pushnil(L); return 1;`。

**`pushIdArray` 是共用的 helper**（1-based）：

```cpp
int pushIdArray(lua_State* L, const std::vector<std::string>& ids)
{
    lua_createtable(L, static_cast<int>(ids.size()), 0);
    int index = 1;
    for (const std::string& id : ids) {
        lua_pushlstring(L, id.data(), id.size());
        lua_rawseti(L, -2, index++);
    }
    return 1;
}
```

### 坑 4：默认实现不能是 `= 0`

见第 0 节铁律 2。具体后果：`StubServices` 编译不过。
`IdeServices` 里 13 个纯虚 vs 50 个带默认实现，这个比例本身就是证据。

### 坑 5：`QIcon` / 可见性 / 状态栏 widget 无法从结果反推

- **`QIcon` 不能变回路径。** 所以 `setActionIcon` 只记"这个 id 的图标被设过"，
  回放时调 `restoreActionIcon(id)`，host 从 `pluginIconSnapshot_` 里取。
  `MainWindow::setActionIcon` 的注释：
  > Built-in actions carry `QIcon::fromTheme()` icons, which cannot be rebuilt from a path —
  > without this snapshot `restoreActionIcon()` would have nothing to put back and a
  > disabled plugin would leave the toolbar blank.
- **可见性没有 getter。** 所以恢复**假定原本可见**（`noteVisible(key, true)`）。
- **状态栏 widget 的 parent 不能告诉你它是否还在栏里**（`removeWidget()` 不改变 parent），
  所以 host 另存一个 `statusItemsHidden_`。注释：
  > removeWidget() does not reparent, so a widget's parent cannot tell whether it is still
  > in the bar — only this can, and re-inserting without it would double-insert.

### 坑 6：LuaBridge 的点号 vs 冒号

`LuaPluginHost.cpp` 的 `ide` 段：

> Registered with LuaBridge 3. Every member is a free function on a LuaBridge namespace,
> which is what makes the documented dot invocation work (`ide.ui.setMenuTitle(...)`).
> A LuaBridge *class* member would only be reachable through an instance userdata's
> `__index`, i.e. as colon invocation (`ide.ui:setMenuTitle(...)`); the old closures took
> both forms, and the colon form went with them — **the contract never promised it.**

**照抄时永远用 `.addFunction` 挂在 `beginNamespace(...)` 上，不要用 `beginClass`。**

### 坑 7：不要在 `ide` 绑定里抛 C++ 异常

`LuaPluginHost.cpp` 的 `ide` 段：

> Nothing here may throw a C++ exception: upstream's default configuration
> (`LUABRIDGE_SAFE_LUA_C_EXCEPTION_HANDLING` is 0) lets an exception unwind straight through
> a Lua C frame, so a rejected argument goes out through `raise_lua_error`, which is the
> same longjmp path as the `luaL_error` it replaced.

### 坑 8：回调的生命周期

`ide.commands` 的回调以 `LUA_REGISTRYINDEX` 引用保存（保持 Lua 函数存活），
`releaseState()` 里 `luaL_unref` 全部释放。

`ide.snippets` 的回调**不持有 Lua 状态**，所以它本可以在脚本消失后继续工作 ——
因此它共享一个 `std::shared_ptr<bool> active` 令牌：

> The callback holds the lifetime token, not the plugin's storage: the command registry may
> fire it long after the script was unloaded, and it has to become a no-op rather than write
> through a dead plugin.

（对比：`registerCommandCallback` 的回调捕获 `this`（`CommandApi*`）+ index，
靠 `commands.active = false` 关掉。**如果你的新能力要注册长寿命回调，想清楚它捕获什么、
谁负责让它在卸载后变成 no-op。**）

### 坑 9：脚本加载时 `plugin.name` 还不知道

`loadPlugin()` 的注释：

> Commands registered at load time carry the file name as their owner — `plugin.name` is
> only known after the script has run.

所以命令所有者名是**文件名 stem**，不是 `plugin.name`。这也是为什么
`PluginManager::registerPlugin()` 在 `initialize()` 失败时**既**让 Lua 宿主用 stem 清一次、
**又**自己用 `plugin->name()` 清一次（覆盖两者不同的情况，重复删除是 no-op）。

### 坑 10：`ide.log` 是唯一不能用类型签名描述的成员

```cpp
.addFunction("log", [impl](lua_State* state) {
    logArguments(impl->log.services, state);
})
```

它自己读栈（`lua_gettop` 必须在循环前取，因为 `luaL_tolstring` 会 push），
用 `luaL_tolstring` 把任何值字符串化，参数间用 `\t` 分隔。
**如果你的新能力需要变参或"接受任何值"，照这个模式写，不要试图用 LuaBridge 的类型签名。**

### 坑 11：`setPanelVisible` 的回放注释与实现不符（现存问题，别照抄）

`restoreUiTexts()` 里这段：

```cpp
// A panel the script hid comes back — but only one that was visible
// when it started, which is what "restore" means for something the
// user may have closed themselves.
for (const UiTextUndo::Entry& panel : uiUndo.hiddenPanels) {
    services->setPanelVisible(panel.id, true);
}
```

注释说"只有启动时可见的才恢复"，但**实现是无条件 `setPanelVisible(id, true)`**，
而且 `UiApi::setPanelVisible` 记账时写的是 `Entry{key, QString()}` ——
`Entry.text` 是空的，**原本的可见性根本没被记下来**。
实际后果：**用户在插件运行期间自己关掉的面板，卸载插件时会被重新打开。**
（对比：状态栏消息那一条**做了**这个检查 —— `services->statusMessage() == lastStatusMessage`。）

**写新能力时：注释里承诺的语义必须和实现一致；如果语义是"只恢复原本可见的"，
就得在记账时把原始可见性存下来并在回放时判断。**

### 坑 12：host 加了命名空间的 id，脚本拿到的和传进去的不是同一个

`ide.status.addItem` / `ide.output.openChannel` 传进去的是裸 id，host 内部拼成
`<plugin>.<id>` 存起来；`statusItemIds()` / `outputChannelIds()` 返回的、以及
`itemText` / `setItemText` / `itemVisible` / `setItemVisible` 寻址用的，**都是拼好的完整
id**。所以只要一个 mutator 自己再拼一次命名空间，最自然的往返就会静默失败：

```lua
local mine = ide.status.addItem("build", "idle")   -- "myplugin.build"
ide.status.removeItem(mine)   -- host 去删 "myplugin.myplugin.build"，什么都没发生
```

**规则：凡是返回或枚举带命名空间 id 的能力，它的 mutator 必须先剥前缀再拼。**
`LuaPluginHost.cpp` 里的 `bareId(pluginName, id)` 就是干这个的，`StatusApi::removeItem`
和 `OutputApi` 的五个 mutator 都过它。回归测试是
`LuaPluginHost.NamespacedIdsAreAcceptedByEveryMutator` —— 把 `bareId` 改回空操作，
它会失败并把翻倍的前缀打印出来。

**这类 bug 单测抓得住的前提是：测试得真的走一遍往返。** 原有测试只用裸 id 调
`removeItem`，所以这个缺陷活到文档复核才被发现。

### 坑 13：有些对象在插件加载时还不存在

设置对话框是 `onSettings()` 里的栈上局部对象 —— 插件在 `onInit()` 里想遍历它的控件树时，
它根本还没被构造。**解法不是延后执行插件代码，而是让插件提交数据、host 在对象诞生时套用**：
`ide.ui.setWidgetTexts(map)` 把译文存进 host 的 registry，`onSettings()` 里
`SettingsDialog dialog(this);` 之后立刻调 `applyPluginWidgetTexts(&dialog)`。

三条配套约束：
- **按英文原文做 key**，不按控件指针或对象名 —— 那样才能跨对话框重建保持稳定；
- **映射按提交顺序合并**，后提交的赢（`QHash` 无序，另存 `widgetTextOwners_` 记顺序）；
- **只对新建对话框调用一次**。第一次套用后 label 已从 `Edit:` 变成译文，再套一次就匹配不上，
  后加载的语言包会静默失效。对应的验证用了三个新建的 `QDialog`，而不是反复套用同一个。

另外要挡住"`(built-in default)`"这类**被当作值比较**的文本：`fontSpecOf()` 用它判断
用户是否选了内置默认，翻了它会把假字体名写进配置。这类键在 `setWidgetTexts` 入口拒绝，
而不是靠语言包作者自觉。

---

## 5. 提交前自检清单

- [ ] `Plugin.hpp`：声明 + **默认 no-op 实现（不是 `= 0`）** + 边界语义注释
      （空值含义 / `false` 有无副作用 / 什么被刻意拒绝）+ getter 有 `[[nodiscard]]`
- [ ] `MainWindow.hpp`：加了 `override` 声明，放在 `// --- LightCpp::Plugin::IdeServices` 块下
- [ ] `MainWindow.cpp`：实现了；未知 id 写日志不崩；"隐藏"不等于"删除"；
      需要跨调用记住的原值存成了成员
- [ ] `LuaPluginHost.cpp`：加了 `.addFunction`，放在正确的 `ide.*` 子命名空间，
      **点号形式**；需要返回数组 / 做 JSON↔Lua 转换 / 返回"字符串或 nil"的
      注册成了 `lua_CFunction` 且处理了 `impl == nullptr`
- [ ] 会改 IDE 状态的能力：写进了 `UiTextUndo`，并在 `restoreUiTexts()` 里回放；
      记账策略选对了（链式每次记 / 整文档快照一次 / 隐藏去重 / 每 key 首次）；
      回放结尾有 `uiUndo = UiTextUndo();`
- [ ] `LuaPluginHost::loadPlugin()` 里接了 `impl->xxx.services` 和 `impl->xxx.undo`
- [ ] `LuaPluginHost.hpp` 顶部的 `ide.*` 清单注释已更新（新函数 + 签名 + 一句语义）
- [ ] `LuaPluginHostTests.cpp`：`StubServices` 加了 stub（**没有简化契约**）+
      加了 `TEST`，覆盖 正常读 / 正常写 / 枚举 / 拒绝 / 撤销 五类
- [ ] 本地 `cmake --build --preset <你的 preset>` **零警告**（`-Werror` / `/WX` 全局开着；
      未使用参数写 `(void)param;`）
- [ ] 提交信息用 Conventional Commits，scope 用功能域（`feat(lua)` / `feat(status)` …），
      标题常带一个 `, so ...` 从句说明动机

---

## 6. 现成的练手目标

历史案例：原 `plugins/ide/lua/zh-cn.lua`（现已移除，内置中文改用 Qt `.ts/.qm`）曾依赖以下能力（现已实现供第三方 Lua 插件使用）：

```lua
local function applySettingsTexts(ui)
    if type(ui.setWidgetTexts) ~= "function" then
        ide.log("设置对话框汉化：当前 IDE 未提供 ide.ui.setWidgetTexts(map)，"
                .. "跳过（其余汉化不受影响）")
        return
    end
    ui.setWidgetTexts(settingsTexts)
    ...
end
```

`settingsTexts` 是一张 `{ 英文原文 = 译文 }` 表，key 是
`src/LightCppApp/Source/SettingsDialog.cpp` 里 `tr()` 的英文原文。
要加的能力大致是：

- `Plugin.hpp`：`virtual void setWidgetTexts(const QHash<QString,QString>& texts) { (void)texts; }`
- `MainWindow`：给设置对话框里所有带 `tr()` 的 widget 建一张"原文 → widget"的映射，
  应用时逐个 `setText` / `setWindowTitle` / `setToolTip`。
  **难点**：设置对话框是**临时构造**的（不是常驻 widget），所以"什么时候应用"需要设计
  —— 存在 `MainWindow` 成员里，等下次构造对话框时套用。
- `LuaPluginHost`：`ide.ui.setWidgetTexts(map)`，注册成 `lua_CFunction`
  （因为要把 Lua table 转成 `QHash<QString,QString>`，LuaBridge 没有这个转换器）。
- **撤销**：`UiTextUndo` 加一张快照表（因为对话框是临时的，"还原"意味着下次构造时不用
  插件的表 —— 所以快照 + 清空就够，不需要逐条回放）。
- 测试：stub + 一个 `TEST` 断言"注册了 `setWidgetTexts` 的脚本不再写那条跳过日志"。

语言包文件头的注释还列了**有意不收的条目**（`"(built-in default)"` 会被 `fontSpecOf()`
当成真实字体名写进配置；动态文案覆盖不到；工具名按惯例保留原文）——
这些是实现时必须知道的约束。
