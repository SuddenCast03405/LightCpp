// ClangCorePluginTests — the clang-format command lines the plugin supplies.
//
// These assertions used to live in LightCppAppTests/CodeFormatterTests, next
// to the process state machine, because the IDE built the command line itself.
// Splitting them out is the point of the migration: the flags are the plugin's
// contract, and they are now tested where they are defined.
//
// No clang-format binary is required: every case asserts on strings.

#include "ClangFormatFormatter.hpp"

#include <gtest/gtest.h>

#include <QString>
#include <QStringList>

using LightCpp::Plugin::ClangCore::ClangFormatFormatter;
using LightCpp::Plugin::FormatCommand;
using LightCpp::Plugin::FormatOptions;

namespace {

const ClangFormatFormatter& formatter()
{
    static const ClangFormatFormatter instance;
    return instance;
}

bool contains(const QStringList& list, const QString& needle)
{
    return list.contains(needle);
}

}  // namespace

TEST(ClangFormatArguments, BaseArgumentsNameTheStyleAndFallback)
{
    const QStringList args = ClangFormatFormatter::baseArguments(FormatOptions{});
    EXPECT_TRUE(contains(args, QStringLiteral("-style=file")));
    EXPECT_TRUE(
        contains(args, QStringLiteral("--fallback-style=")
                           + QString::fromLatin1(ClangFormatFormatter::kFallbackStyle)));
}

TEST(ClangFormatArguments, AConfiguredStyleReplacesTheBuiltInFallback)
{
    FormatOptions options;
    options.fallbackStyle = QStringLiteral("Google");
    EXPECT_TRUE(contains(ClangFormatFormatter::baseArguments(options),
                         QStringLiteral("--fallback-style=Google")));
}

TEST(ClangFormatArguments, FileAsAStyleKeepsTheBuiltInFallback)
{
    // "file" is what -style=file already does, so passing it on would be a
    // no-op dressed up as a setting; the built-in preset stays in charge.
    FormatOptions options;
    options.fallbackStyle = QStringLiteral("file");
    EXPECT_TRUE(
        contains(ClangFormatFormatter::baseArguments(options),
                 QStringLiteral("--fallback-style=")
                     + QString::fromLatin1(ClangFormatFormatter::kFallbackStyle)));

    options.fallbackStyle = QString();
    EXPECT_TRUE(
        contains(ClangFormatFormatter::baseArguments(options),
                 QStringLiteral("--fallback-style=")
                     + QString::fromLatin1(ClangFormatFormatter::kFallbackStyle)));
}

TEST(ClangFormatArguments, BufferCommandNamesTheAssumedFile)
{
    const FormatCommand command =
        formatter().commandForBuffer(QStringLiteral("a.cpp"), FormatOptions{});
    EXPECT_TRUE(contains(command.arguments, QStringLiteral("-style=file")));
    EXPECT_TRUE(contains(command.arguments,
                         QStringLiteral("--assume-filename=a.cpp")));
}

TEST(ClangFormatArguments, BufferCommandOmitsTheAssumedFileWhenThereIsNone)
{
    const FormatCommand command =
        formatter().commandForBuffer(QString(), FormatOptions{});
    for (const QString& arg : command.arguments) {
        EXPECT_FALSE(arg.startsWith(QStringLiteral("--assume-filename")))
            << arg.toStdString();
    }
}

TEST(ClangFormatArguments, FileCommandFormatsInPlace)
{
    const FormatCommand command =
        formatter().commandForFile(QStringLiteral("/tmp/x.cpp"), FormatOptions{});
    EXPECT_TRUE(contains(command.arguments, QStringLiteral("-i")));
    EXPECT_TRUE(contains(command.arguments, QStringLiteral("/tmp/x.cpp")));
    // -i must be followed by the file: clang-format treats every non-flag
    // argument as an input, so the order is part of the contract.
    const int inPlace = command.arguments.indexOf(QStringLiteral("-i"));
    ASSERT_GE(inPlace, 0);
    EXPECT_GT(command.arguments.size(), inPlace + 1);
}

TEST(ClangFormatArguments, AnExplicitToolPathWinsOverPath)
{
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/llvm/bin/clang-format");
    EXPECT_EQ(ClangFormatFormatter::resolveProgram(options),
              QStringLiteral("/opt/llvm/bin/clang-format"));
    // An explicit path that does not exist must not claim to be available:
    // the process launch would fail later with a vaguer message.
    EXPECT_FALSE(formatter().isAvailable(options));
}

TEST(ClangFormatArguments, ClaimsTheCppExtensions)
{
    const QStringList patterns = formatter().filePatterns();
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.cpp")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.hpp")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.c")));
    EXPECT_EQ(formatter().languageId(), QStringLiteral("cpp"));
}
