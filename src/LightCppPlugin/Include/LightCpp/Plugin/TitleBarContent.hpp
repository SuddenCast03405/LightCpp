// TitleBarContent — 标题栏由插件提供内容与可选无边框标题栏配件 (UI-06).

#pragma once

#include <QObject>
#include <QString>

class QWidget;

namespace LightCpp::Plugin {

class TitleBarContent {
public:
    virtual ~TitleBarContent() = default;

    /// 主标题（通常就是程序名）。空表示沿用核心默认。
    [[nodiscard]] virtual QString title() const = 0;
    /// 副标题，显示在主标题右侧（项目名、git 分支、当前 kit 之类）。
    [[nodiscard]] virtual QString subtitle() const { return {}; }
    /// 动态副标题查询。
    [[nodiscard]] virtual QString currentSubtitle() const { return subtitle(); }

    /// Optional hint requesting the host's frameless custom title bar mode.
    /// Native OS frames stay the default when this returns false.
    [[nodiscard]] virtual bool prefersFramelessTitleBar() const { return false; }

    /// Optional accessory widget mounted inside the custom title bar (UI-06).
    [[nodiscard]] virtual QWidget* createAccessoryWidget(QWidget* parent)
    {
        Q_UNUSED(parent);
        return nullptr;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::TitleBarContent,
                    "org.lightcpp.TitleBarContent/1.0")
