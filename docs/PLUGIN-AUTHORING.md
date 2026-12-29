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
  "version": "0.2.0",
  "publisher": "lightcpp",
  "kind": "plugin",
  "layer": "build-system",
  "description": "一句话说明这个插件解决什么问题。",
  "dependencies": { "cpp-base": "^0.2.0", "build-core": "^0.2.0" },
  "capabilitySets": ["build.exec"],
  "activation": ["workspaceContains:foo.build"],
  "contributes": { "buildSystems": ["foo"] }
}
```

3. 需要原生实现（C ABI）时，把 `CMakeLists.txt` 与 `*.cpp` 放进同一个 `plugins/<id>/` 目录，
   并把目录名加入 `plugins/CMakeLists.txt` 的构建列表；只登记贡献点的插件由
   `plugins/kernel/RegistrationPlugins.cmake` 统一生成。整个 `plugins/` 可以独立构建：
   `cmake -S plugins -B plugins/build`。
4. 如果它带来规划里没有的能力，先在 `catalog/features.json` 里加功能集与功能条目，
   再在 `capabilitySets` 里引用 —— 不允许先写插件、后补功能登记。
5. 跑 `python tools/lightcpp_pm.py validate`、`python tools/lightcpp_pm.py docs`、`python -m unittest discover -s tests`。
6. 需要进入扩展包时，同步修改 `catalog/invariants.json` 里对应的 `packMembers` 规则（成员是锁定集合，不是"至少包含"）。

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
| `contributes` | | 贡献点，扩展包禁止使用 |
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

## 6. 文档

`docs/PLUGINS.md` 与 `docs/FEATURES.md` 是**生成产物**，不要手改。改完清单后运行：

```bash
python tools/lightcpp_pm.py docs
```

CI 会跑 `docs --check`，文档与清单不一致就失败。

## 7. 实现插件（动态库）的元数据

`plugin.json` 描述的是**生态清单**（安装、依赖解析、功能归属），由 `lightcpp-pm` 读取。
IDE 运行时读的是另一份东西：编进动态库的 `metadata.json`（`Q_PLUGIN_METADATA(... FILE "metadata.json")`）。
两者都要写，因为回答的不是同一个问题。

```json
{
  "id": "cpp-base",
  "name": "CppBase",
  "version": "1.0.0",
  "publisher": "LightCpp",
  "capabilities": ["cpp-base", "lang-c", "lang-cpp"],
  "dependencies": [],
  "recommends": ["build-core"],
  "description": "…"
}
```

| 字段 | 作用 |
| --- | --- |
| `id` | 依赖方引用本插件用的稳定标识；省略时由文件名推导（`libQtCppPlugin.so` → `qt-cpp`） |
| `dependencies` | **硬依赖**：缺一个就不加载，原因写进插件日志 |
| `recommends` | 软依赖：缺了仍加载，面板只标注 |
| `capabilities` | 本插件提供给 IDE 的能力。依赖可以写插件 `id`，也可以写它提供的能力 |

三条运行时规则：

1. **依赖优先加载**。加载器按拓扑顺序装载；循环或缺失的条目会被跳过，并在日志里点名是哪个 id 没满足，而不是静默消失。
2. **能力可当依赖**。`qt-cpp` 写的是 `"dependencies": ["cpp-base"]`；依赖既可指向能力名也可指向插件 `id`（`CppSupportPlugin` / `CxxLanguagePlugin` 已合并为 `CppBasePlugin`，其 `id` 为 `cpp-base` 并声明能力 `["cpp-base", "lang-c", "lang-cpp"]`），从而把依赖关系与目录名解耦。
3. **IDE 自身实现的能力**（`build-core`、`clang-core`、`gdb`、`lldb`、`cdb`、`test-core`、`docs-core`、`git`）由宿主满足，不需要占位插件。`cpp-base` **不在此列**：C/C++ 支持是插件，禁用/卸载它，C/C++ 菜单项会随能力一起消失。

## 8. 插件自己的设置与数据

插件不往 IDE 的 `preferences.json` 里塞键，而是声明一个 `PluginSettingsSchema`：

```cpp
LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
{
    PluginSettingsSchema schema;
    schema.title = "C/C++";
    schema.category = "语言";
    schema.groups = { /* PluginSettingGroup{ title, description, fields } */ };
    return schema;   // 空 schema = 本插件没有设置页
}
```

字段类型：`path` / `dir` / `text` / `multiline` / `int` / `bool` / `enum` / `password`。
页面由 IDE 绘制，插件不链接 Qt Widgets。

`schema.replaces` 可以让插件页替换 IDE 自带的某一组控件。当前支持的 id 是
`general.languageServices`（General 页里的 Language services 组）：C/C++ 插件声明它之后，
宿主隐藏那组内置控件，同一项设置只出现一次。

核心不按插件的键名读设置，而是按**语义槽**读：字段的 `semantic` 填上
`LightCpp::Plugin::Semantics::` 里的常量（语言服务开关、补全后端、保存时格式化、格式风格等），
宿主就会在每次重载设置时从插件自己的 `settings.json` 取第一个已启用插件提供的值。
没有插件声明某个槽时，核心保留 `preferences.json` 里的值，不会被插件默认值悄悄覆盖。
`toolRole` 是另一条桥：编译器/调试器/clangd/clang-format 的路径字段会被写进默认 Kit，
下一次构建直接使用。

宿主**不会**再给高亮插件自动补发 Compiler / Interpreter / Language server 占位页：
页面上的每个值都必须有读取方。语言插件自己实现 `SettingsSchemaProvider`，声明它真正会启动的
工具与参数（例如 `tool.compiler`、`tool.languageServer`、`build.args`、`build.target`、
`build.optimize`、`build.env`），构建/启动时用 `PluginStorage` 从自己的 `settings.json` 读回
（`plugins/ide/Support/LanguageToolSettings.hpp` 同时提供字段定义与读取器，键名不会两边漂移）。

存储位置固定为：

```
<config>/plugins/<plugin id>/<schema.fileName>     默认 settings.json
```

生命周期：

| 操作 | 设置页 | 文件 |
| --- | --- | --- |
| 正常启用 | 显示 | 读写 |
| 禁用 / 关闭 | **消失**（宿主只问已加载的插件） | **保留** |
| 卸载 | 消失 | 询问「删除 / 保留」，删除才移除整个目录 |

`IdeServices::pluginDataDirectory(id)` 返回同一个目录，插件可以往里放缓存或其他文件；它会在第一次使用时创建。

## 9. 创建项目

插件有两种方式提供「新建项目」条目，宿主都从已加载的插件动态收集，核心不写死任何语言。

**声明式模板（推荐）**：实现 `ProjectTemplateProvider`，只描述文件内容，由宿主负责建目录、
写文件、打开项目。

```cpp
QVector<LightCpp::Plugin::ProjectTemplateDefinition> templates() const override
{
    LightCpp::Plugin::ProjectTemplateDefinition t;
    t.name = "Rust: 二进制程序 (Cargo)";
    t.description = "Cargo.toml + src/main.rs";
    t.suggestedDirectory = "rust-app";
    t.projectDescriptor = "Cargo.toml";   // 打开项目时交给 ProjectBackend 的文件
    t.openAfterCreate = "src/main.rs";    // 可选：建完后打开的文件
    t.files = {
        {"Cargo.toml", "[package]\nname = \"rust-app\"\n"},
        {"src/main.rs", "fn main() { println!(\"Hello\"); }\n"},
    };
    return {t};
}

QStringList languages() const override { return {"rust"}; }
```

`files[].relativePath` 必须是相对路径；绝对路径或包含 `..` 的条目会被宿主拒绝。
`projectDescriptor` 为空时，宿主把项目根目录当作文件夹打开。

**命令式创建**：实现 `ProjectCreator`，自己写文件并返回项目描述文件路径。它仍然受支持，
适合需要运行外部工具生成项目的插件。

两种接口同时存在时，宿主按 `ProjectTemplateProvider::languages()` 去重：声明了
`rust`（由 `RustPlugin` 提供）的模板插件会让同一语言的 `ProjectCreator` 条目去重，用户只看到一个条目。
没有模板插件时，旧的 `ProjectCreator` 条目照常出现。
