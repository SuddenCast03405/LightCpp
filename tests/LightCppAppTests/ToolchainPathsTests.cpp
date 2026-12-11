// ToolchainLocator — 工具在哪儿，以及"没找到"是什么意思。
//
// 这里只验证机制，不验证名字：文件里没有 g++/clangd 这种具体程序名，
// 名字由 ToolchainProvider 的角色清单提供（见 CppToolchainPlugin）。
//
// 真正重要的性质不是"本机选中了哪个目录"，而是答案从不凭空编造：
// 空字符串或者一个真在磁盘上的路径，二者只能其一。

#include "LightCpp/Plugin/ToolchainLocator.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using namespace LightCpp::Plugin::ToolchainLocator;

namespace {

/// Predicate over a fixed set of directories: exactly what the real callers do
/// with QFileInfo::exists, without a filesystem.
std::function<bool(const QString&)> containing(const QStringList& dirs)
{
    return [dirs](const QString& dir) { return dirs.contains(dir); };
}

QStringList list(std::initializer_list<const char*> items)
{
    QStringList out;
    for (const char* item : items) {
        out.append(QString::fromLatin1(item));
    }
    return out;
}

}  // namespace

TEST(ToolchainLocator, TheFirstCandidateThatHasTheToolWins)
{
    const QStringList candidates =
        list({"/nowhere/a", "/nowhere/b", "/nowhere/c"});
    EXPECT_EQ(firstWithTool(candidates, containing(list({"/nowhere/c"}))),
              QStringLiteral("/nowhere/c"));
}

TEST(ToolchainLocator, CandidatesWithoutTheToolAreSkipped)
{
    const QStringList candidates = list({"/first", "/second"});
    EXPECT_EQ(firstWithTool(candidates, containing(list({"/second"}))),
              QStringLiteral("/second"));
}

TEST(ToolchainLocator, ACandidateThatIsNotThereIsNotTheAnswer)
{
    // The shape of the defect this mechanism was written for: the old code
    // answered with a compiled-in path whether or not it existed.
    EXPECT_TRUE(firstWithTool(list({"/gone"}), containing({})).isEmpty());
}

TEST(ToolchainLocator, AnEmptyCandidateNeverMatches)
{
    const auto yes = [](const QString&) { return true; };
    EXPECT_TRUE(firstWithTool(list({"", "/x"}), yes) == QStringLiteral("/x"));
}

TEST(ToolchainLocator, NoCandidatesAtAllIsEmpty)
{
    const auto yes = [](const QString&) { return true; };
    EXPECT_TRUE(firstWithTool(QStringList(), yes).isEmpty());
}

// --- the real resolver, with names the caller supplies --------------------

TEST(ToolchainLocator, FindInBinOnlyAnswersWithARealExecutable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString bin = dir.path();

    // A same-named directory is not a tool.
    ASSERT_TRUE(QDir(bin).mkpath(QStringLiteral("faketool")));
    EXPECT_TRUE(findInBin(bin, {QStringLiteral("faketool")}).isEmpty());

    QFile script(QDir(bin).filePath(QStringLiteral("realtool")));
    ASSERT_TRUE(script.open(QIODevice::WriteOnly));
    script.write("#!/bin/sh\nexit 0\n");
    script.close();
    script.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner
                          | QFileDevice::ExeOwner);
    EXPECT_EQ(findInBin(bin, {QStringLiteral("realtool")}),
              QDir(bin).filePath(QStringLiteral("realtool")));
}

TEST(ToolchainLocator, CandidateBinDirectoriesCoverTheMsys2Layout)
{
    const QStringList dirs = candidateBinDirectories(QStringLiteral("/msys64"));
    EXPECT_TRUE(dirs.contains(QStringLiteral("ucrt64/bin")));
    EXPECT_TRUE(dirs.contains(QStringLiteral("mingw64/bin")));
    EXPECT_TRUE(dirs.contains(QStringLiteral("bin")));
}

TEST(ToolchainLocator, HostBinIsEitherEmptyOrAContainingDirectory)
{
    const QStringList names = {QStringLiteral("sh"), QStringLiteral("sh.exe")};
    const QString bin = hostBin(names);
    if (bin.isEmpty()) {
        return;  // an honest answer, not a failure
    }
    EXPECT_TRUE(QFileInfo(bin).isDir()) << bin.toStdString();
    EXPECT_FALSE(findInBin(bin, names).isEmpty())
        << "hostBin() answered " << bin.toStdString()
        << ", which holds none of the requested executables";
}

TEST(ToolchainLocator, LocateToolAnswersWithAPathThatExists)
{
    const QStringList names = {QStringLiteral("git"), QStringLiteral("git.exe")};
    const QString path = locateTool(QString(), names);
    if (!path.isEmpty()) {
        EXPECT_TRUE(QFileInfo::exists(path)) << path.toStdString();
    }
}
