# 插件开发指南

## 1. 新增一个插件

1. 建目录 `plugins/<id>/`，`<id>` 用小写字母、数字与连字符，且必须与清单里的 `id` 一致。
2. 写 `plugin.json`，最少包含：

```json
{
  "$schema": "../../schemas/plugin.schema.json",
  "id": "my-plugin",
  "name": "My Plugin",
  "nameZh": "我的插件",
  "version": "0.1.0",
  "publisher": "lightcpp",
  "kind": "plugin",
  "layer": "build-system",
  "description": "一句话说明这个插件解决什么问题。",
  "dependencies": { "cpp-base": "^0.1.0", "build-core": "^0.1.0" },
  "capabilitySets": ["build.exec"],
  "activation": ["workspaceContains:foo.build"],
  "contributes": { "buildSystems": ["foo"] }
}
```

3. 如果它带来规划里没有的能力，先在 `catalog/features.json` 里加功能集与功能条目，
   再在 `capabilitySets` 里引用 —— 不允许先写插件、后补功能登记。
4. 跑 `python tools/lightcpp_pm.py validate`、`python tools/lightcpp_pm.py docs`、`python -m unittest discover -s tests`。
5. 需要进入扩展包时，同步修改 `catalog/invariants.json` 里对应的 `packMembers` 规则（成员是锁定集合，不是"至少包含"）。

## 2. 字段速查

| 字段 | 必填 | 说明 |
| --- | --- | --- |
| `id` | ✅ | 与目录名一致 |
| `name` / `nameZh` | ✅ | 英文名 / 中文名 |
| `version` | ✅ | `x.y.z` |
| `publisher` | ✅ | 发布者 |
| `kind` | ✅ | `plugin` 或 `pack` |
| `layer` | ✅ | `core` / `language` / `build-framework` / `build-system` / `debugger` / `tooling` / `pack` |
| `description` | ✅ | 至少 8 个字符 |
| `platforms` | | `linux` / `darwin` / `win32`，缺省表示全平台 |
| `dependencies` | | 硬依赖，值支持 `*`、`x.y.z`、`^x.y.z`、`~x.y.z`、`>=x.y.z` |
| `recommends` | | `{ "<id>": { "version": "...", "reason": "...", "autoInstall": true } }` |
| `capabilitySets` | | 引用 `catalog/features.json` 中定义的功能集 |
| `activation` | | `onLanguage:cpp` / `workspaceContains:CMakeLists.txt` / `onStartup` |
| `hostProvided` | | `true` 表示运行时行为由 IDE 宿主统一调度，本仓库只提供通用注册入口（见 §6.2） |
| `contributes` | | 贡献点，扩展包禁止使用；已实现并接线的是 `languages` / `compilers` / `syntaxHighlighters` / `formatters` / `diagnosticsParsers` / `languageServers` / `debuggers` / `projectBackends` / `lsp` / `commands` / `settings` 等，见 [ARCHITECTURE.md](ARCHITECTURE.md) §2.1 |
| `tags` | | 自由标签，如 `recommended` / `gnu` / `optional` |

## 3. 版本约束语义

| 写法 | 含义 |
| --- | --- |
| `*` | 任意版本 |
| `0.1.0` | 精确匹配 |
| `^0.1.0` | `>=0.1.0 <0.2.0`（0.x 视为不稳定，锁次版本） |
| `^1.2.0` | `>=1.2.0 <2.0.0` |
| `~0.1.0` | `>=0.1.0 <0.2.0` |
| `>=1.0.0` | 下限约束 |

## 4. 能力的两种归属写法

```json
{
  "id": "debug.symbols",
  "domain": "debug",
  "label": "符号与可视化",
  "plugins": ["gdb", "lldb", "cdb", "vs-debugger"],
  "features": [
    { "id": "debug.symbol.load", "label": "符号加载" },
    { "id": "debug.symbol.pretty", "label": "pretty-printer", "plugins": ["gdb", "lldb"] },
    { "id": "debug.bp.logpoint", "label": "日志断点", "except": ["cdb", "vs-debugger"] }
  ]
}
```

- `plugins`（功能集级）是默认归属；功能级 `plugins` 覆盖默认；
- `except` 从归属里排除，用于如实表达平台差异；
- `status` 取 `required` / `planned` / `known-issue`，非 `required` 必须写 `note`。

## 5. 校验规则要记住的几条

