// Tests for the C/C++ toolchain scanner and health check.
//
// The fake compiler is a shell script: it answers exactly the flags the
// scanner asks and nothing else, so a failure here means the scanner asked
// the wrong question, not that a real compiler changed its output format.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "CppToolchainScan.hpp"

namespace Toolchain = LightCpp::Plugins::CppToolchain;

namespace {

void writeExecutable(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
    file.close();
    ASSERT_TRUE(file.setPermissions(QFile::ReadOwner | QFile::WriteOwner
                                    | QFile::ExeOwner | QFile::ReadGroup
                                    | QFile::ExeGroup | QFile::ReadOther
                                    | QFile::ExeOther));
}

/// A compiler that answers --version/--dumpmachine/-print-file-name and has
/// a sysroot, include dir, libstdc++ and linker next to it.
QString installFakeToolchain(const QTemporaryDir& dir)
{
    const QString bin = dir.filePath(QStringLiteral("fake/bin"));
    const QString includeDir = dir.filePath(QStringLiteral("fake/include"));
    const QString libDir = dir.filePath(QStringLiteral("fake/lib"));
    QDir().mkpath(includeDir);
    QDir().mkpath(libDir);
    writeExecutable(QDir(libDir).filePath(QStringLiteral("libstdc++.so")), "");
    writeExecutable(QDir(bin).filePath(QStringLiteral("ld")), "");

    const QString compiler = QDir(bin).filePath(QStringLiteral("g++"));
    const QByteArray script =
        "#!/bin/sh\n"
        "case \"$1\" in\n"
        "--version) echo 'g++ (Fake) 13.2.0';;\n"
        "--dumpmachine) echo 'x86_64-fake-linux-gnu';;\n"
        "--print-sysroot) echo '';;\n"
        "-print-file-name=include) echo '" + includeDir.toUtf8() + "';;\n"
        "-print-file-name=libstdc++.so) echo '" + libDir.toUtf8()
        + "/libstdc++.so';;\n"
        "-print-prog-name=ld) echo '" + QDir(bin).filePath(QStringLiteral("ld")).toUtf8()
        + "';;\n"
        "*) exit 1;;\n"
        "esac\n";
    writeExecutable(compiler, script);
    return compiler;
}

}  // namespace

TEST(CppToolchainScan, InspectsAVersionAndTarget)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString compiler = installFakeToolchain(dir);
    const Toolchain::DiscoveredToolchain toolchain =
        Toolchain::inspectCompiler(compiler);
    ASSERT_TRUE(toolchain.usable) << toolchain.problems.join("; ").toStdString();
    EXPECT_EQ(toolchain.version, QStringLiteral("13.2.0"));
    EXPECT_EQ(toolchain.targetTriple, QStringLiteral("x86_64-fake-linux-gnu"));
    EXPECT_EQ(toolchain.family, QStringLiteral("gcc"));
    EXPECT_FALSE(toolchain.id.isEmpty());
}

TEST(CppToolchainScan, BrokenCompilerIsReportedNotThrown)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString compiler = dir.filePath(QStringLiteral("bin/broken-g++"));
    writeExecutable(compiler, "#!/bin/sh\nexit 1\n");
    const Toolchain::DiscoveredToolchain toolchain =
        Toolchain::inspectCompiler(compiler);
    EXPECT_FALSE(toolchain.usable);
    EXPECT_FALSE(toolchain.problems.isEmpty());
}

TEST(CppToolchainScan, ScanRootsFindsTheFakeCompilerOnce)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString compiler = installFakeToolchain(dir);
    const QVector<Toolchain::DiscoveredToolchain> found =
        Toolchain::scanRoots({QFileInfo(compiler).absolutePath()});
    ASSERT_EQ(found.size(), 1);
    EXPECT_EQ(found.first().compilerPath,
              QFileInfo(compiler).absoluteFilePath());
}

TEST(CppToolchainScan, HealthCheckAcceptsACompleteToolchain)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString compiler = installFakeToolchain(dir);
    const Toolchain::DiscoveredToolchain toolchain =
        Toolchain::inspectCompiler(compiler);
    const Toolchain::HealthReport report = Toolchain::checkHealth(toolchain);
    EXPECT_TRUE(report.ok) << report.problems.join("; ").toStdString();
}

TEST(CppToolchainScan, HealthCheckNamesTheMissingLinker)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString compiler = installFakeToolchain(dir);
    QFile::remove(QFileInfo(compiler).absolutePath()
                  + QStringLiteral("/ld"));
    const Toolchain::DiscoveredToolchain toolchain =
        Toolchain::inspectCompiler(compiler);
    const Toolchain::HealthReport report = Toolchain::checkHealth(toolchain);
    EXPECT_FALSE(report.ok);
    EXPECT_TRUE(report.problems.join("; ").contains(QStringLiteral("linker")));
}

TEST(CppToolchainScan, SanitizerPresets)
{
    EXPECT_TRUE(Toolchain::sanitizerFlags(QStringLiteral("none")).isEmpty());
    EXPECT_EQ(Toolchain::sanitizerFlags(QStringLiteral("address")),
              (QStringList{QStringLiteral("-fsanitize=address"),
                           QStringLiteral("-fno-omit-frame-pointer")}));
    EXPECT_EQ(Toolchain::sanitizerFlags(QStringLiteral("tsan")),
              QStringList{QStringLiteral("-fsanitize=thread")});
    EXPECT_EQ(Toolchain::sanitizerFlags(QStringLiteral("asan+ubsan")),
              (QStringList{QStringLiteral("-fsanitize=address,undefined"),
                           QStringLiteral("-fno-omit-frame-pointer")}));
    EXPECT_TRUE(Toolchain::sanitizerFlags(QStringLiteral("nope")).isEmpty());
}

TEST(CppToolchainScan, StandardFlagsAreValidated)
{
    EXPECT_EQ(Toolchain::standardFlag(QStringLiteral("c++"),
                                      QStringLiteral("c++20")),
              QStringLiteral("-std=c++20"));
    EXPECT_EQ(Toolchain::standardFlag(QStringLiteral("c"),
                                      QStringLiteral("c17")),
              QStringLiteral("-std=c17"));
    EXPECT_TRUE(Toolchain::standardFlag(QStringLiteral("c++"),
                                        QStringLiteral("c++03x"))
                    .isEmpty());
    EXPECT_TRUE(Toolchain::standardFlag(QStringLiteral("c"),
                                        QStringLiteral("c++20"))
                    .isEmpty());
}
