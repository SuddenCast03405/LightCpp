// build.zig targets/steps, build.zig.zon dependencies and zls compatibility.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "ZigBuildInfo.hpp"

namespace Zig = LightCpp::Plugins::Zig;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(ZigBuildInfo, FindsTargetsAndSteps)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("build.zig")), R"(
pub fn build(b: *std.Build) void {
    const exe = b.addExecutable(.{ .name = "app", .root_source_file = b.path("src/main.zig") });
    const tests = b.addTest(.{ .name = "unit", .root_source_file = b.path("src/main.zig") });
    const run_step = b.step("run", "Run the app");
    const test_step = b.step("test", "Run tests");
}
)");
    const Zig::ZigBuildInfo info = Zig::readZigBuildInfo(dir.path());
    EXPECT_EQ(info.targetNames(), (QStringList{QStringLiteral("app"),
                                               QStringLiteral("unit")}));
    EXPECT_EQ(info.steps, (QStringList{QStringLiteral("run"),
                                       QStringLiteral("test")}));
    EXPECT_EQ(info.targets.first().kind, QStringLiteral("executable"));
    EXPECT_EQ(info.targets.at(1).kind, QStringLiteral("test"));
}

TEST(ZigBuildInfo, ReadsZonMetadataAndDependencies)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("build.zig.zon")), R"(
.{
    .name = .my_app,
    .version = "1.2.0",
    .minimum_zig_version = "0.13.0",
    .dependencies = .{
        .zlib = .{ .url = "https://example.com/zlib.tar.gz", .hash = "abc" },
    },
}
)");
    const Zig::ZigBuildInfo info = Zig::readZigBuildInfo(dir.path());
    EXPECT_EQ(info.packageName, QStringLiteral("my_app"));
    EXPECT_EQ(info.version, QStringLiteral("1.2.0"));
    EXPECT_EQ(info.minimumZigVersion, QStringLiteral("0.13.0"));
    ASSERT_EQ(info.dependencies.size(), 1);
    EXPECT_EQ(info.dependencies.first().name, QStringLiteral("zlib"));
    EXPECT_EQ(info.dependencies.first().hash, QStringLiteral("abc"));
}

TEST(ZigBuildInfo, ZlsMustMatchTheCompilerMinorVersion)
{
    EXPECT_TRUE(Zig::zlsMatchesZig("0.13.0", "0.13.0-dev.1"));
    EXPECT_FALSE(Zig::zlsMatchesZig("0.12.0", "0.13.0"));
    EXPECT_TRUE(Zig::zlsMatchesZig(QString(), "0.13.0"));
}
