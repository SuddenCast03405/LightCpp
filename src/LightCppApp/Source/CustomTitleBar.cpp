#include "LightCpp/App/CustomTitleBar.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QToolButton>
#include <QWindow>

namespace LightCpp::App {

CustomTitleBar::CustomTitleBar(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("customTitleBar"));
    setFixedHeight(32);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(10, 0, 4, 0);
    root->setSpacing(6);

    titleLabel_ = new QLabel(tr("LightC++ IDE"), this);
    titleLabel_->setObjectName(QStringLiteral("customTitleBarTitle"));
    QFont titleFont = titleLabel_->font();
    titleFont.setBold(true);
    titleLabel_->setFont(titleFont);

    subtitleLabel_ = new QLabel(this);
    subtitleLabel_->setObjectName(QStringLiteral("customTitleBarSubtitle"));
    subtitleLabel_->hide();

    accessoryLayout_ = new QHBoxLayout;
    accessoryLayout_->setContentsMargins(0, 0, 0, 0);
    accessoryLayout_->setSpacing(4);

    extensionLayout_ = new QHBoxLayout;
    extensionLayout_->setContentsMargins(0, 0, 0, 0);
    extensionLayout_->setSpacing(4);

    minButton_ = new QToolButton(this);
    minButton_->setObjectName(QStringLiteral("titleBarMinimizeButton"));
    minButton_->setText(QStringLiteral("−"));
    minButton_->setAutoRaise(true);
    minButton_->setToolTip(tr("Minimize"));

    maxButton_ = new QToolButton(this);
    maxButton_->setObjectName(QStringLiteral("titleBarMaximizeButton"));
    maxButton_->setText(QStringLiteral("□"));
    maxButton_->setAutoRaise(true);
    maxButton_->setToolTip(tr("Maximize / Restore"));

    closeButton_ = new QToolButton(this);
    closeButton_->setObjectName(QStringLiteral("titleBarCloseButton"));
    closeButton_->setText(QStringLiteral("×"));
    closeButton_->setAutoRaise(true);
    closeButton_->setToolTip(tr("Close"));

    root->addWidget(titleLabel_);
    root->addWidget(subtitleLabel_);
    root->addLayout(accessoryLayout_);
    root->addStretch(1);
    root->addLayout(extensionLayout_);
    root->addWidget(minButton_);
    root->addWidget(maxButton_);
    root->addWidget(closeButton_);

    connect(minButton_, &QToolButton::clicked, this,
            &CustomTitleBar::minimizeRequested);
    connect(maxButton_, &QToolButton::clicked, this,
            &CustomTitleBar::maximizeRestoreRequested);
    connect(closeButton_, &QToolButton::clicked, this,
            &CustomTitleBar::closeRequested);
}

void CustomTitleBar::setTitleText(const QString& title, const QString& subtitle)
{
    titleLabel_->setText(title.isEmpty() ? tr("LightC++ IDE") : title);
    subtitleLabel_->setText(subtitle);
    subtitleLabel_->setVisible(!subtitle.isEmpty());
}

QString CustomTitleBar::titleText() const
{
    return titleLabel_->text();
}

QString CustomTitleBar::subtitleText() const
{
    return subtitleLabel_->text();
}

void CustomTitleBar::setAccessoryWidget(QWidget* widget)
{
    if (accessoryWidget_ == widget) {
        return;
    }
    if (accessoryWidget_ != nullptr) {
        accessoryLayout_->removeWidget(accessoryWidget_);
        accessoryWidget_->deleteLater();
        accessoryWidget_ = nullptr;
    }
    if (widget != nullptr) {
        widget->setParent(this);
        accessoryLayout_->addWidget(widget);
        accessoryWidget_ = widget;
    }
}

void CustomTitleBar::addExtensionWidget(QWidget* widget)
{
    if (widget == nullptr) {
        return;
    }
    widget->setParent(this);
    extensionLayout_->addWidget(widget);
    extensionWidgets_.append(widget);
}

void CustomTitleBar::clearExtensionWidgets()
{
    for (QWidget* w : extensionWidgets_) {
        if (w != nullptr) {
            extensionLayout_->removeWidget(w);
            w->deleteLater();
        }
    }
    extensionWidgets_.clear();
}

void CustomTitleBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && window() != nullptr) {
        if (QWindow* win = window()->windowHandle(); win != nullptr) {
            if (win->startSystemMove()) {
                event->accept();
                return;
            }
        }
        dragging_ = true;
        dragOffset_ =
            event->globalPosition().toPoint() - window()->frameGeometry().topLeft();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void CustomTitleBar::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging_ && (event->buttons() & Qt::LeftButton)
        && window() != nullptr) {
        window()->move(event->globalPosition().toPoint() - dragOffset_);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void CustomTitleBar::mouseReleaseEvent(QMouseEvent* event)
{
    dragging_ = false;
    QWidget::mouseReleaseEvent(event);
}

void CustomTitleBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit maximizeRestoreRequested();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

}  // namespace LightCpp::App
