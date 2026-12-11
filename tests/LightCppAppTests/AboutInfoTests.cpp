// AboutInfoTests — the About box's compiler / ABI / version rows.
//
// The box has to answer five questions: compiler, compiler ABI, compiler
// version, Qt version, Qt ABI. Two of them (Qt's) are properties of this
// binary; three come from a plugin. These cases pin the parts that are ours:
// the Qt ABI string is never empty, and the renderer shows every row it is
// given while staying honest when a value is missing.

#include "LightCpp/App/AboutInfo.hpp"

#include <gtest/gtest.h>

#include <QString>

namespace {

using LightCpp::App::AboutInfo;

AboutInfo completeInfo()
{
    AboutInfo info;
    info.appVersion = QStringLiteral("0.2.0");
    info.qtVersion = QStringLiteral("6.4.2");
    info.qtAbi = LightCpp::App::qtAbiDescription();
    info.hasToolchainPlugin = true;
    info.hasCompiler = true;
    info.compilerName = QStringLiteral("GCC");
    info.compilerVersion = QStringLiteral("13.2.0");
    info.compilerAbi = QStringLiteral("Itanium C++ ABI");
    info.compilerTarget = QStringLiteral("x86_64-linux-gnu");
    info.compilerPath = QStringLiteral("/usr/bin/g++");
    info.kitName = QStringLiteral("System GCC");
    return info;
}

}  // namespace

TEST(AboutInfo, QtAbiNamesAnAbiAndAPointerWidth)
{
    const QString abi = LightCpp::App::qtAbiDescription();
    EXPECT_FALSE(abi.isEmpty());
    // It must name one of the two C++ ABIs that decide binary compatibility,
    // and it must say how wide a pointer is.
    EXPECT_TRUE(abi.contains(QStringLiteral("Itanium"))
                || abi.contains(QStringLiteral("MSVC")))
        << abi.toStdString();
    EXPECT_TRUE(abi.contains(QStringLiteral("位"))) << abi.toStdString();
    EXPECT_TRUE(abi.contains(QStringLiteral("64"))
                || abi.contains(QStringLiteral("32")))
        << abi.toStdString();
}

TEST(AboutInfo, TheBoxShowsEveryRequiredRow)
{
    const QString html = LightCpp::App::aboutHtml(completeInfo());

    // The five required facts, each with its value.
    EXPECT_TRUE(html.contains(QStringLiteral("GCC 13.2.0")))
        << html.toStdString();
    EXPECT_TRUE(html.contains(QStringLiteral("Itanium C++ ABI")));
    EXPECT_TRUE(html.contains(QStringLiteral("13.2.0")));
    EXPECT_TRUE(html.contains(QStringLiteral("6.4.2")));
    EXPECT_TRUE(html.contains(QStringLiteral("Qt ABI")));
    EXPECT_TRUE(html.contains(QStringLiteral("/usr/bin/g++")));
    // Version and target are extra detail, not a substitute for the five.
    EXPECT_TRUE(html.contains(QStringLiteral("x86_64-linux-gnu")));
}

TEST(AboutInfo, WithoutAToolchainPluginTheBoxSaysSo)
{
    AboutInfo info = completeInfo();
    info.hasToolchainPlugin = false;
    info.hasCompiler = false;
    info.compilerName.clear();
    info.compilerVersion.clear();
    info.compilerAbi.clear();

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("未加载工具链插件")));
    // Qt rows stay: they describe the running binary, not the ecosystem.
    EXPECT_TRUE(html.contains(QStringLiteral("6.4.2")));
    EXPECT_TRUE(html.contains(QStringLiteral("Qt ABI")));
    // And it must not claim a compiler it does not have. (The Qt ABI row does
    // say "Itanium" on this platform — that is Qt's own ABI, not a compiler.)
    EXPECT_FALSE(html.contains(QStringLiteral("编译器 ABI")));
    EXPECT_FALSE(html.contains(QStringLiteral("/usr/bin/g++")));
}

TEST(AboutInfo, AConfiguredButUndescribedCompilerStillShowsItsPath)
{
    // A provider that could not run the compiler (wrong architecture, a
    // wrapper script) answers with an empty name/version but the kit still
    // names the path: showing the path beats an empty section.
    AboutInfo info = completeInfo();
    info.compilerName.clear();
    info.compilerVersion.clear();
    info.compilerAbi.clear();
    info.compilerTarget.clear();

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("/usr/bin/g++")));
    EXPECT_TRUE(html.contains(QStringLiteral("插件未提供详情")));
}

TEST(AboutInfo, AKitWithoutACompilerIsNamedRatherThanBlank)
{
    AboutInfo info = completeInfo();
    info.hasCompiler = false;
    info.compilerPath.clear();

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("没有配置编译器")));
    // The kit name is still worth showing: it tells the user which one.
    EXPECT_TRUE(html.contains(QStringLiteral("System GCC")));
}

TEST(AboutInfo, ValuesAreHtmlEscaped)
{
    // A path may contain '<' or '&' on any platform; the box must not turn it
    // into markup.
    AboutInfo info = completeInfo();
    info.compilerPath = QStringLiteral("/opt/<weird>&/bin/g++");

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("&lt;weird&gt;&amp;")));
    EXPECT_FALSE(html.contains(QStringLiteral("<weird>")));
}