- 必需功能必须有人认领（`E023`）；功能集必须被至少一个插件引用（`E021`）。
- 依赖环会被拒绝（`E020`），安装顺序按依赖拓扑排序。
- 扩展包不得有 `contributes` / `capabilitySets`，且必须至少一个成员（`E017`–`E019`）。
- 同一 `exclusiveGroup` 至少两个成员，engine 不得重名（`E024` / `E025`）。
- 规划不变量（`catalog/invariants.json`）任何一条不满足都会失败（`E100`–`E105`）。

## 6. GUI 贡献点（commands / settings）

宿主不需要为每个插件写界面。插件在清单里声明命令与设置，IDE 的插件面板与
命令菜单统一渲染：

```json
"contributes": {
  "commands": [
    { "id": "foo.build", "title": "构建 (foo)", "action": "actionBuildProject" },
    { "id": "foo.doctor", "title": "检查环境", "shortcut": "Ctrl+Alt+F" }
  ],
  "settings": [
    { "key": "lightcpp.foo.path", "label": "foo 可执行文件",
      "type": "path", "default": "", "description": "留空则查 PATH" },
    { "key": "lightcpp.foo.mode", "label": "运行模式",
      "type": "enum", "default": "fast", "enum": ["fast", "safe"] }
  ]
}
```

- `commands[].id` 在插件内唯一，`title` 必填；`action` 指向宿主已有动作 id
  （见 `IdeServices::actionIds()`）时宿主直接触发该动作，留空则由插件运行时提供。
- `settings[].key` 全局唯一，形如 `lightcpp.<plugin>.<name>`；`type` 取
  `boolean` / `string` / `number` / `integer` / `enum` / `path` / `object` / `array`。
  `enum` 必须带 `enum`（或 `options`）数组。宿主为前六种生成编辑器，
  `object` / `array` 只显示不可编辑占位。
- 插件通过 `IdeServices::pluginSetting(key, fallback)` 读取设置值；用户在插件
  面板修改后立即持久化，下一次构建/运行即生效。
- 结构错误码：命令 id 非法或缺少 title 为 `E033`，命令 id 重复为 `E034`，
  设置键非法为 `E035`，设置键重复为 `E036`，设置类型/枚举非法为 `E037`，
  设置键被其他插件占用为 `E038`。

### 6.1 Lua 脚本插件

`plugins/lua/plugin.json` 是 Lua 脚本宿主的清单，设置页同样由 `contributes.settings`
生成，脚本通过 `ide.settings.get / set / clear / isSet / keys` 读写同一份偏好：

| 设置键 | 作用 |
| --- | --- |
| `lightcpp.lua.enabled` | 启动时是否加载脚本插件 |
| `lightcpp.lua.scriptDirectory` | 脚本目录，默认 `plugins/lua` |
| `lightcpp.lua.sandbox` | 是否禁用 `io` / `os` / `package` |
| `lightcpp.lua.reloadOnSave` | 保存 `.lua` 后是否热重载 |

命令 `lua.reload` 与 `lua.openScriptFolder` 没有 `action` 映射，由 Lua 宿主在运行时
提供；这也是清单里"留空 action 表示运行时提供"的用法示例。

### 6.2 宿主提供的运行时贡献（hostProvided）

调试器、构建系统、测试框架、包管理器等贡献点由 IDE 宿主统一调度：插件库只需
把 id 登记进注册表，真正的行为在宿主侧。这类清单必须标记：

```json
{
  "id": "gtest",
  "hostProvided": true,
  "contributes": { "commands": [], "testFramework": { "id": "gtest" } }
}
```

- 标记为 `hostProvided` 的清单至少声明一个宿主调度贡献点（`buildSystems` /
  `debuggers` / `lsp` / `languageServers` / `testFramework` / `packageManager` /
  `languages`），否则报 `E039`。
- 不得声明需要独立实现的贡献点（如 `syntaxHighlighters` / `formatters` /
  `diagnosticsParsers` / `projectBackends`），否则报 `E040`。
- 由 `core/plugins/RegistrationPlugins/CMakeLists.txt` 构建的插件必须标记
  `hostProvided: true`，漏标报 `E041`。没有 `core/plugins` 的纯清单发布包会
  跳过这条一致性检查。

## 7. 文档

`docs/PLUGINS.md` 与 `docs/FEATURES.md` 是**生成产物**，不要手改。改完清单后运行：

```bash
python tools/lightcpp_pm.py docs
```

CI 会跑 `docs --check`，文档与清单不一致就失败。
