#include "LightCpp/App/NotificationCenter.hpp"

#include <QCoreApplication>
#include <QDialog>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <functional>
#include <utility>

namespace LightCpp::App {

namespace {

constexpr int kCardWidth = 380;
constexpr int kScreenMargin = 16;

using ActionHandler =
    std::function<void(const QString&,
                       const LightCpp::Plugin::NotificationAction&)>;

/// One visible notification card. Held by QPointer in the toast window, so a
/// dismissed or destroyed card is never touched again.
QFrame* buildToastCard(QWidget* parent,
                       const LightCpp::Plugin::Notification& notification,
                       const ActionHandler& onAction,
                       const QString& pluginName,
                       const std::function<void()>& onGone, int autoDismissMs,
                       QTimer** timerOut)
{
    auto* toast = new QFrame(parent);
    toast->setFrameShape(QFrame::StyledPanel);
    toast->setProperty("toastCard", true);
    toast->setMinimumWidth(320);
    toast->setMaximumWidth(420);
    auto* toastLayout = new QVBoxLayout(toast);
    toastLayout->setContentsMargins(12, 10, 12, 10);
    toastLayout->setSpacing(6);

    auto* title = new QLabel(notification.title, toast);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setWordWrap(true);
    toastLayout->addWidget(title);
    if (!notification.message.isEmpty()) {
        auto* message = new QLabel(notification.message, toast);
        message->setWordWrap(true);
        message->setTextInteractionFlags(Qt::TextSelectableByMouse);
        toastLayout->addWidget(message);
    }

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(6);
    for (const auto& action : notification.actions) {
        auto* button = new QPushButton(action.label, toast);
        button->setCursor(Qt::PointingHandCursor);
        QObject::connect(button, &QPushButton::clicked, toast, [onAction,
                                                                action,
                                                                pluginName] {
            if (onAction) {
                onAction(pluginName, action);
            }
        });
        buttons->addWidget(button);
    }
    buttons->addStretch(1);
    auto* dismiss = new QPushButton(
        QCoreApplication::translate("NotificationCenter", "Dismiss"), toast);
    dismiss->setCursor(Qt::PointingHandCursor);
    QObject::connect(dismiss, &QPushButton::clicked, toast, [toast, onGone] {
        if (onGone) {
            onGone();
        }
        toast->deleteLater();
    });
    buttons->addWidget(dismiss);
    toastLayout->addLayout(buttons);

    auto* timer = new QTimer(toast);
    timer->setSingleShot(true);
    timer->setInterval(autoDismissMs);
    QObject::connect(timer, &QTimer::timeout, toast, [toast, onGone] {
        if (onGone) {
            onGone();
        }
        toast->deleteLater();
    });
    if (autoDismissMs > 0) {
        timer->start();
    }
    *timerOut = timer;
    return toast;
}

}  // namespace

/// Top-level card stack. A Qt::Tool window with the main window as parent is
/// a separate native window (it gets its own mouse events and is not clipped
/// by the central widget) yet stays above its parent and hides with it.
class NotificationToastWindow : public QWidget {
public:
    explicit NotificationToastWindow(QWidget* host)
        : QWidget(host, Qt::Tool | Qt::FramelessWindowHint)
        , host_(host)
    {
        setObjectName(QStringLiteral("notificationToastWindow"));
        setAttribute(Qt::WA_ShowWithoutActivating);
        layout_ = new QVBoxLayout(this);
        layout_->setContentsMargins(10, 10, 10, 10);
        layout_->setSpacing(8);
        if (host_ != nullptr) {
            host_->installEventFilter(this);
        }
    }

    ~NotificationToastWindow() override
    {
        if (host_ != nullptr) {
            host_->removeEventFilter(this);
        }
    }

    void addCard(const QString& key, const QString& pluginName,
                 const LightCpp::Plugin::Notification& notification,
                 const ActionHandler& onAction,
                 const std::function<void()>& onGone, int autoDismissMs)
    {
        removeCard(key);
        QTimer* timer = nullptr;
        QFrame* card = buildToastCard(this, notification, onAction, pluginName,
                                      onGone, autoDismissMs, &timer);
        card->installEventFilter(this);
        cards_.insert(key, card);
        layout_->addWidget(card);
        adjustSize();
        reposition();
        show();
        raise();
    }

