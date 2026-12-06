// ClangdLanguageServerTests — the clangd launch policy the plugin owns.
//
// These flags used to be built inside LanguageServerClient::start(), which
// meant the host had to recognise its own server by file name to decide
// whether a flag was legal. They are the plugin's contract now: what a test
// can pin down without a clangd binary is exactly what the host hands to
// QProcess — the program and the argument list — so that is what is asserted.

#include "ClangdLanguageServer.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

using LightCpp::Plugin::ClangCore::ClangdLanguageServer;
using LightCpp::Plugin::LanguageServerContext;
using LightCpp::Plugin::LanguageServerLaunch;

namespace {

const ClangdLanguageServer& server()
{
    static const ClangdLanguageServer instance;
    return instance;
}

bool contains(const QStringList& list, const QString& needle)
{
    return list.contains(needle);
}

/// The compile_flags.txt the plugin wrote, split back into lines. Empty when
/// the file is absent.
QStringList flagsFileLines(const QString& directory)
{
    QFile file(QDir(directory).filePath(QStringLiteral("compile_flags.txt")));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QString text = QString::fromUtf8(file.readAll());
    return text.split(u'\n', Qt::SkipEmptyParts);
}

}  // namespace

TEST(ClangdLanguageServer, ClaimsCppAndHeaders)
{
    EXPECT_EQ(server().id(), QStringLiteral("clangd"));
    EXPECT_EQ(server().languageId(), QStringLiteral("cpp"));
    const QStringList patterns = server().filePatterns();
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.cpp")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.h")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.hpp")));
    // Same rank as ccls: the settings' engine choice decides between them.
    EXPECT_EQ(server().priority(), 10);
}

TEST(ClangdLanguageServer, BaseArgumentsKeepTheServerLight)
{
    LanguageServerContext context;
    const QStringList args = ClangdLanguageServer::argumentsFor(context, {});
    // No background index (it would write caches into the source tree), no
    // clang-tidy on every keystroke, PCH kept off disk.
    EXPECT_TRUE(contains(args, QStringLiteral("--background-index=false")));
    EXPECT_TRUE(contains(args, QStringLiteral("--clang-tidy=false")));
    EXPECT_TRUE(contains(args, QStringLiteral("--pch-storage=memory")));
    // Nothing to point at: no database flag at all.
    for (const QString& arg : args) {
        EXPECT_FALSE(arg.startsWith(QStringLiteral("--compile-commands-dir=")));
    }
}

TEST(ClangdLanguageServer, FallbackStyleBecomesAFlagWhenItNamesAPreset)
{
    LanguageServerContext context;
    context.settings.insert(QStringLiteral("fallbackStyle"),
                            QStringLiteral("LLVM"));
    EXPECT_TRUE(contains(ClangdLanguageServer::argumentsFor(context, {}),
                         QStringLiteral("--fallback-style=LLVM")));

    // "file" means "discover a .clang-format", which clangd does anyway; as a
    // --fallback-style value it would be taken as a style name and make things
    // worse, so the plugin must not pass it on.
    LanguageServerContext fileStyle;
    fileStyle.settings.insert(QStringLiteral("fallbackStyle"),
                              QStringLiteral("file"));
    for (const QString& arg :
         ClangdLanguageServer::argumentsFor(fileStyle, {})) {
        EXPECT_FALSE(arg.startsWith(QStringLiteral("--fallback-style=")));
    }
}

TEST(ClangdLanguageServer, ProjectDatabaseWinsOverSynthesisedFlags)
{
    LanguageServerContext context;
    context.projectDatabaseDirectory = QStringLiteral("/build/debug");
    context.toolchainArguments = {QStringLiteral("-isystem"),
                                  QStringLiteral("/opt/gcc/include")};

    QTemporaryDir scratch;
    ASSERT_TRUE(scratch.isValid());
    const QStringList args =
        ClangdLanguageServer::argumentsFor(context, scratch.path());

    EXPECT_TRUE(contains(args, QStringLiteral("--compile-commands-dir=/build/debug")));
    // The project's own database carries the real -I flags; a generated file
    // would only compete with it, so it must not be written.
    EXPECT_TRUE(flagsFileLines(scratch.path()).isEmpty());
}

