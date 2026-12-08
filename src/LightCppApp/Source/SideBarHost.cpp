#include "LightCpp/App/SideBarHost.hpp"

#include <QApplication>
#include <QBoxLayout>
#include <QFont>
#include <QLabel>
#include <QSignalBlocker>
#include <QSize>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>

namespace LightCpp::App
{

namespace
{
constexpr int kBarButton = 32;
constexpr int kBarExtent = 36;
constexpr int kPanelMinimum = 150;
} // namespace

SideBarHost::SideBarHost(Qt::Orientation orientation, bool barAtEnd,
                         QWidget* parent)
    : QWidget(parent)
    , orientation_(orientation)
{
    setObjectName(QStringLiteral("sideBarHost"));

    bar_ = new QWidget(this);
    bar_->setObjectName(QStringLiteral("sideBarActivityBar"));
    barLayout_ = orientation_ == Qt::Horizontal
                     ? static_cast<QBoxLayout*>(new QHBoxLayout(bar_))
                     : static_cast<QBoxLayout*>(new QVBoxLayout(bar_));
    barLayout_->setContentsMargins(2, 4, 2, 4);
    barLayout_->setSpacing(2);
    barLayout_->addStretch(1);
    if (orientation_ == Qt::Horizontal)
    {
        bar_->setFixedHeight(kBarExtent);
    }
    else
    {
        bar_->setFixedWidth(kBarExtent);
    }

    panelColumn_ = new QWidget(this);
    panelColumn_->setObjectName(QStringLiteral("sideBarPanelColumn"));
    auto* columnLayout = new QVBoxLayout(panelColumn_);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(0);

    header_ = new QWidget(panelColumn_);
    header_->setObjectName(QStringLiteral("sideBarPanelHeader"));
    auto* headerLayout = new QHBoxLayout(header_);
    headerLayout->setContentsMargins(8, 2, 2, 2);
    headerLayout->setSpacing(2);
    titleLabel_ = new QLabel(header_);
    titleLabel_->setObjectName(QStringLiteral("sideBarPanelTitle"));
    QFont titleFont = titleLabel_->font();
    titleFont.setBold(true);
    titleLabel_->setFont(titleFont);
    headerLayout->addWidget(titleLabel_, 1);
    collapseButton_ = new QToolButton(header_);
    collapseButton_->setObjectName(QStringLiteral("sideBarCollapseButton"));
    collapseButton_->setAutoRaise(true);
    collapseButton_->setToolTip(tr("Collapse the panel"));
    connect(collapseButton_, &QToolButton::clicked, this,
            [this] { setPanelCollapsed(!collapsed_); });
    headerLayout->addWidget(collapseButton_);

    stack_ = new QStackedWidget(panelColumn_);
    stack_->setObjectName(QStringLiteral("sideBarPanelStack"));
    columnLayout->addWidget(header_);
    columnLayout->addWidget(stack_, 1);

    if (orientation_ == Qt::Horizontal)
    {
        panelColumn_->setMinimumWidth(0);
    }
    else
    {
        panelColumn_->setMinimumHeight(0);
    }

    auto* outer =
        new QBoxLayout(orientation_ == Qt::Horizontal ? QBoxLayout::LeftToRight
                                                      : QBoxLayout::TopToBottom,
                       this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    // Left/Right: activity bar at the outer edge. Bottom: bar on top.
    if (barAtEnd)
    {
        outer->addWidget(panelColumn_, 1);
        outer->addWidget(bar_);
    }
    else
    {
        outer->addWidget(bar_);
        outer->addWidget(panelColumn_, 1);
    }

    if (orientation_ == Qt::Horizontal)
    {
        setMinimumWidth(kBarExtent);
    }
    else
    {
        setMinimumHeight(kBarExtent);
    }
    updatePageVisibility();
}

QWidget* SideBarHost::addPanel(const QString& id, const QString& title,
                               const QIcon& icon, QWidget* page)
{
    if (id.isEmpty() || page == nullptr)
    {
        return nullptr;
    }
    QIcon effective = icon;
    if (effective.isNull())
    {
        effective = QApplication::style()->standardIcon(QStyle::SP_FileIcon);
    }

    if (QWidget* existing = pages_.value(id, nullptr))
    {
        const int index = stack_->indexOf(existing);
        stack_->removeWidget(existing);
        // The caller decides what happens to a replaced page: a built-in one
        // (Explorer, Debug, ...) is still referenced by MainWindow and must
        // stay alive, while a provider-owned one may be deleted.
        existing->setParent(nullptr);
        stack_->insertWidget(index >= 0 ? index : stack_->count(), page);
        pages_.insert(id, page);
        for (Button& entry : buttons_)
        {
            if (entry.id != id)
            {
                continue;
            }
            entry.button->setToolTip(title);
            entry.button->setIcon(effective);
            entry.button->setIconSize(QSize(18, 18));
        }
        if (currentId_ == id)
        {
            stack_->setCurrentWidget(page);
            titleLabel_->setText(title);
        }
        updatePageVisibility();
        return existing;
    }

    auto* button = new QToolButton(bar_);
    button->setObjectName(QStringLiteral("sideBarButton.%1").arg(id));
    button->setCheckable(true);
    button->setAutoExclusive(true);
    button->setAutoRaise(true);
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setIcon(effective);
    button->setIconSize(QSize(18, 18));
    button->setFixedSize(kBarButton, kBarButton);
    button->setToolTip(title);
    connect(button, &QToolButton::clicked, this,
            [this, id] { setCurrentPanel(id); });
    // The trailing stretch keeps the buttons packed at the start.
    barLayout_->insertWidget(barLayout_->count() - 1, button);

    buttons_.append({id, button});
    pages_.insert(id, page);
    stack_->addWidget(page);
    if (currentId_.isEmpty())
    {
        setCurrentPanel(id);
    }
    updatePageVisibility();
    return nullptr;
}

bool SideBarHost::removePanel(const QString& id)
{
    QWidget* page = pages_.take(id);
    if (page == nullptr)
    {
        return false;
    }
    stack_->removeWidget(page);
    page->deleteLater();
    for (int i = 0; i < buttons_.size(); ++i)
    {
        if (buttons_.at(i).id != id)
        {
            continue;
        }
        QToolButton* button = buttons_.at(i).button;
        buttons_.removeAt(i);
        barLayout_->removeWidget(button);
        button->deleteLater();
        break;
    }
    if (currentId_ == id)
    {
        currentId_.clear();
        if (!buttons_.isEmpty())
        {
            setCurrentPanel(buttons_.first().id);
        }
    }
    updatePageVisibility();
    return true;
}

bool SideBarHost::hasPanel(const QString& id) const
{
    return pages_.contains(id);
}

QWidget* SideBarHost::panel(const QString& id) const
{
    return pages_.value(id, nullptr);
}

QString SideBarHost::currentPanelId() const
{
    return currentId_;
}

int SideBarHost::panelCount() const
{
    return pages_.size();
}

void SideBarHost::setCurrentPanel(const QString& id)
{
    QWidget* page = pages_.value(id, nullptr);
    if (page == nullptr)
    {
        return;
    }
    if (currentId_ == id)
    {
        // Clicking the active icon while collapsed should reopen the panel.
        if (collapsed_)
        {
            setPanelCollapsed(false);
        }
        return;
    }
    currentId_ = id;
    stack_->setCurrentWidget(page);
    for (const Button& entry : buttons_)
    {
        if (entry.id == id)
        {
            titleLabel_->setText(entry.button->toolTip());
            break;
        }
    }
    if (collapsed_)
    {
        setPanelCollapsed(false);
    }
    updateCurrentButton();
    emit currentPanelChanged(id);
}

void SideBarHost::setPanelCollapsed(bool collapsed)
{
    if (collapsed_ == collapsed)
    {
        return;
    }
    collapsed_ = collapsed;
    collapseButton_->setToolTip(collapsed ? tr("Expand the panel")
                                          : tr("Collapse the panel"));
    updatePageVisibility();
}

int SideBarHost::barExtent() const
{
    return kBarExtent;
}

void SideBarHost::updatePageVisibility()
{
    const bool hasPages = !pages_.isEmpty();
    bar_->setVisible(hasPages);
    panelColumn_->setVisible(hasPages && !collapsed_);
    if (collapsed_)
    {
        collapseButton_->setText(orientation_ == Qt::Horizontal
                                     ? QStringLiteral("\u25B6")
                                     : QStringLiteral("\u25BC"));
    }
    else
    {
        collapseButton_->setText(orientation_ == Qt::Horizontal
                                     ? QStringLiteral("\u25C0")
                                     : QStringLiteral("\u25B2"));
    }
    if (orientation_ == Qt::Horizontal)
    {
        if (collapsed_ || !hasPages)
        {
            setMinimumWidth(kBarExtent);
        }
        else
        {
            // Keep the panel usable when the user drags the splitter in.
            setMinimumWidth(kBarExtent + kPanelMinimum);
        }
        setMaximumWidth(collapsed_ ? kBarExtent : QWIDGETSIZE_MAX);
    }
    else
    {
        setMinimumHeight(kBarExtent);
        setMaximumHeight(collapsed_ ? kBarExtent : QWIDGETSIZE_MAX);
    }
}

void SideBarHost::updateCurrentButton()
{
    for (const Button& entry : buttons_)
    {
        const bool active = entry.id == currentId_;
        if (entry.button->isChecked() != active)
        {
            QSignalBlocker blocker(entry.button);
            entry.button->setChecked(active);
        }
    }
}

} // namespace LightCpp::App
