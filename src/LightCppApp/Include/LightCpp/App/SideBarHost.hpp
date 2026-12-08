// SideBarHost — the compact activity-bar + panel container used on the left,
// right and bottom edges of the window.
//
// The old left edge was a QTabWidget with West-positioned text tabs: every tab
// label sat in the panel's own width, so six pages reserved ~40 px of rotated
// text plus a 260 px panel. This host splits the two: a fixed-width icon bar
// (34 px) that never grows, and a panel that can be collapsed to it. Buttons
// keep their tooltips, so nothing becomes undiscoverable.

#pragma once

#include <QHash>
#include <QIcon>
#include <QList>
#include <QString>
#include <QWidget>

class QBoxLayout;
class QLabel;
class QStackedWidget;
class QToolButton;

namespace LightCpp::App
{

class SideBarHost : public QWidget
{
    Q_OBJECT
public:
    /// `barAtEnd` mirrors the activity bar to the far edge (used by the
    /// right-hand sidebar); ignored for the bottom orientation.
    explicit SideBarHost(Qt::Orientation orientation, bool barAtEnd = false,
                         QWidget* parent = nullptr);

    /// Add a page. Re-adding an existing id replaces its widget and title.
    /// Returns the previous page (still parented to nothing) when one was
    /// replaced, so the caller can keep a built-in widget alive; nullptr
    /// otherwise.
    QWidget* addPanel(const QString& id, const QString& title,
                      const QIcon& icon, QWidget* page);
    /// Remove and delete a page.
    bool removePanel(const QString& id);
    [[nodiscard]] bool hasPanel(const QString& id) const;
    [[nodiscard]] QWidget* panel(const QString& id) const;
    [[nodiscard]] QString currentPanelId() const;
    [[nodiscard]] int panelCount() const;

    void setCurrentPanel(const QString& id);

    /// Collapse hides the panel column (header + pages) and leaves only the
    /// icon bar. Expanding restores the last current page.
    void setPanelCollapsed(bool collapsed);
    [[nodiscard]] bool isPanelCollapsed() const { return collapsed_; }

    /// Width reserved by the icon bar regardless of the panel state.
    [[nodiscard]] int barExtent() const;

signals:
    void currentPanelChanged(const QString& id);

private:
    struct Button
    {
        QString id;
        QToolButton* button = nullptr;
    };

    void updatePageVisibility();
    void updateCurrentButton();

    Qt::Orientation orientation_;
    QWidget* bar_ = nullptr;
    QBoxLayout* barLayout_ = nullptr;
    QWidget* panelColumn_ = nullptr;
    QWidget* header_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QToolButton* collapseButton_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QList<Button> buttons_;
    QHash<QString, QWidget*> pages_;
    QString currentId_;
    bool collapsed_ = false;
};

} // namespace LightCpp::App