    void removeCard(const QString& key)
    {
        const QPointer<QFrame> card = cards_.take(key);
        if (card != nullptr) {
            card->hide();
            card->deleteLater();
        }
    }

    void dismissAll()
    {
        const auto keys = cards_.keys();
        for (const QString& key : keys) {
            removeCard(key);
        }
        hide();
    }

    [[nodiscard]] int cardCount() const
    {
        int count = 0;
        for (const QPointer<QFrame>& card : cards_) {
            if (card != nullptr) {
                ++count;
            }
        }
        return count;
    }

    void reposition()
    {
        QWidget* top = host_ != nullptr ? host_->window() : nullptr;
        if (top == nullptr) {
            return;
        }
        const QRect frame = top->frameGeometry();
        QPoint target(frame.right() - width() - kScreenMargin,
                      frame.bottom() - height() - kScreenMargin);
        if (QScreen* screen = top->screen()) {
            const QRect available = screen->availableGeometry();
            target.setX(std::max(
                available.left() + kScreenMargin,
                std::min(target.x(),
                         available.right() - width() - kScreenMargin)));
            target.setY(std::max(
                available.top() + kScreenMargin,
                std::min(target.y(),
                         available.bottom() - height() - kScreenMargin)));
        }
        move(target);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (host_ != nullptr && watched == host_
            && (event->type() == QEvent::Move
                || event->type() == QEvent::Resize)) {
            if (isVisible()) {
                adjustSize();
                reposition();
            }
            return false;
        }
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
            for (const QPointer<QFrame>& card : cards_) {
                if (card == nullptr || watched != card) {
                    continue;
                }
                // Pause auto-dismiss while the pointer is over the card: the
                // user is reading it or aiming at an action button.
                if (QTimer* timer = card->findChild<QTimer*>()) {
                    if (event->type() == QEvent::Enter) {
                        timer->stop();
                    } else if (timer->interval() > 0) {
                        timer->start();
                    }
                }
                break;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    QPointer<QWidget> host_;
    QVBoxLayout* layout_ = nullptr;
    QHash<QString, QPointer<QFrame>> cards_;
};

/// History dialog: every notification that arrived this session, with the
/// same actions the toast offered. Kept separate from the card window so the
/// user can revisit a prompt after its toast auto-dismissed.
class NotificationHistoryDialog : public QDialog {
public:
    NotificationHistoryDialog(const QList<NotificationCenter::Entry>& entries,
                              QWidget* parent,
                              ActionHandler onAction)
        : QDialog(parent)
        , entries_(entries)
        , onAction_(std::move(onAction))
    {
        setWindowTitle(NotificationCenter::tr("Notifications"));
        resize(620, 420);
        auto* root = new QVBoxLayout(this);
        auto* body = new QHBoxLayout;
        list_ = new QListWidget(this);
        list_->setMinimumWidth(220);
        detail_ = new QLabel(this);
        detail_->setWordWrap(true);
        detail_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        detail_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        body->addWidget(list_, 0);
        body->addWidget(detail_, 1);
        root->addLayout(body, 1);

        actionsRow_ = new QHBoxLayout;
        root->addLayout(actionsRow_);

        auto* bottom = new QHBoxLayout;
        auto* clear = new QPushButton(NotificationCenter::tr("Clear History"), this);
        connect(clear, &QPushButton::clicked, this, [this] {
            entries_.clear();
            list_->clear();
            detail_->clear();
            rebuildActions(-1);
        });
        auto* close = new QPushButton(NotificationCenter::tr("Close"), this);
        connect(close, &QPushButton::clicked, this, &QDialog::close);
        bottom->addWidget(clear);
        bottom->addStretch(1);
        bottom->addWidget(close);
        root->addLayout(bottom);

        connect(list_, &QListWidget::currentRowChanged, this,
                [this](int row) { selectRow(row); });
        for (const auto& entry : entries_) {
            list_->addItem(QStringLiteral("%1  %2").arg(
                entry.time.toString(QStringLiteral("HH:mm:ss")), entry.title));
        }
        if (list_->count() > 0) {
            list_->setCurrentRow(0);
        } else {
            detail_->setText(NotificationCenter::tr("No notifications yet."));
            rebuildActions(-1);
        }
    }

private:
    void rebuildActions(int row)
    {
        while (QLayoutItem* item = actionsRow_->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        if (row < 0 || row >= entries_.size()) {
            actionsRow_->addStretch(1);
            return;
        }
        const NotificationCenter::Entry& entry = entries_.at(row);
        for (const auto& action : entry.notification.actions) {
            auto* button = new QPushButton(action.label, this);
            const auto copy = action;
            const QString plugin = entry.pluginName;
            connect(button, &QPushButton::clicked, this,
                    [this, plugin, copy] {
                        if (onAction_) {
                            onAction_(plugin, copy);
                        }
                    });
            actionsRow_->addWidget(button);
        }
        actionsRow_->addStretch(1);
    }

    void selectRow(int row)
    {
        rebuildActions(row);
        if (row < 0 || row >= entries_.size()) {
            detail_->clear();
            return;
        }
        const NotificationCenter::Entry& entry = entries_.at(row);
        QString text = entry.title;
        if (!entry.message.isEmpty()) {
            text += QLatin1String("\n\n") + entry.message;
        }
        detail_->setText(text);
    }

    QList<NotificationCenter::Entry> entries_;
    ActionHandler onAction_;
    QListWidget* list_ = nullptr;
    QLabel* detail_ = nullptr;
    QHBoxLayout* actionsRow_ = nullptr;
};

NotificationCenter::NotificationCenter(QWidget* host, QObject* parent)
    : QObject(parent)
    , host_(host)
{
}

void NotificationCenter::post(
    const QString& pluginName,
    const LightCpp::Plugin::Notification& notification)
{
    if (host_ == nullptr) {
        return;
    }
    if (window_ == nullptr) {
        window_ = new NotificationToastWindow(host_);
    }
    Entry entry;
    entry.pluginName = pluginName;
    entry.id = notification.id;
    entry.title = notification.title;
    entry.message = notification.message;
    entry.time = QDateTime::currentDateTime();
    entry.notification = notification;
    history_.append(entry);
    while (history_.size() > kMaxHistory) {
        history_.removeFirst();
    }
    const QString key = pluginName + QLatin1Char('\x1f') + notification.id;
    window_->addCard(
        key, pluginName, notification,
        [this](const QString& plugin,
               const LightCpp::Plugin::NotificationAction& action) {
            // Route through the center so the host keeps the confirmation
            // logic for external effects (URLs, downloads, installers).
            emit actionRequested(plugin, action);
        },
        [this] {
            // Let deleteLater run first, then close the card window when the
            // last toast is gone instead of leaving an empty frame on screen.
            QTimer::singleShot(0, this, [this] {
                if (window_ != nullptr && window_->cardCount() == 0) {
                    window_->hide();
                }
                emit activeCountChanged();
            });
        },
        autoDismissMs_);
    emit activeCountChanged();
}

void NotificationCenter::showHistory()
{
    if (!historyDialog_.isNull()) {
        historyDialog_->show();
        historyDialog_->raise();
        historyDialog_->activateWindow();
        return;
    }
    auto* dialog = new NotificationHistoryDialog(
        history_, host_,
        [this](const QString& pluginName,
               const LightCpp::Plugin::NotificationAction& action) {
            emit actionRequested(pluginName, action);
        });
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    historyDialog_ = dialog;
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

int NotificationCenter::activeCount() const
{
    return window_ != nullptr ? window_->cardCount() : 0;
}

void NotificationCenter::dismissAll()
{
    if (window_ != nullptr) {
        window_->dismissAll();
    }
    emit activeCountChanged();
}

}  // namespace LightCpp::App
