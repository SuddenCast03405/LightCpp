// CppSupportPlugin — C/C++ 语言支持的"户口"。
//
// 这个插件不实现编译器，也不实现编辑器：它做三件事，而这三件事以前都硬编码
// 在 IDE 核心里，导致禁用/卸载 C/C++ 之后界面仍然到处是 C/C++：
//
//   1. 声明能力 cpp-base。IDE 的 C/C++ 菜单、语言相关设置都挂在这个能力上；
//      没有插件声明它，那些界面就不出现（MainWindow::applyCapabilityGates）。
//   2. 提供 C/C++ 设置页（编译器路径、ABI、标准、宏、Include/Lib 路径、编译与
//      链接选项、clangd 路径、格式化风格、clang-tidy 开关）。这些值存在插件
//      自己的目录 <config>/plugins/cpp-support/settings.json 里，不再塞进
//      IDE 的 preferences.json。禁用插件 -> 设置页消失、文件保留；卸载 -> 由
//      宿主询问是否删除该目录。
//   3. 作为 qt-cpp / wxwidgets / devcpp 等后端的硬依赖：它们声明
//      "dependencies": ["cpp-base"]，本插件被禁用时宿主会连同它们一起关闭，
//      并在禁用前询问。
//
// 设置项是声明式的（PluginSettingsSchema），插件本身不链接 Qt Widgets；
// 页面由 IDE 按 schema 绘制，因此外观、存储位置与生命周期都由宿主掌控。

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/PluginStorage.hpp"

#include <QString>

namespace LightCpp::Plugins::CppSupport {

namespace {

using LightCpp::Plugin::PluginSettingField;
using LightCpp::Plugin::PluginSettingGroup;
using LightCpp::Plugin::PluginSettingsSchema;

PluginSettingField field(const QString& key, const QString& label,
                         const QString& kind, const QString& defaultValue,
                         const QString& tooltip = {})
{
    PluginSettingField f;
    f.key = key;
    f.label = label;
    f.kind = kind;
    f.defaultValue = defaultValue;
    f.tooltip = tooltip;
    return f;
}

PluginSettingField choice(const QString& key, const QString& label,
                          const QStringList& options, const QString& value,
                          const QString& tooltip = {})
{
    PluginSettingField f = field(key, label, QStringLiteral("enum"), value, tooltip);
    f.options = options;
    return f;
}

}  // namespace

class CppSupportPlugin final : public QObject,
                               public LightCpp::Plugin::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin)

public:
    QString name() const override { return QStringLiteral("CppSupport"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            // The folder is created on first use; asking for it here proves
            // the host wired the storage root before any settings page is
            // drawn, and gives the plugin somewhere to put caches later.
            const QString dir = services_->pluginDataDirectory(
                QStringLiteral("cpp-support"));
            services_->log(dir.isEmpty()
                               ? tr("C/C++ support ready (no plugin storage "
                                    "available — settings will not persist).")
                               : tr("C/C++ support ready; settings live in %1")
                                     .arg(dir));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        PluginSettingsSchema schema;
        schema.title = QStringLiteral("C/C++");
        schema.category = QStringLiteral("语言");
        schema.order = 10;
        schema.fileName = QStringLiteral("settings.json");

        PluginSettingGroup compiler;
        compiler.title = QStringLiteral("编译器");
        compiler.description = QStringLiteral(
            "这些值只影响本插件（C/C++ 支持）。留空表示沿用工具链/Kits 的解析结果。");
        compiler.fields = {
            field(QStringLiteral("compiler.path"), QStringLiteral("C++ 编译器"),
                  QStringLiteral("path"), QString(),
                  QStringLiteral("例如 g++ / clang++ / cl.exe 的完整路径")),
            choice(QStringLiteral("compiler.family"), QStringLiteral("编译器家族"),
                   {QStringLiteral("auto"), QStringLiteral("gcc"),
                    QStringLiteral("llvm"), QStringLiteral("msvc")},
                   QStringLiteral("auto")),
            choice(QStringLiteral("compiler.abi"), QStringLiteral("编译器 ABI"),
                   {QStringLiteral("auto"), QStringLiteral("itanium"),
                    QStringLiteral("msvc")},
                   QStringLiteral("auto"),
                   QStringLiteral("Itanium C++ ABI（GCC/Clang）或 MSVC ABI")),
            field(QStringLiteral("compiler.version"), QStringLiteral("编译器版本"),
                  QStringLiteral("text"), QString(),
                  QStringLiteral("留空 = 运行时自动检测（--version）")),
            choice(QStringLiteral("standard.cpp"), QStringLiteral("C++ 标准"),
                   {QStringLiteral("c++23"), QStringLiteral("c++20"),
                    QStringLiteral("c++17"), QStringLiteral("c++14"),
                    QStringLiteral("gnu++20"), QStringLiteral("gnu++17")},
                   QStringLiteral("c++20")),
            choice(QStringLiteral("standard.c"), QStringLiteral("C 标准"),
                   {QStringLiteral("c17"), QStringLiteral("c11"),
                    QStringLiteral("c99"), QStringLiteral("gnu17")},
                   QStringLiteral("c17")),
        };
        schema.groups.append(compiler);

        PluginSettingGroup flags;
        flags.title = QStringLiteral("编译与链接选项");
        flags.description = QStringLiteral(
            "每行一项。用于单文件编译/运行以及作为构建系统的附加参数。");
        flags.fields = {
            field(QStringLiteral("flags.defines"), QStringLiteral("宏定义"),
                  QStringLiteral("multiline"), QString(), QStringLiteral("-DDEBUG\n-DVERSION=1")),
            field(QStringLiteral("flags.includes"), QStringLiteral("头文件路径"),
                  QStringLiteral("multiline"), QStringLiteral("-Iinclude")),
            field(QStringLiteral("flags.compile"), QStringLiteral("编译选项"),
                  QStringLiteral("multiline"), QStringLiteral("-O2\n-Wall")),
            field(QStringLiteral("flags.link.paths"), QStringLiteral("库路径"),
                  QStringLiteral("multiline"), QStringLiteral("-Llib")),
            field(QStringLiteral("flags.link.libs"), QStringLiteral("链接库"),
                  QStringLiteral("multiline"), QStringLiteral("-lm")),
        };
        schema.groups.append(flags);

        PluginSettingGroup intel;
        intel.title = QStringLiteral("代码智能");
        intel.fields = {
            field(QStringLiteral("clangd.path"), QStringLiteral("clangd 路径"),
                  QStringLiteral("path"), QString(),
                  QStringLiteral("留空 = 使用 Kits/设置里的值")),
            choice(QStringLiteral("clangd.formatStyle"),
                   QStringLiteral("clang-format 风格"),
                   {QStringLiteral("file"), QStringLiteral("LLVM"),
                    QStringLiteral("Google"), QStringLiteral("Chromium"),
                    QStringLiteral("Mozilla"), QStringLiteral("WebKit")},
                   QStringLiteral("file")),
            choice(QStringLiteral("clangd.tidy"), QStringLiteral("clang-tidy"),
                   {QStringLiteral("off"), QStringLiteral("on")},
                   QStringLiteral("on")),
            choice(QStringLiteral("clangd.enabled"), QStringLiteral("启用 clangd"),
                   {QStringLiteral("on"), QStringLiteral("off")},
                   QStringLiteral("on")),
        };
        schema.groups.append(intel);

        return schema;
    }

private:
    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::CppSupport

#include "CppSupportPlugin.moc"
