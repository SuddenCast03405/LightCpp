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
#include <QObject>  // Q_DECLARE_INTERFACE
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
    /// 非空时，页面在该字段旁显示“下载”按钮：URL 交给宿主，由宿主先
    /// 征得用户同意，再下载到可执行文件目录的 tools/（用户可改路径）。
    QString downloadUrl;
    /// 语义槽（见上面的 Semantics::）；非空时核心按意义读这个字段，
    /// 插件可以随意改名/挪组而不影响核心。
    QString semantic;
};

/// 语义槽：核心要按「意义」读一个值，而不是按某个插件的键名。
///
/// "C/C++ 的配置存在 C/C++ 插件的文件里"这句话只有插件能改键名时才算数，
/// 但核心仍然需要知道"语言服务开没开""保存时格式化吗"。两边通过这些固定
/// 的槽名接头：插件在自己的 schema 上标槽，核心按槽取第一个已启用插件提供
/// 的值。没有插件标某个槽时，核心用内置默认 —— 不会去猜键名。
namespace Semantics {
inline constexpr char LanguageServerEnabled[] = "language-server.enabled";
inline constexpr char LanguageServerCompletion[] = "language-server.completion";
inline constexpr char LanguageServerDiagnostics[] = "language-server.diagnostics";
inline constexpr char LanguageServerIndexing[] = "language-server.indexing";
inline constexpr char LanguageServerBackend[] = "language-server.backend";
inline constexpr char LanguageServerTidy[] = "language-server.tidy";
/// 没有 .clang-format 时用的风格；格式化器与语言服务共用同一个答案。
inline constexpr char FormatterEnabled[] = "formatter.enabled";
inline constexpr char FormatterOnSave[] = "formatter.on-save";
inline constexpr char FormatterStyle[] = "formatter.style";
/// IDE action shortcuts the plugin's tools drive ("Ctrl+Shift+K").
inline constexpr char ShortcutSyntaxCheck[] = "shortcut.syntax-check";
inline constexpr char ShortcutFormatDocument[] = "shortcut.format-document";
}  // namespace Semantics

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
    /// Built-in page this one replaces ("general.languageServices"). The host
    /// hides that page's group instead of showing two controls for the same
    /// setting; empty means "append, replace nothing".
    QString replaces;
    /// True when this plugin owns the toolchain registry: the host attaches
    /// its toolchain editor to this page instead of showing an IDE-owned
    /// Toolchains page. Set by the language/toolchain plugins.
    bool ownsToolchains = false;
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

/// A plugin that only wants a settings page (no toolchain) implements this.
///
/// ToolchainProvider already carries a schema; this interface is for the
/// plugins that own a language's settings but do not answer compiler
/// questions — CppSupport is the first example.
class SettingsSchemaProvider {
public:
    virtual ~SettingsSchemaProvider() = default;
    [[nodiscard]] virtual PluginSettingsSchema settingsSchema() const = 0;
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

Q_DECLARE_INTERFACE(LightCpp::Plugin::SettingsSchemaProvider,
                    "org.lightcpp.SettingsSchemaProvider/1.0")
