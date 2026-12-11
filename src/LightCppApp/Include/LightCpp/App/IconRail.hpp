// IconRail — 左侧活动栏（VSCode 的 activity bar）。
//
// 原来的实现是 QTabWidget 加 West 方向的竖排文字标签：每个标签把 "Explorer"
// 竖着写一列，光标签本身就要 100 px 以上，加上面板内容，侧边栏起步就占掉
// 260 px。这里换成图标按钮 + 一个独立的内容栈：
//
//   +----+-------------------+
//   | [E]|                   |
//   | [G]|   current page    |
//   | [O]|                   |
//   | [P]|                   |
//   +----+-------------------+
//
// 活动栏本身 34 px 宽（图标 18 px，无文字），文字只出现在 tooltip 里；面板
// 宽度由用户拖动决定，最小 120 px。按钮一个不少，点击同一按钮折叠面板、
// 再点展开 —— 功能与之前完全一致，占用宽度减少约 90 px。
//
// 插件可以追加自己的按钮（IdeUiExtension::LeftSideBar / Append），标签文字
// 同样只出现在 tooltip 中。

#pragma once

#include <QString>
#include <QWidget>

class QStackedWidget;
class QToolButton;
class QVBoxLayout;

class IconRail : public QWidget {
    Q_OBJECT
public:
    explicit IconRail(QWidget* parent = nullptr);

    /// Append a page. `icon` may be null (a placeholder dot is drawn);
    /// `text` is the tooltip and the accessible name.
    int addPage(const QIcon& icon, const QString& text, QWidget* page,
                const QString& objectName = QString());

    /// The stack holding the pages, for callers that index into it.
    [[nodiscard]] QStackedWidget* stack() const { return stack_; }

    [[nodiscard]] int count() const;
    [[nodiscard]] int currentIndex() const;
    void setCurrentIndex(int index);
    /// Index of `page`, or -1 when it is not one of the pages.
    [[nodiscard]] int indexOf(QWidget* page) const;
    [[nodiscard]] QWidget* currentWidget() const;
    void setCurrentWidget(QWidget* page);
    /// The button of page `index` (used by "View > Explorer" to toggle).
    [[nodiscard]] QToolButton* button(int index) const;

    /// Collapse/expand the panel; the rail stays visible either way.
    void setPanelVisible(bool visible);
    [[nodiscard]] bool panelVisible() const;

signals:
    void currentChanged(int index);
    /// The user asked to hide/show the panel by clicking the active button.
    void panelVisibilityToggled(bool visible);

private:
    void updateCheckedState();

    QVBoxLayout* buttonLayout_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QWidget* rail_ = nullptr;
    QList<QToolButton*> buttons_;
    QWidget* spacer_ = nullptr;
    bool panelVisible_ = true;
};