TEST(ClangdLanguageServer, ToolchainFlagsBecomeACompileFlagsFile)
{
    LanguageServerContext context;
    context.toolchainArguments = {QStringLiteral("-target"),
                                  QStringLiteral("x86_64-w64-mingw32"),
                                  QStringLiteral("-isystem"),
                                  QStringLiteral("C:/msvc/include")};

    QTemporaryDir scratch;
    ASSERT_TRUE(scratch.isValid());
    const QStringList args =
        ClangdLanguageServer::argumentsFor(context, scratch.path());

    // One argument per line, no quoting: compile_flags.txt is literal.
    const QStringList lines = flagsFileLines(scratch.path());
    ASSERT_EQ(lines.size(), 4);
    EXPECT_EQ(lines[0], QStringLiteral("-target"));
    EXPECT_EQ(lines[1], QStringLiteral("x86_64-w64-mingw32"));
    EXPECT_EQ(lines[2], QStringLiteral("-isystem"));
    EXPECT_EQ(lines[3], QStringLiteral("C:/msvc/include"));

    EXPECT_TRUE(contains(args, QStringLiteral("--compile-commands-dir=")
                                   + scratch.path()));
}

TEST(ClangdLanguageServer, ClangTidyFollowsTheSetting)
{
    // Off by default: an expensive check that the user did not ask for.
    LanguageServerContext off;
    EXPECT_TRUE(contains(ClangdLanguageServer::argumentsFor(off, {}),
                         QStringLiteral("--clang-tidy=false")));

    LanguageServerContext on;
    on.settings.insert(QStringLiteral("tidy"), true);
    const QStringList args = ClangdLanguageServer::argumentsFor(on, {});
    EXPECT_TRUE(contains(args, QStringLiteral("--clang-tidy")));
    EXPECT_FALSE(contains(args, QStringLiteral("--clang-tidy=false")));
}

TEST(ClangdLanguageServer, ProjectClangFormatBeatsTheFallbackPreset)
{
    QTemporaryDir project;
    ASSERT_TRUE(project.isValid());
    QFile config(QDir(project.path()).filePath(QStringLiteral(".clang-format")));
    ASSERT_TRUE(config.open(QIODevice::WriteOnly));
    config.write("BasedOnStyle: Google\n");
    config.close();

    const QString source = QDir(project.path()).filePath(QStringLiteral("a.cpp"));
    QFile file(source);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.close();

    LanguageServerContext context;
    context.filePath = source;
    context.settings.insert(QStringLiteral("fallbackStyle"),
                            QStringLiteral("LLVM"));

    // The user's preset only applies when the project has no file of its own;
    // passing both would be misleading in the log and dead on the wire.
    for (const QString& arg : ClangdLanguageServer::argumentsFor(context, {})) {
        EXPECT_FALSE(arg.startsWith(QStringLiteral("--fallback-style=")));
    }

    // The same answer is reported, so the log can say which file won.
    LanguageServerContext withPath = context;
    withPath.toolPath = QStringLiteral("/custom/clangd");
    const LanguageServerLaunch launch = server().launch(withPath);
    const QString expected =
        QStringLiteral("clang-format: %1")
            .arg(QDir(project.path()).filePath(QStringLiteral(".clang-format")));
    EXPECT_TRUE(launch.notes.contains(expected));
}

TEST(ClangdLanguageServer, NotesSayWhenTidyIsOff)
{
    LanguageServerContext context;
    context.toolPath = QStringLiteral("/custom/clangd");
    const LanguageServerLaunch launch = server().launch(context);
    EXPECT_TRUE(launch.notes.contains(QStringLiteral("clang-tidy checks: off")));

    LanguageServerContext tidy;
    tidy.toolPath = QStringLiteral("/custom/clangd");
    tidy.settings.insert(QStringLiteral("tidy"), true);
    const LanguageServerLaunch tidyLaunch = server().launch(tidy);
    EXPECT_FALSE(tidyLaunch.notes.contains(QStringLiteral("clang-tidy checks: off")));
}

TEST(ClangdLanguageServer, ExplicitToolPathIsUsedAsGiven)
{
    // A path the user typed is trusted verbatim: substituting a different
    // clangd would build a server the user did not ask for.
    EXPECT_EQ(ClangdLanguageServer::resolveProgram(QStringLiteral("/opt/llvm/bin/clangd")),
              QStringLiteral("/opt/llvm/bin/clangd"));

    LanguageServerContext context;
    context.toolPath = QStringLiteral("/custom/clangd");
    const LanguageServerLaunch launch = server().launch(context);
    EXPECT_EQ(launch.id, QStringLiteral("clangd"));
    EXPECT_EQ(launch.program, QStringLiteral("/custom/clangd"));
    EXPECT_EQ(launch.languageId, QStringLiteral("cpp"));
    // clangd is configured on the command line; the handshake stays empty.
    EXPECT_TRUE(launch.initializationOptions.isEmpty());
}
