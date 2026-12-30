// Tests for clang-core's standalone tooling: the compilation database
// reader, the clang-tidy command/parser, and the .clang-format model.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "ClangFormatConfig.hpp"
#include "ClangTidyRunner.hpp"
#include "CompileDatabase.hpp"

namespace ClangCore = LightCpp::Plugin::ClangCore;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(CompileDatabase, SplitsACommandStringWithQuotes)
{
    const QStringList parts = ClangCore::splitCommandLine(
        QStringLiteral("/usr/bin/g++ -I\"/a b/include\" -DVALUE=1 -c x.cpp"));
    EXPECT_EQ(parts, (QStringList{QStringLiteral("/usr/bin/g++"),
                                  QStringLiteral("-I/a b/include"),
                                  QStringLiteral("-DVALUE=1"),
                                  QStringLiteral("-c"),
                                  QStringLiteral("x.cpp")}));
}

TEST(CompileDatabase, ParsesBothCommandSpellings)
{
    const QString json = QStringLiteral(R"([
      {"directory":"/proj/build","file":"a.cpp","command":"g++ -I/proj/inc -c a.cpp -o a.o"},
      {"directory":"/proj/build","file":"b.cpp","arguments":["clang++","-std=c++20","-c","b.cpp"],"output":"b.o"}
    ])");
    QString error;
    const QList<ClangCore::CompileCommand> commands =
        ClangCore::parseCompileDatabase(json, &error);
    ASSERT_TRUE(error.isEmpty());
    ASSERT_EQ(commands.size(), 2);
    EXPECT_EQ(commands.at(0).arguments.first(), QStringLiteral("g++"));
    EXPECT_EQ(commands.at(1).arguments.first(), QStringLiteral("clang++"));
}

TEST(CompileDatabase, RejectsNonArrayJson)
{
    QString error;
    EXPECT_TRUE(ClangCore::parseCompileDatabase(QStringLiteral("{}"), &error)
                    .isEmpty());
    EXPECT_FALSE(error.isEmpty());
}

TEST(CompileDatabase, FindsTheDatabaseUpwards)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString database = dir.filePath(QStringLiteral("build/compile_commands.json"));
    writeFile(database, "[]");
    const QString source = dir.filePath(QStringLiteral("src/main.cpp"));
    writeFile(source, "");
    EXPECT_EQ(ClangCore::findCompilationDatabase(source),
              QFileInfo(database).absoluteFilePath());
    EXPECT_EQ(ClangCore::compilationDatabaseDirectory(source),
              QFileInfo(database).absolutePath());
}

TEST(CompileDatabase, ArgumentsForStripsDriverAndOutput)
{
    const QString json = QStringLiteral(R"([
      {"directory":"/proj","file":"a.cpp","command":"/usr/bin/g++ -I/inc -c a.cpp -o build/a.o"}
    ])");
    const QList<ClangCore::CompileCommand> commands =
        ClangCore::parseCompileDatabase(json);
    const QStringList arguments =
        ClangCore::argumentsFor(commands, QStringLiteral("/proj/a.cpp"));
    EXPECT_EQ(arguments, (QStringList{QStringLiteral("-I/inc")}));
}

TEST(ClangTidyRunner, CommandCarriesDatabaseChecksAndFile)
{
    ClangCore::TidyOptions options;
    options.toolPath = QStringLiteral("/opt/clang-tidy");
    options.checks = QStringLiteral("bugprone-*");
    options.headerFilter = QStringLiteral("^/proj/.*");
    options.fix = true;
    const LightCpp::Plugin::FormatCommand command =
        ClangCore::ClangTidyRunner::commandFor(
            QStringLiteral("/proj/a.cpp"), options,
            QStringLiteral("/proj/build"));
    EXPECT_EQ(command.program, QStringLiteral("/opt/clang-tidy"));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-p")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("/proj/build")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("--checks=bugprone-*")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("--fix")));
    EXPECT_EQ(command.arguments.last(), QStringLiteral("/proj/a.cpp"));
    EXPECT_EQ(command.arguments.at(command.arguments.size() - 2),
              QStringLiteral("--"));
}

TEST(ClangTidyRunner, ParsesDiagnosticsAndFixIts)
{
    const QString output = QStringLiteral(
        "/proj/a.cpp:3:5: warning: use auto [modernize-use-auto]\n"
        "    int x = 1;\n"
        "    ^~~\n"
        "/proj/a.cpp:3:5: note: this fix-it\n"
        "fix-it:\"/proj/a.cpp\":{3:5-3:8}:\"auto \"\n");
    const ClangCore::TidyResult result =
        ClangCore::ClangTidyRunner::parse(output);
    ASSERT_EQ(result.diagnostics.size(), 2);
    EXPECT_EQ(result.diagnostics.at(0).line, 3);
    EXPECT_EQ(result.diagnostics.at(0).column, 5);
    EXPECT_EQ(result.diagnostics.at(0).severity, QStringLiteral("warning"));
    EXPECT_EQ(result.diagnostics.at(0).message, QStringLiteral("use auto"));
    EXPECT_EQ(result.diagnostics.at(0).check,
              QStringLiteral("modernize-use-auto"));
    ASSERT_EQ(result.fixIts.size(), 1);
    EXPECT_EQ(result.fixIts.first().line, 3);
    EXPECT_EQ(result.fixIts.first().column, 5);
    EXPECT_EQ(result.fixIts.first().endColumn, 8);
    EXPECT_EQ(result.fixIts.first().replacement, QStringLiteral("auto "));
}

