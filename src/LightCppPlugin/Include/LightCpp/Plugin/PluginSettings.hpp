// PluginSettings — the settings a plugin declares, in a form the IDE can
// render without linking the plugin's UI.
//
// A plugin describes its settings declaratively (title, groups, fields) and
// the IDE draws the page, stores it in the plugin's own folder, and removes
// the page from the settings dialog as soon as the plugin is disabled. The
// values stay on disk: disabling hides, it never deletes.
//
// Declarative rather than "give me a QWidget*" on purpose: the plugin stays
// free of Qt Widgets (the existing plugins only link Qt6::Core), the IDE
// controls the look and the storage location, and the schema can be checked
// in a unit test without starting a GUI.

#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// One editable row.
struct PluginSettingField {
    /// Key inside the plugin's settings.json ("compiler.path").
    QString key;
    QString label;
    /// "path"       file picker
    /// "dir"        directory picker
    /// "text"       single line
    /// "multiline"  multi-line text (one entry per line for lists)
    /// "int"        spin box
    /// "bool"       check box
    /// "enum"       drop-down of `options`
    /// "password"   single line, echoed as dots
    QString kind = QStringLiteral("text");
    QString defaultValue;
    QStringList options;
    QString tooltip;
    QString placeholder;
    /// 该字段对应的工具链角色（"g++"、"clangd"、"msbuild"）。
    /// 非空时，IDE 在写默认配置 / 补全工具位置时会把用户选中的值当作该
    /// 角色的路径 —— 这就是"插件提供编译器位置与选项"落到 kit 上的桥。
    QString toolRole;
    /// 该工具角色属于哪一组："compiler" | "debugger" | "language-tool" | "build"。
    QString toolGroup;
};

struct PluginSettingGroup {
    QString title;
    QString description;
    QList<PluginSettingField> fields;
};

/// A plugin's whole settings page.
struct PluginSettingsSchema {
    /// Filled in by the IDE from the plugin's manifest id — a plugin cannot
    /// choose where its own file lands.
    QString pluginId;
    /// Page title ("C/C++"), shown in the dialog's navigation.
    QString title;
    /// Optional group in the navigation ("语言"); empty means "插件".
    QString category;
    int order = 100;
    /// File name inside the plugin's storage folder.
    QString fileName = QStringLiteral("settings.json");
    QList<PluginSettingGroup> groups;

    [[nodiscard]] bool isEmpty() const noexcept
    {
        for (const PluginSettingGroup& group : groups) {
            if (!group.fields.isEmpty()) {
                return false;
            }
        }
        return true;
    }
};

/// Reads `field` from a stored settings object, returning its default when
/// the key is absent (or has the wrong type).
[[nodiscard]] inline QString settingValue(const QJsonObject& values,
                                          const PluginSettingField& field)
{
    const QJsonValue value = values.value(field.key);
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    if (value.isDouble()) {
        return QString::number(value.toInt());
    }
    if (value.isString()) {
        return value.toString();
    }
    return field.defaultValue;
}

}  // namespace LightCpp::Plugin
