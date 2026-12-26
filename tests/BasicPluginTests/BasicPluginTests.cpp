#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include "BasicDiagnosticsParser.hpp"
#include "BasicFormatter.hpp"
#include "BasicProject.hpp"
#include "BasicTokenScan.hpp"

using LightCpp::Plugin::Basic::BasicDiagnosticsParser;
using LightCpp::Plugin::Basic::BasicFormatter;
using LightCpp::Plugin::Basic::BasicProject;
using LightCpp::Plugin::Basic::TokenScan::Kind;
using LightCpp::Plugin::Basic::TokenScan::scan;
using LightCpp::Plugin::FormatOptions;
using LightCpp::Plugin::PluginDiagnostic;
using LightCpp::Plugins::Support::LanguageToolSettings;

namespace {

void writeFile(const QString& path, const QString& text)
{
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QTextStream(&file) << text;
}

bool hasSpan(const QList<LightCpp::Plugin::Basic::TokenScan::Span>& spans,
             Kind kind)
{
    for (const auto& span : spans) {
        if (span.kind == kind) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(BasicTokenScan, QuotesInsideAStringDoNotStartAComment)
{
    const auto line = scan(QStringLiteral("print \"don't\" ' trailing"), false);
    ASSERT_TRUE(hasSpan(line.spans, Kind::Literal));
    ASSERT_TRUE(hasSpan(line.spans, Kind::LineComment));
    for (const auto& span : line.spans) {
        if (span.kind == Kind::LineComment) {
            EXPECT_EQ(span.start, 14);
        }
    }
}

TEST(BasicTokenScan, RemIsACommentOnlyAtAStatementBoundary)
{
    const auto yes = scan(QStringLiteral("rem hello"), false);
    EXPECT_TRUE(hasSpan(yes.spans, Kind::LineComment));
    const auto no = scan(QStringLiteral("remember = 1"), false);
    EXPECT_FALSE(hasSpan(no.spans, Kind::LineComment));
}

TEST(BasicTokenScan, BlockCommentsCarryTheirStateAcrossLines)
{
    const auto first = scan(QStringLiteral("x = 1 /' comment"), false);
    EXPECT_TRUE(first.endsInsideBlockComment);
    const auto second = scan(QStringLiteral("still comment '/ y = 2"), true);
    EXPECT_FALSE(second.endsInsideBlockComment);
    ASSERT_TRUE(hasSpan(second.spans, Kind::BlockComment));
}

TEST(BasicTokenScan, HashAtLineStartIsADirective)
{
    const auto line = scan(QStringLiteral("  #include \"fbgfx.bi\""), false);
    ASSERT_EQ(line.spans.size(), 1);
    EXPECT_EQ(line.spans.first().kind, Kind::Directive);
    EXPECT_EQ(line.spans.first().start, 2);
}

TEST(BasicDiagnostics, FbcErrorUsesZeroBasedLine)
{
    BasicDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("main.bas(12) error 42: Variable not declared, x"),
        &diagnostic));
    EXPECT_EQ(diagnostic.file, QStringLiteral("main.bas"));
    EXPECT_EQ(diagnostic.line, 11);
    EXPECT_EQ(diagnostic.severity, 1);
    EXPECT_EQ(diagnostic.message,
              QStringLiteral("Variable not declared, x"));
}

TEST(BasicDiagnostics, FbcWarningWithLevelIsAWarning)
{
    BasicDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("/tmp/main.bi(3) warning 4(1): Suspicious pointer "
                       "conversion"),
        &diagnostic));
    EXPECT_EQ(diagnostic.line, 2);
    EXPECT_EQ(diagnostic.severity, 2);
    EXPECT_EQ(diagnostic.message,
              QStringLiteral("Suspicious pointer conversion"));
}

TEST(BasicDiagnostics, GccShapeFromTheAssemblerKeepsTheColumn)
{
    BasicDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("main.bas:7:5: error: invalid character"), &diagnostic));
    EXPECT_EQ(diagnostic.line, 6);
    EXPECT_EQ(diagnostic.column, 4);
    EXPECT_EQ(diagnostic.severity, 1);
}

TEST(BasicDiagnostics, DriverErrorsHaveNoLocation)
{
    BasicDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("error 238: File not found, \"missing.bi\""),
        &diagnostic));
    EXPECT_TRUE(diagnostic.file.isEmpty());
    EXPECT_EQ(diagnostic.line, 0);
    EXPECT_EQ(diagnostic.severity, 1);
}

