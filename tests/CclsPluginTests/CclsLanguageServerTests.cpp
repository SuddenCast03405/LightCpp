// CclsPluginTests — the ccls launch policy.
//
// ccls is the alternative engine, so the cases that matter are the ones where
// it differs from clangd: no clangd-style flags (it exits on them), and
// everything routed through --init=<json> instead. The JSON is parsed back
// rather than string-compared — key order is not part of the contract, the
// values are.

#include "CclsLanguageServer.hpp"

#include <gtest/gtest.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>

using LightCpp::Plugin::Ccls::CclsLanguageServer;
using LightCpp::Plugin::LanguageServerContext;
using LightCpp::Plugin::LanguageServerLaunch;

namespace {

const CclsLanguageServer& server()
{
    static const CclsLanguageServer instance;
    return instance;
}

/// The --init payload of a launch, parsed. An empty object means the launch
/// sent no --init at all (or sent more than one, which would be a bug the
/// single-entry check below catches).
QJsonObject initOf(const LanguageServerLaunch& launch, int* count = nullptr)
{
    QJsonObject init;
    int seen = 0;
    for (const QString& arg : launch.arguments) {
        if (!arg.startsWith(QStringLiteral("--init="))) {
            continue;
        }
        ++seen;
        init = QJsonDocument::fromJson(
                   arg.mid(QStringLiteral("--init=").size()).toUtf8())
                   .object();
    }
    if (count != nullptr) {
        *count = seen;
    }
    return init;
}

}  // namespace

TEST(CclsLanguageServer, ClaimsCppWithTheSameRankAsClangd)
{
    EXPECT_EQ(server().id(), QStringLiteral("ccls"));
    EXPECT_EQ(server().languageId(), QStringLiteral("cpp"));
    EXPECT_TRUE(server().filePatterns().contains(QStringLiteral("*.cpp")));
    EXPECT_TRUE(server().filePatterns().contains(QStringLiteral("*.h")));
    // Same rank as clangd: the settings' engine choice, not priority, decides
    // which of the two runs.
    EXPECT_EQ(server().priority(), 10);
}

TEST(CclsLanguageServer, SendsNothingWhenThereIsNothingToSay)
{
    LanguageServerContext context;
    const LanguageServerLaunch launch = server().launch(context);
    // No flags at all: ccls rejects even "--background-index", so an empty
    // argument list is the only safe default.
    EXPECT_TRUE(launch.arguments.isEmpty());
    EXPECT_TRUE(launch.initializationOptions.isEmpty());
}

TEST(CclsLanguageServer, ProjectDatabaseGoesIntoTheInitJson)
{
    LanguageServerContext context;
    context.projectDatabaseDirectory = QStringLiteral("/build/debug");

    const LanguageServerLaunch launch = server().launch(context);
    int count = 0;
    const QJsonObject init = initOf(launch, &count);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(init.value(QStringLiteral("compilationDatabaseDirectory"))
                  .toString(),
              QStringLiteral("/build/debug"));
    // A path, not a clangd flag: this is the whole difference between the two
    // engines' launch policies.
    for (const QString& arg : launch.arguments) {
        EXPECT_FALSE(arg.startsWith(QStringLiteral("--compile-commands-dir")));
    }
}

TEST(CclsLanguageServer, ToolchainFlagsGoIntoClangExtraArgs)
{
    LanguageServerContext context;
    context.toolchainArguments = {QStringLiteral("-isystem"),
                                  QStringLiteral("C:/msvc/include")};

    const LanguageServerLaunch launch = server().launch(context);
    const QJsonObject init = initOf(launch);
    const QJsonArray extra =
        init.value(QStringLiteral("clang")).toObject()
            .value(QStringLiteral("extraArgs")).toArray();
    ASSERT_EQ(extra.size(), 2);
    EXPECT_EQ(extra.at(0).toString(), QStringLiteral("-isystem"));
    EXPECT_EQ(extra.at(1).toString(), QStringLiteral("C:/msvc/include"));
}

TEST(CclsLanguageServer, BothSettingsShareOneInitObject)
{
    // ccls takes a single --init; two would override each other, and only the
    // last would survive.
    LanguageServerContext context;
    context.projectDatabaseDirectory = QStringLiteral("/build");
    context.toolchainArguments = {QStringLiteral("-target"),
                                  QStringLiteral("x86_64-linux-gnu")};

    const LanguageServerLaunch launch = server().launch(context);
    int count = 0;
    const QJsonObject init = initOf(launch, &count);
    EXPECT_EQ(count, 1);
    EXPECT_TRUE(init.contains(QStringLiteral("compilationDatabaseDirectory")));
    EXPECT_EQ(init.value(QStringLiteral("clang")).toObject()
                  .value(QStringLiteral("extraArgs")).toArray().size(),
              2);
}

TEST(CclsLanguageServer, ExplicitToolPathIsUsedAsGiven)
{
    EXPECT_EQ(CclsLanguageServer::resolveProgram(QStringLiteral("/opt/bin/ccls")),
              QStringLiteral("/opt/bin/ccls"));

    LanguageServerContext context;
    context.toolPath = QStringLiteral("/custom/ccls");
    const LanguageServerLaunch launch = server().launch(context);
    EXPECT_EQ(launch.id, QStringLiteral("ccls"));
    EXPECT_EQ(launch.program, QStringLiteral("/custom/ccls"));
    EXPECT_EQ(launch.languageId, QStringLiteral("cpp"));
}
