// wxWidgets presets, resource script and starter project.

#include <gtest/gtest.h>

#include "WxSupport.hpp"

namespace Wx = LightCpp::Plugins::WxWidgets;

TEST(WxSupport, PresetsMapToWxConfigAndCMakeFlags)
{
    const auto presets = Wx::standardPresets();
    ASSERT_EQ(presets.size(), 4);
    const Wx::WxPreset& debugStatic = presets.first();
    EXPECT_TRUE(debugStatic.debug);
    EXPECT_FALSE(debugStatic.staticBuild);
    EXPECT_EQ(debugStatic.configArguments(),
              (QStringList{QStringLiteral("--static=no"),
                           QStringLiteral("--debug=yes"),
                           QStringLiteral("--unicode=yes")}));
    EXPECT_TRUE(debugStatic.cmakeDefinitions().contains(
        QStringLiteral("wxWidgets_USE_DEBUG=ON")));
}

TEST(WxSupport, StarterProjectHasFrameEventTableAndBuildFile)
{
    const auto files = Wx::starterProject(QStringLiteral("hello"));
    ASSERT_TRUE(files.contains(QStringLiteral("src/main.cpp")));
    const QString main = files.value(QStringLiteral("src/main.cpp"));
    EXPECT_TRUE(main.contains(QStringLiteral("wxBEGIN_EVENT_TABLE")));
    EXPECT_TRUE(main.contains(QStringLiteral("helloFrame")));
    EXPECT_TRUE(main.contains(QStringLiteral("wxIMPLEMENT_APP(helloApp)")));
    EXPECT_TRUE(files.value(QStringLiteral("CMakeLists.txt"))
                    .contains(QStringLiteral("find_package(wxWidgets")));
}

TEST(WxSupport, IconResourceScriptNamesTheIcon)
{
    const QString script = Wx::iconResourceScript(QStringLiteral("/tmp/app.ico"));
    EXPECT_TRUE(script.contains(QStringLiteral("IDI_APP_ICON ICON")));
    EXPECT_TRUE(script.contains(QStringLiteral("app.ico")));
}
