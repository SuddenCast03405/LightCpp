// Cargo workspace membership, profiles and clippy JSON diagnostics.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "CargoSupport.hpp"

namespace Rust = LightCpp::Plugins::Rust;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(CargoSupport, ReadsWorkspaceMembers)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QDir().mkpath(dir.filePath(QStringLiteral("crates/app")));
    QDir().mkpath(dir.filePath(QStringLiteral("crates/lib")));
    writeFile(dir.filePath(QStringLiteral("Cargo.toml")), R"(
[workspace]
members = [
    "crates/app",
    "crates/lib",
]
default-members = ["crates/app"]
)");
    const Rust::CargoWorkspace workspace =
        Rust::readCargoWorkspace(dir.filePath(QStringLiteral("Cargo.toml")));
    EXPECT_TRUE(workspace.virtualWorkspace);
    ASSERT_EQ(workspace.members.size(), 2);
    EXPECT_EQ(workspace.defaultMembers, QStringList{QStringLiteral("crates/app")});
}

TEST(CargoSupport, ReadsProfiles)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("Cargo.toml")), R"(
[package]
name = "app"

[profile.release]
lto = "thin"
opt-level = 3
debug = true
)");
    const QList<Rust::CargoProfile> profiles =
        Rust::readCargoProfiles(dir.filePath(QStringLiteral("Cargo.toml")));
    ASSERT_EQ(profiles.size(), 1);
    EXPECT_EQ(profiles.first().name, QStringLiteral("release"));
    EXPECT_EQ(profiles.first().lto, QStringLiteral("thin"));
    EXPECT_TRUE(profiles.first().debug);
}

TEST(CargoSupport, ParsesClippyJsonDiagnostics)
{
    const QString text =
        "{\"reason\":\"compiler-message\",\"message\":{\"level\":\"warning\","
        "\"message\":\"unused variable: `x`\",\"spans\":[{\"file_name\":"
        "\"src/main.rs\",\"line_start\":4,\"column_start\":9,"
        "\"is_primary\":true}]}}\n"
        "{\"reason\":\"build-finished\",\"success\":true}\n";
    const QList<LightCpp::Plugin::PluginDiagnostic> diagnostics =
        Rust::parseCargoDiagnostics(text);
    ASSERT_EQ(diagnostics.size(), 1);
    EXPECT_EQ(diagnostics.first().file, QStringLiteral("src/main.rs"));
    EXPECT_EQ(diagnostics.first().line, 4);
    EXPECT_EQ(diagnostics.first().column, 9);
    EXPECT_EQ(diagnostics.first().severity, 2);
}
