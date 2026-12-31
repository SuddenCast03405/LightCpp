// NotificationCenter — the IDE's notification surface.
//
// Notifications from plugins and the IDE itself are shown in their own
// top-level window (a frameless Qt::Tool card stack docked to the bottom-right
// of the main window), not as a transparent overlay inside the central
// widget. The old overlay set WA_TransparentForMouseEvents on its parent,
// which in Qt also disables delivery to the children — so the action buttons
// could never be clicked. Each card auto-dismisses after a timeout and every
// notification stays in a bounded history list (View > Notifications...), so
// a missed toast can still be read and acted on.

#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/Notification.hpp"

class QWidget;

namespace LightCpp::App {

class NotificationHistoryDialog;
class NotificationToastWindow;

class NotificationCenter : public QObject {
    Q_OBJECT
public:
    /// One notification as shown and remembered. `time` is local time of
    /// arrival; the actions are kept so the history dialog can re-run them.
    struct Entry {
        QString pluginName;
        QString id;
        QString title;
        QString message;
        QDateTime time;
        LightCpp::Plugin::Notification notification;
    };

    explicit NotificationCenter(QWidget* host, QObject* parent = nullptr);

    /// Show (or replace) a notification card and append it to the history.
    void post(const QString& pluginName,
              const LightCpp::Plugin::Notification& notification);

    /// Open the history dialog (modeless; clicking an action re-runs it).
    void showHistory();

    /// Number of cards currently on screen (for tests and callers).
    [[nodiscard]] int activeCount() const;
    [[nodiscard]] int historyCount() const { return history_.size(); }
    [[nodiscard]] const QList<Entry>& history() const { return history_; }

    /// Auto-dismiss delay for new cards in milliseconds; 0 disables it.
    void setAutoDismissMs(int ms) { autoDismissMs_ = ms; }
    [[nodiscard]] int autoDismissMs() const { return autoDismissMs_; }

    /// Dismiss every visible card (history is kept).
    void dismissAll();

signals:
    /// Emitted when a card is added/replaced or dismissed, so a status-bar
    /// bell can update its count.
    void activeCountChanged();
    /// The user pressed one of the actions on a card in the history dialog.
    void actionRequested(const QString& pluginName,
                         const LightCpp::Plugin::NotificationAction& action);

private:
    QPointer<QWidget> host_;
    NotificationToastWindow* window_ = nullptr;
    QList<Entry> history_;
    int autoDismissMs_ = 8000;
    QPointer<NotificationHistoryDialog> historyDialog_;
    static constexpr qsizetype kMaxHistory = 200;
};

}  // namespace LightCpp::App
