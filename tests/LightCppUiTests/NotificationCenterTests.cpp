// NotificationCenterTests — the independent notification window and history.
//
// The old surface was a child overlay whose parent had
// WA_TransparentForMouseEvents; in Qt that also disables mouse delivery to
// the children, so its buttons could never be clicked, and the toast list
// kept dangling pointers after Dismiss. These tests pin the replacement:
// a real top-level window, clickable action buttons, auto-dismiss that
// removes the card from the active set (and keeps it in the history), and
// replace-by-id semantics.

#include "LightCpp/App/NotificationCenter.hpp"

#include <QApplication>
#include <QEventLoop>
#include <QPushButton>
#include <QTimer>
#include <QWidget>
#include <gtest/gtest.h>

using LightCpp::App::NotificationCenter;
using LightCpp::Plugin::Notification;
using LightCpp::Plugin::NotificationAction;

namespace {

void spin(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

Notification simpleNotification(const QString& id, const QString& title)
{
    Notification n;
    n.id = id;
    n.title = title;
    n.message = QStringLiteral("Body of %1").arg(id);
    return n;
}

}  // namespace

TEST(NotificationCenter, PostReplacesSameIdAndKeepsHistory)
{
    QWidget host;
    host.resize(640, 480);
    host.show();
    NotificationCenter center(&host);
    center.setAutoDismissMs(0);

    center.post(QStringLiteral("plugin"), simpleNotification(QStringLiteral("a"),
                                                              QStringLiteral("A")));
    EXPECT_EQ(center.activeCount(), 1);
    EXPECT_EQ(center.historyCount(), 1);

    // Same plugin + id is an update, not a second card; history still grows.
    center.post(QStringLiteral("plugin"), simpleNotification(QStringLiteral("a"),
                                                              QStringLiteral("A2")));
    EXPECT_EQ(center.activeCount(), 1);
    EXPECT_EQ(center.historyCount(), 2);

    center.post(QStringLiteral("plugin"), simpleNotification(QStringLiteral("b"),
                                                              QStringLiteral("B")));
    EXPECT_EQ(center.activeCount(), 2);
    EXPECT_EQ(center.historyCount(), 3);

    center.dismissAll();
    EXPECT_EQ(center.activeCount(), 0);
    EXPECT_EQ(center.historyCount(), 3);
}

TEST(NotificationCenter, CardsLiveInAnIndependentTopLevelWindow)
{
    QWidget host;
    host.resize(640, 480);
    host.show();
    NotificationCenter center(&host);
    center.setAutoDismissMs(0);
    center.post(QStringLiteral("plugin"), simpleNotification(QStringLiteral("w"),
                                                              QStringLiteral("Window")));

    QWidget* window = host.findChild<QWidget*>(
        QStringLiteral("notificationToastWindow"));
    ASSERT_NE(window, nullptr);
    EXPECT_TRUE(window->isWindow());
    // A separate native window receives its own mouse events; the old
    // overlay depended on a transparent parent, which blocked clicks.
    EXPECT_FALSE(window->testAttribute(Qt::WA_TransparentForMouseEvents));
}

TEST(NotificationCenter, AutoDismissRemovesCardButKeepsHistory)
{
    QWidget host;
    host.resize(640, 480);
    host.show();
    NotificationCenter center(&host);
    center.setAutoDismissMs(120);
    center.post(QStringLiteral("plugin"), simpleNotification(QStringLiteral("t"),
                                                              QStringLiteral("Timed")));
    EXPECT_EQ(center.activeCount(), 1);

    spin(400);
    EXPECT_EQ(center.activeCount(), 0);
    EXPECT_EQ(center.historyCount(), 1);

    // The stale pointer from the old notificationToasts_ list is gone: a
    // second post after the auto-dismiss must not touch a deleted widget.
    center.post(QStringLiteral("plugin"), simpleNotification(QStringLiteral("u"),
                                                              QStringLiteral("Later")));
    EXPECT_EQ(center.activeCount(), 1);
    EXPECT_EQ(center.historyCount(), 2);
    center.dismissAll();
}

TEST(NotificationCenter, ActionButtonIsClickableAndDispatchesItsOwnAction)
{
    QWidget host;
    host.resize(640, 480);
    host.show();
    NotificationCenter center(&host);
    center.setAutoDismissMs(0);

    Notification notification = simpleNotification(QStringLiteral("act"),
                                                   QStringLiteral("Action"));
    NotificationAction first;
    first.label = QStringLiteral("First");
    first.kind = NotificationAction::Kind::Command;
    first.payload = QStringLiteral("cmd.one");
    NotificationAction second;
    second.label = QStringLiteral("Second");
    second.kind = NotificationAction::Kind::Command;
    second.payload = QStringLiteral("cmd.two");
    notification.actions = {first, second};

    QString receivedPayload;
    QObject::connect(&center, &NotificationCenter::actionRequested, &host,
                     [&receivedPayload](const QString&,
                                        const NotificationAction& action) {
                         receivedPayload = action.payload;
                     });
    center.post(QStringLiteral("plugin"), notification);
    spin(20);

    QWidget* window = host.findChild<QWidget*>(
        QStringLiteral("notificationToastWindow"));
    ASSERT_NE(window, nullptr);
    QPushButton* secondButton = nullptr;
    for (QPushButton* button : window->findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("Second")) {
            secondButton = button;
        }
    }
    ASSERT_NE(secondButton, nullptr);
    EXPECT_TRUE(secondButton->isEnabled());
    secondButton->click();
    EXPECT_EQ(receivedPayload, QStringLiteral("cmd.two"));
    center.dismissAll();
}
