// MenuBarContribution — 菜单栏的"添加/更改/替换"。
//
// IdeServices 已有的 registerCommand / setMenuTitle 解决的是"加一个命令"和
// "改一个菜单标题"。真正整条菜单栏换掉，需要插件能够：
//   * 新增一整条顶级菜单（例如 Rust / Go 插件的 "Cargo" 菜单）；
//   * 往某条菜单里插一项，并排在指定项前面（不只是追加到末尾）；
//   * 删除核心菜单里的某一项（替换菜单栏的极端形态）。
//
// 插件实现本接口交回一份"贡献"，宿主在每次加载/禁用后重建菜单栏时应用它。
// 贡献只描述数据和目标 id，不持有控件，所以重建菜单栏是幂等的。

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace LightCpp::Plugin {

/// 菜单里的一个位置。
struct MenuInsertion {
    /// 目标菜单的 objectName（"menuFile"）。为空表示新建一条顶级菜单。
    QString menuId;
    /// 新顶级菜单的标题（menuId 为空时使用）。
    QString menuTitle;
    /// 新顶级菜单的 objectName，插件自定，用于后续插入/替换。
    QString newMenuId;
    /// 排在哪个 action 之前（objectName）；空 = 追加到末尾。
    QString beforeActionId;
    /// 要插入的 action 的 objectName（必须是本插件自己注册过的命令）。
    QString actionId;
    /// 分隔线。
    bool separatorBefore = false;
};

/// "替换菜单栏"的完整描述：先删除，再插入。
struct MenuBarPlan {
    /// 要从菜单栏里移除的菜单（objectName），用于整体替换。
    QStringList removeMenus;
    /// 要隐藏（不删除）的 action，用于"去掉但可恢复"的场景。
    QStringList hideActions;
    QVector<MenuInsertion> insertions;
};

class MenuBarContribution {
public:
    virtual ~MenuBarContribution() = default;

    [[nodiscard]] virtual MenuBarPlan menuBarPlan() const = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::MenuBarContribution,
                    "org.lightcpp.MenuBarContribution/1.0")