TEST(ClangTidyRunner, AppliesFixesBackToFront)
{
    const QString text = QStringLiteral("int  x = 1;\nint  y = 2;\n");
    QList<ClangCore::TidyFixIt> fixes;
    ClangCore::TidyFixIt first;
    first.file = QStringLiteral("/proj/a.cpp");
    first.line = 1;
    first.column = 5;
    first.endLine = 1;
    first.endColumn = 5;
    first.replacement = QStringLiteral("_");
    fixes.append(first);
    ClangCore::TidyFixIt second;
    second.file = QStringLiteral("/proj/a.cpp");
    second.line = 2;
    second.column = 5;
    second.endLine = 2;
    second.endColumn = 5;
    second.replacement = QStringLiteral("_");
    fixes.append(second);
    const QString updated = ClangCore::ClangTidyRunner::applyFixIts(
        text, QStringLiteral("/proj/a.cpp"), fixes);
    EXPECT_EQ(updated, QStringLiteral("int _ x = 1;\nint _ y = 2;\n"));
}

TEST(ClangTidyRunner, FixesForOtherFilesAreIgnored)
{
    const QString text = QStringLiteral("int x;\n");
    QList<ClangCore::TidyFixIt> fixes;
    ClangCore::TidyFixIt fix;
    fix.file = QStringLiteral("/other/b.cpp");
    fix.line = 1;
    fix.column = 5;
    fix.endLine = 1;
    fix.endColumn = 6;
    fix.replacement = QStringLiteral("y");
    fixes.append(fix);
    EXPECT_EQ(ClangCore::ClangTidyRunner::applyFixIts(
                  text, QStringLiteral("/proj/a.cpp"), fixes),
              text);
}

TEST(ClangTidyRunner, NamedProfilesAreStable)
{
    EXPECT_TRUE(ClangCore::ClangTidyRunner::checksForProfile(
                    QStringLiteral("default"))
                    .isEmpty());
    EXPECT_EQ(ClangCore::ClangTidyRunner::checksForProfile(
                  QStringLiteral("bugprone")),
              QStringLiteral("bugprone-*"));
    EXPECT_TRUE(ClangCore::ClangTidyRunner::checksForProfile(
                    QStringLiteral("nonsense"))
                    .isEmpty());
}

TEST(ClangFormatConfig, ParsesKeysAndKeepsComments)
{
    const QString text = QStringLiteral("# project style\n"
                                        "BasedOnStyle: Google\n"
                                        "IndentWidth: 2  # two spaces\n"
                                        "---\n");
    const ClangCore::ClangFormatConfig config =
        ClangCore::parseClangFormat(text);
    ASSERT_TRUE(config.valid);
    EXPECT_EQ(config.value(QStringLiteral("BasedOnStyle")),
              QStringLiteral("Google"));
    EXPECT_EQ(config.value(QStringLiteral("IndentWidth")), QStringLiteral("2"));
    EXPECT_TRUE(config.preamble.contains(QStringLiteral("# project style")));
}

TEST(ClangFormatConfig, RejectsAnUnparseableLine)
{
    const ClangCore::ClangFormatConfig config =
        ClangCore::parseClangFormat(QStringLiteral("this is not yaml\n"));
    EXPECT_FALSE(config.valid);
    EXPECT_FALSE(config.error.isEmpty());
}

TEST(ClangFormatConfig, SetValueReplacesAndSerializes)
{
    ClangCore::ClangFormatConfig config =
        ClangCore::parseClangFormat(QStringLiteral("IndentWidth: 2\n"));
    config.setValue(QStringLiteral("IndentWidth"), QStringLiteral("4"));
    config.setValue(QStringLiteral("ColumnLimit"), QStringLiteral("100"));
    const QString serialized = ClangCore::serializeClangFormat(config);
    EXPECT_TRUE(serialized.contains(QStringLiteral("IndentWidth: 4")));
    EXPECT_TRUE(serialized.contains(QStringLiteral("ColumnLimit: 100")));
    EXPECT_EQ(serialized.count(QStringLiteral("IndentWidth")), 1);
    EXPECT_TRUE(serialized.endsWith(QLatin1Char('\n')));
}

TEST(ClangFormatConfig, FindsTheNearestFile)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString config = dir.filePath(QStringLiteral(".clang-format"));
    writeFile(config, "BasedOnStyle: LLVM\n");
    const QString source = dir.filePath(QStringLiteral("src/a.cpp"));
    writeFile(source, "");
    EXPECT_EQ(ClangCore::findClangFormatFile(source),
              QFileInfo(config).absoluteFilePath());
}
