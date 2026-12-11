// TitleBarContent — 标题栏由插件提供内容。
//
// 核心保留原生窗口框架与最小化/最大化/关闭按钮；插件决定标题文字与
// 副标题（项目名、git 分支、当前 kit 之类）。没有自定义标题栏控件：那需要
// 无边框窗口，宿主不为此改变窗口生命周期。

#pragma once

#include <QString>

namespace LightCpp::Plugin {

class TitleBarContent {
public:
    virtual ~TitleBarContent() = default;

    /// 主标题（通常就是程序名）。空表示沿用核心默认。
    [[nodiscard]] virtual QString title() const = 0;

    /// 副标题，显示在主标题右侧（项目名、git 分支、当前 kit 之类）。
    [[nodiscard]] virtual QString subtitle() const { return {}; }

    /// 副标题变化时调用 refetchSubtitle() 之前，插件可以在这里返回动态内容。
    /// 每次窗口标题需要重画时都会问一次，实现应当是纯查询。
    [[nodiscard]] virtual QString currentSubtitle() const { return subtitle(); }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::TitleBarContent,
                    "org.lightcpp.TitleBarContent/1.0")
