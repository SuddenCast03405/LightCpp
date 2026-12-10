// TitleBarContent — 标题栏由插件提供内容。
//
// 核心只保留窗口最小化/最大化/关闭与窗口框架；标题文字、副标题（项目名、
// 分支）以及一段自定义控件（构建配置下拉框之类）可以整体换掉。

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
