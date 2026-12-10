// IdeUiExtension — 用一个插件自带的控件替换 IDE 的一块界面。
//
// 这是"替换启动页 / 替换编辑区 / 替换侧边栏 / 追加状态栏"的统一扩展点：
// 插件不描述怎么画，而是直接交回一个 QWidget。宿主负责把它放进既有布局、
// 接好生命周期，并在插件被禁用时还原成核心默认界面。
//
//   * StartupPage   — 替换启动页（startupPageRequested 触发时显示的就是它）
//   * Editor       — 替换编辑区（编辑器标签页本身；按文件类型分派时参考
//                    LanguageSupport::fileExtensions，但没有文件类型约束的
//                    扩展对任何文件生效）
//   * LeftSideBar  — 在左侧栏追加/替换一页（Explorer/Git/... 之后）
//   * RightSideBar — 右侧栏（核心默认没有，插件声明后出现）
//   * BottomBar    — 底部栏（输出面板之后）
//   * StatusBar    — 状态栏右侧追加的小控件
//
// 同一位置的多个插件按加载顺序排列；kind 与 Slot（替换/追加）不同。

#pragma once

#include <QString>
#include <QStringList>

class QWidget;

namespace LightCpp::Plugin {

class IdeUiExtension {
public:
    virtual ~IdeUiExtension() = default;

    enum class Area {
        StartupPage,   ///< 启动页
        Editor,        ///< 编辑区（Central）
        LeftSideBar,   ///< 左侧栏
        RightSideBar,  ///< 右侧栏
        BottomBar,     ///< 底部栏
        StatusBar,     ///< 状态栏右端
    };

    enum class Slot {
        Replace,  ///< 替换核心默认（同一区域只有一个替换者生效）
        Append,   ///< 追加（侧边栏的额外一页、状态栏的额外标签）
    };

    [[nodiscard]] virtual Area area() const = 0;
    [[nodiscard]] virtual Slot slot() const { return Slot::Append; }

    /// 侧边栏/状态栏的标签文字；替换编辑区时为标签页标题。
    [[nodiscard]] virtual QString label() const = 0;

    /// 扩展认领的文件后缀（编辑区替换用；空 = 任何文件）。
    [[nodiscard]] virtual QStringList fileExtensions() const { return {}; }

    /// 构造控件。parent 由调用方给出（宿主窗口），返回的控件所有权转移给宿主。
    /// 返回 nullptr 表示本扩展此刻不可用（宿主回退到上一个候选）。
    /// `context` 给出当前打开的文件路径（替换编辑区时有效），可为空。
    [[nodiscard]] virtual QWidget* createWidget(QWidget* parent,
                                                const QString& context) = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::IdeUiExtension,
                    "org.lightcpp.IdeUiExtension/1.0")
