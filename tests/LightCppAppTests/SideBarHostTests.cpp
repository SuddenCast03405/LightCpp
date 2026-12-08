// SideBarHostTests — the compact activity bar that replaced the west-tab
// sidebar. The point of the change is measurable: the bar keeps a fixed
// 36 px extent and the panel can collapse to it without losing a page.

#include "LightCpp/App/SideBarHost.hpp"

#include <QApplication>
#include <QLabel>
#include <QToolButton>

#include <gtest/gtest.h>

namespace
{

class SideBarHostTests : public ::testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
                  nullptr)
            << "the test main() must create a QApplication";
    }
};

} // namespace

TEST_F(SideBarHostTests, PanelsBecomeActivityButtons)
{
    LightCpp::App::SideBarHost host(Qt::Horizontal);
    auto* first = new QLabel(QStringLiteral("first"));
    auto* second = new QLabel(QStringLiteral("second"));
    host.addPanel(QStringLiteral("a"), QStringLiteral("Alpha"), QIcon(), first);
    host.addPanel(QStringLiteral("b"), QStringLiteral("Beta"), QIcon(), second);

    EXPECT_EQ(host.panelCount(), 2);
    EXPECT_EQ(host.currentPanelId(), QStringLiteral("a"));
    EXPECT_EQ(host.barExtent(), 36);
    EXPECT_GE(host.minimumWidth(), host.barExtent());
    int activityButtons = 0;
    for (QToolButton* button : host.findChildren<QToolButton*>())
    {
        if (button->objectName().startsWith(QStringLiteral("sideBarButton.")))
        {
            ++activityButtons;
        }
    }
    EXPECT_EQ(activityButtons, 2);
}

TEST_F(SideBarHostTests, SelectingAPanelShowsItsWidget)
{
    LightCpp::App::SideBarHost host(Qt::Horizontal);
    auto* first = new QLabel(QStringLiteral("first"));
    auto* second = new QLabel(QStringLiteral("second"));
    host.addPanel(QStringLiteral("a"), QStringLiteral("Alpha"), QIcon(), first);
    host.addPanel(QStringLiteral("b"), QStringLiteral("Beta"), QIcon(), second);

    host.setCurrentPanel(QStringLiteral("b"));
    EXPECT_EQ(host.currentPanelId(), QStringLiteral("b"));
    EXPECT_EQ(host.panel(QStringLiteral("b")), second);
}

TEST_F(SideBarHostTests, CollapsingHidesThePanelAndFreesTheWidth)
{
    LightCpp::App::SideBarHost host(Qt::Horizontal);
    host.addPanel(QStringLiteral("a"), QStringLiteral("Alpha"), QIcon(),
                  new QLabel(QStringLiteral("first")));
    host.setPanelCollapsed(true);
    EXPECT_TRUE(host.isPanelCollapsed());
    EXPECT_EQ(host.maximumWidth(), host.barExtent());

    host.setPanelCollapsed(false);
    EXPECT_FALSE(host.isPanelCollapsed());
    EXPECT_GT(host.maximumWidth(), host.barExtent());
}

TEST_F(SideBarHostTests, ReplacingAPanelReturnsTheOldWidgetAlive)
{
    LightCpp::App::SideBarHost host(Qt::Horizontal);
    auto* oldPage = new QLabel(QStringLiteral("old"));
    auto* newPage = new QLabel(QStringLiteral("new"));
    host.addPanel(QStringLiteral("a"), QStringLiteral("Alpha"), QIcon(),
                  oldPage);
    QWidget* replaced = host.addPanel(
        QStringLiteral("a"), QStringLiteral("Alpha 2"), QIcon(), newPage);

    // MainWindow keeps built-in pages alive after a plugin replaces them.
    EXPECT_EQ(replaced, oldPage);
    EXPECT_EQ(host.panel(QStringLiteral("a")), newPage);
    EXPECT_EQ(host.panelCount(), 1);
    delete replaced;
}

TEST_F(SideBarHostTests, RemovingAPanelSelectsAnotherOne)
{
    LightCpp::App::SideBarHost host(Qt::Horizontal);
    host.addPanel(QStringLiteral("a"), QStringLiteral("Alpha"), QIcon(),
                  new QLabel(QStringLiteral("first")));
    host.addPanel(QStringLiteral("b"), QStringLiteral("Beta"), QIcon(),
                  new QLabel(QStringLiteral("second")));

    EXPECT_TRUE(host.removePanel(QStringLiteral("a")));
    EXPECT_FALSE(host.hasPanel(QStringLiteral("a")));
    EXPECT_EQ(host.panelCount(), 1);
    EXPECT_EQ(host.currentPanelId(), QStringLiteral("b"));
}
