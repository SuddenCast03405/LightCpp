// AboutInfoTests — the About box's compiler / ABI / version rows.
//
// The box has to answer five questions: compiler, compiler ABI, compiler
// version, Qt version, Qt ABI. The Qt rows are properties of this binary;
// the compiler rows describe the toolchain that built this executable, not
// the kit selected in the IDE. These cases pin the parts that are ours: the
// Qt ABI string is never empty, the build compiler is probed for its full
// version output, and the renderer shows every row while staying honest when
// a value is missing.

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
    info.hasCompiler = true;
    info.compilerName = QStringLiteral("GCC");
    info.compilerVersion = QStringLiteral("13.2.0");
    info.compilerAbi = QStringLiteral("Itanium C++ ABI");
    info.compilerTarget = QStringLiteral("x86_64-linux-gnu");
    info.compilerPath = QStringLiteral("/usr/bin/g++");
    info.compilerProbeTitle = QStringLiteral("编译器 -v 输出");
    info.compilerVerboseOutput =
        QStringLiteral("gcc version 13.2.0\nConfigured with: ...");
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
    // The compiler's own probe output is part of the answer.
    EXPECT_TRUE(html.contains(QStringLiteral("Configured with")));
    EXPECT_TRUE(html.contains(QStringLiteral("IDE 构建编译器")));
}

TEST(AboutInfo, TheBuildCompilerProbeIsCaptured)
{
    const AboutInfo info = LightCpp::App::buildCompilerInfo();

    ASSERT_TRUE(info.hasCompiler);
    EXPECT_FALSE(info.compilerPath.isEmpty());
    EXPECT_FALSE(info.compilerName.isEmpty());
    EXPECT_FALSE(info.compilerVersion.isEmpty());
    EXPECT_FALSE(info.compilerTarget.isEmpty());
    EXPECT_FALSE(info.compilerAbi.isEmpty());
    EXPECT_FALSE(info.compilerVerboseOutput.isEmpty());
    // GCC/Clang print their banner; MSVC prints its compiler banner too.
    const QString output = info.compilerVerboseOutput.toLower();
    EXPECT_TRUE(output.contains(QStringLiteral("gcc"))
                || output.contains(QStringLiteral("clang"))
                || output.contains(QStringLiteral("microsoft")))
        << info.compilerVerboseOutput.toStdString();
}

TEST(AboutInfo, WithoutACompilerTheBoxSaysSo)
{
    AboutInfo info = completeInfo();
    info.hasCompiler = false;
    info.compilerName.clear();
    info.compilerVersion.clear();
    info.compilerAbi.clear();
    info.compilerPath.clear();
    info.compilerVerboseOutput.clear();

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("无法确定编译本 IDE 的编译器")));
    // Qt rows stay: they describe the running binary, not the ecosystem.
    EXPECT_TRUE(html.contains(QStringLiteral("6.4.2")));
    EXPECT_TRUE(html.contains(QStringLiteral("Qt ABI")));
    // And it must not claim a compiler it does not have.
    EXPECT_FALSE(html.contains(QStringLiteral("编译器 ABI")));
    EXPECT_FALSE(html.contains(QStringLiteral("/usr/bin/g++")));
}

TEST(AboutInfo, KitIsShownSeparatelyFromTheBuildCompiler)
{
    AboutInfo info = completeInfo();
    info.kitName = QStringLiteral("Embedded ARM");

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("当前 Kit")));
    EXPECT_TRUE(html.contains(QStringLiteral("Embedded ARM")));
    // The kit does not replace the build compiler rows.
    EXPECT_TRUE(html.contains(QStringLiteral("GCC 13.2.0")));
}

TEST(AboutInfo, ProbeOutputAndValuesAreHtmlEscaped)
{
    // A path may contain '<' or '&' on any platform, and compiler output can
    // contain anything at all; the box must not turn it into markup.
    AboutInfo info = completeInfo();
    info.compilerPath = QStringLiteral("/opt/<weird>&/bin/g++");
    info.compilerVerboseOutput = QStringLiteral("<gcc>& output");

    const QString html = LightCpp::App::aboutHtml(info);
    EXPECT_TRUE(html.contains(QStringLiteral("&lt;weird&gt;&amp;")));
    EXPECT_FALSE(html.contains(QStringLiteral("<weird>")));
    EXPECT_TRUE(html.contains(QStringLiteral("&lt;gcc&gt;&amp; output")));
    EXPECT_FALSE(html.contains(QStringLiteral("<gcc>& output")));
}
