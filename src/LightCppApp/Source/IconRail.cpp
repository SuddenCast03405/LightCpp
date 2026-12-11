#include "LightCpp/App/IconRail.hpp"

#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

/// A 18x18 glyph from a short text run (one or two letters). Used when no
/// theme icon exists: better than an empty button, and it costs no resource
/// file.
QIcon letterIcon(const QString& letters)
{
    QPixmap pixmap(36, 36);  // 2x for hi-dpi
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(0xC8, 0xCC, 0xD4));
    QFont font = painter.font();
    font.setPixelSize(letters.size() > 1 ? 15 : 19);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, letters);
    painter.end();
    pixmap.setDevicePixelRatio(2.0);
    return QIcon(pixmap);
}

}  // namespace

IconRail::IconRail(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("iconRail"));
    setFixedWidth(34);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 4, 0, 4);
    root->setSpacing(0);

    buttonLayout_ = new QVBoxLayout;
    buttonLayout_->setContentsMargins(0, 0, 0, 0);
    buttonLayout_->setSpacing(2);
    root->addLayout(buttonLayout_);

    spacer_ = new QWidget(this);
    spacer_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    buttonLayout_->addWidget(spacer_);

    stack_ = new QStackedWidget(this);
    stack_->setObjectName(QStringLiteral("iconRailStack"));

    connect(stack_, &QStackedWidget::currentChanged, this, [this](int index) {
        updateCheckedState();
        emit currentChanged(index);
    });
}

int IconRail::addPage(const QIcon& icon, const QString& text, QWidget* page,
                      const QString& objectName)
{
    const int index = stack_->addWidget(page);
    if (!objectName.isEmpty()) {
        page->setObjectName(objectName);
    }

    auto* button = new QToolButton(this);
    button->setObjectName(QStringLiteral("railButton.%1").arg(index));
    button->setCheckable(true);
    button->setAutoRaise(true);
    button->setIconSize(QSize(18, 18));
    button->setFixedSize(34, 34);
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setToolTip(text);
    button->setAccessibleName(text);
    if (icon.isNull()) {
        button->setIcon(letterIcon(text.left(2).toUpper()));
    } else {
        button->setIcon(icon);
    }
    // Insert before the stretch spacer so buttons stay at the top.
    buttonLayout_->insertWidget(buttonLayout_->indexOf(spacer_), button);
    buttons_.append(button);

    connect(button, &QToolButton::clicked, this, [this, index] {
        if (stack_->currentIndex() == index && panelVisible_) {
            // Clicking the active page collapses the panel, like VSCode.
            setPanelVisible(false);
            emit panelVisibilityToggled(false);
            return;
        }
        stack_->setCurrentIndex(index);
        if (!panelVisible_) {
            setPanelVisible(true);
            emit panelVisibilityToggled(true);
        }
    });
    if (index == 0) {
        stack_->setCurrentIndex(0);
    }
    updateCheckedState();
    return index;
}

int IconRail::count() const
{
    return stack_->count();
}

int IconRail::currentIndex() const
{
    return stack_->currentIndex();
}

void IconRail::setCurrentIndex(int index)
{
    if (index >= 0 && index < stack_->count()) {
        stack_->setCurrentIndex(index);
        if (!panelVisible_) {
            setPanelVisible(true);
        }
    }
}

QToolButton* IconRail::button(int index) const
{
    return index >= 0 && index < buttons_.size() ? buttons_.at(index) : nullptr;
}

void IconRail::setPanelVisible(bool visible)
{
    panelVisible_ = visible;
    updateCheckedState();
}

bool IconRail::panelVisible() const
{
    return panelVisible_;
}

void IconRail::updateCheckedState()
{
    for (int i = 0; i < buttons_.size(); ++i) {
        const bool active = i == stack_->currentIndex() && panelVisible_;
        buttons_.at(i)->setChecked(active);
    }
}
