// PluginManifest — 插件自带的身份与依赖声明。
//
// 依赖关系必须跟着插件二进制走。清单目录（plugins/<id>/plugin.json）是
// 生态内核（lightcpp-pm）的资产，宿主进程根本不读它；把依赖只写在那里的
// 结果就是：面板里禁用 cpp-base，四十个依赖它的组件毫无反应，因为运行时
// 从来不知道它们之间有边。
//
// 这里读的是插件自己的 metadata：C++ 插件由 Q_PLUGIN_METADATA 在编译期把
// metadata.json 嵌进二进制的 "MetaData" 对象里，QPluginLoader::metaData()
// 不需要实例化插件就能取到 —— 已禁用的、加载失败的插件同样读得到，面板才能
// 在插件没跑起来的时候也画出依赖关系。Lua 脚本用头部注释声明同样的字段。

#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// 一份插件清单。字段全部来自 metadata.json（C++）或脚本头部（Lua）。
struct PluginManifest {
    /// 稳定标识，依赖方按它引用本插件（"cpp-base"、"rust"）。
    QString id;
    QString name;
    QString version;
    QString publisher;
    QString description;
    /// 硬依赖：缺任何一个，插件就不该加载。
    QStringList dependencies;
    /// 软依赖：缺了仍可用，只影响部分功能（对应清单里的 recommends）。
    QStringList recommends;
    /// 本插件提供给 IDE 的能力标识（"cpp-base"、"build-system"……）。
    /// IDE 核心的 C/C++ 菜单、设置、语言特性都挂在这些能力上：没有插件
    /// 声明某个能力，对应界面就不出现 —— 这就是"核心不硬绑生态"。
    QStringList capabilities;
    /// 插件要求宿主授予的权限（"filesystem.read"、"filesystem.write"、
    /// "process.execute"、"network"）。空表示只使用 IDE 内部的编辑器能力。
    /// 危险权限在安装时向用户逐条展示并确认。
    QStringList permissions;
    /// metadata 里明确写了 id。false 时 id 由文件名推导，仅用于展示。
    bool declaredId = false;
};

/// 宿主认识的权限。未知 id 会被保留在清单里，但不会被当成"已授权"。
[[nodiscard]] QStringList knownPluginPermissions();
/// 展示给用户的权限标题（英文），未知 id 原样返回。
[[nodiscard]] QString pluginPermissionTitle(const QString& id);
/// 一句话说明这个权限允许插件做什么。
[[nodiscard]] QString pluginPermissionDescription(const QString& id);
/// 是否需要安装时警告：直接访问外部文件或执行外部程序。
[[nodiscard]] bool pluginPermissionIsDangerous(const QString& id);
/// `permissions` 里的危险项，按清单顺序、去重。
[[nodiscard]] QStringList dangerousPluginPermissions(
    const QStringList& permissions);
/// 清单是否声明了 `id`（大小写不敏感）。
[[nodiscard]] bool manifestHasPermission(const PluginManifest& manifest,
                                         const QString& id);

/// 解析 QPluginLoader::metaData() 里的 "MetaData" 子对象。
[[nodiscard]] PluginManifest manifestFromMetadata(const QJsonObject& metaData);

/// 读取一个插件文件的清单，不加载、不实例化：
///   * 动态库 → QPluginLoader::metaData()
///   * *.lua → 头部注释 `-- lightcpp.id: x` / `-- lightcpp.dependencies: a, b`
/// 读不出来时返回的 manifest 只有由文件名推导的 id，dependencies 为空。
[[nodiscard]] PluginManifest readPluginManifest(const QString& path);

/// 没有声明 id 时的兜底标识：`libRustPlugin.so` → `rust`，
/// `zh-cn.lua` → `zh-cn`。只保证稳定，不保证唯一。
[[nodiscard]] QString fallbackPluginId(const QString& path);

}  // namespace LightCpp::Plugin