TEST(BasicDiagnostics, OrdinaryBuildOutputIsNotADiagnostic)
{
    BasicDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    EXPECT_FALSE(parser.parseLine(QStringLiteral("compiling main.bas"),
                                  &diagnostic));
}

TEST(BasicProject, BasFileIsTheProjectAndNamesTheOutput)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("main.bas")),
              QStringLiteral("#lang \"qb\"\nprint \"hi\"\n"));
    writeFile(dir.filePath(QStringLiteral("extra.bas")),
              QStringLiteral("print \"extra\"\n"));
    writeFile(dir.filePath(QStringLiteral("util.bi")),
              QStringLiteral("declare sub foo()\n"));

    BasicProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("main.bas")), &error))
        << error.toStdString();
    EXPECT_EQ(project.name, QStringLiteral("main"));
    EXPECT_EQ(project.dialect, QStringLiteral("qb"));
    EXPECT_EQ(project.sourceCount, 3);
    EXPECT_TRUE(project.executable);
    EXPECT_TRUE(project.outputFile.startsWith(dir.path()));
    EXPECT_TRUE(project.outputFile.contains(QStringLiteral("main")));
}

TEST(BasicProject, CanOpenAcceptsProgramFilesOnly)
{
    EXPECT_TRUE(BasicProject::canOpen(QStringLiteral("main.bas")));
    EXPECT_TRUE(BasicProject::canOpen(QStringLiteral("main.fbas")));
    EXPECT_FALSE(BasicProject::canOpen(QStringLiteral("main.bi")));
    EXPECT_FALSE(BasicProject::canOpen(QStringLiteral("main.pas")));
}

TEST(BasicProject, BuildArgumentsFollowTheConfigurationAndDialect)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("main.bas")),
              QStringLiteral("print \"hi\"\n"));
    BasicProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("main.bas")), &error))
        << error.toStdString();

    LanguageToolSettings settings;
    settings.standard = QStringLiteral("qb");
    settings.target = QStringLiteral("linux-x86_64");
    settings.buildArgs = {QStringLiteral("-z")};
    const QStringList release = project.buildArguments(settings, QStringLiteral("Release"));
    EXPECT_TRUE(release.contains(QStringLiteral("-lang")));
    EXPECT_TRUE(release.contains(QStringLiteral("qb")));
    EXPECT_TRUE(release.contains(QStringLiteral("-O")));
    EXPECT_TRUE(release.contains(QStringLiteral("2")));
    EXPECT_TRUE(release.contains(QStringLiteral("-target")));
    EXPECT_TRUE(release.contains(QStringLiteral("linux-x86_64")));
    EXPECT_TRUE(release.contains(QStringLiteral("-z")));
    EXPECT_TRUE(release.contains(QStringLiteral("-x")));
    EXPECT_TRUE(release.contains(project.outputFile));
    EXPECT_TRUE(release.contains(QStringLiteral("main.bas")));

    const QStringList debug = project.buildArguments(settings, QStringLiteral("Debug"));
    EXPECT_TRUE(debug.contains(QStringLiteral("-g")));
    EXPECT_TRUE(debug.contains(QStringLiteral("-exx")));
}

TEST(BasicFormatter, FileCommandFormatsInPlace)
{
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/freebasic/bin/fbformat");
    BasicFormatter formatter;
    const auto command =
        formatter.commandForFile(QStringLiteral("/tmp/main.bas"), options);
    EXPECT_EQ(command.program, options.toolPath);
    EXPECT_EQ(command.arguments,
              QStringList({QStringLiteral("-i"),
                           QStringLiteral("/tmp/main.bas")}));
}

TEST(BasicFormatter, BufferCommandReadsStdinAndUsesTheFileForConfig)
{
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/freebasic/bin/fbformat");
    BasicFormatter formatter;
    const auto command =
        formatter.commandForBuffer(QStringLiteral("/tmp/main.bas"), options);
    EXPECT_EQ(command.program, options.toolPath);
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("--stdin-filepath")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("/tmp/main.bas")));
    EXPECT_EQ(command.arguments.last(), QStringLiteral("-"));
}

TEST(BasicFormatter, ClaimsTheBasicExtensions)
{
    BasicFormatter formatter;
    EXPECT_EQ(formatter.languageId(), QStringLiteral("basic"));
    const QStringList patterns = formatter.filePatterns();
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.bas")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.bi")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.fbas")));
}
