#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include "PascalDiagnosticsParser.hpp"
#include "PascalFormatter.hpp"
#include "PascalProject.hpp"
#include "PascalTokenScan.hpp"
#include "PluginSupport.hpp"

using LightCpp::Plugin::FormatOptions;
using LightCpp::Plugin::Pascal::PascalDiagnosticsParser;
using LightCpp::Plugin::Pascal::PascalFormatter;
using LightCpp::Plugin::Pascal::PascalProject;
using LightCpp::Plugin::Pascal::TokenScan::Kind;
using LightCpp::Plugin::Pascal::TokenScan::scan;
using LightCpp::Plugin::PluginDiagnostic;
using LightCpp::Plugins::Support::LanguageToolSettings;

namespace {

void writeFile(const QString& path, const QString& text)
{
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QTextStream(&file) << text;
}

bool hasSpan(const QList<LightCpp::Plugin::Pascal::TokenScan::Span>& spans,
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

TEST(PascalTokenScan, SlashesInsideAStringAreNotAComment)
{
    const auto line = scan(QStringLiteral("writeln('a // b'); // note"), 0);
    ASSERT_TRUE(hasSpan(line.spans, Kind::Literal));
    ASSERT_TRUE(hasSpan(line.spans, Kind::LineComment));
    for (const auto& span : line.spans) {
        if (span.kind == Kind::LineComment) {
            EXPECT_EQ(span.start, 19);
        }
    }
}

TEST(PascalTokenScan, DoubledApostropheStaysInsideTheLiteral)
{
    const auto line = scan(QStringLiteral("s := 'it''s fine';"), 0);
    ASSERT_EQ(line.spans.size(), 1);
    EXPECT_EQ(line.spans.first().kind, Kind::Literal);
    EXPECT_EQ(line.spans.first().start, 5);
    EXPECT_EQ(line.spans.first().length, 12);
}

TEST(PascalTokenScan, BothBlockCommentSpellingsCarryState)
{
    const auto brace = scan(QStringLiteral("x := 1; { comment"), 0);
    EXPECT_EQ(brace.endState, 1);
    const auto braceEnd = scan(QStringLiteral("still } y := 2;"), 1);
    EXPECT_EQ(braceEnd.endState, 0);
    EXPECT_TRUE(hasSpan(braceEnd.spans, Kind::BlockComment));

    const auto paren = scan(QStringLiteral("(* comment"), 0);
    EXPECT_EQ(paren.endState, 2);
    const auto parenEnd = scan(QStringLiteral("still *) z := 3;"), 2);
    EXPECT_EQ(parenEnd.endState, 0);
    EXPECT_TRUE(hasSpan(parenEnd.spans, Kind::BlockComment));
}

TEST(PascalTokenScan, CompilerDirectiveIsNotAPlainComment)
{
    const auto line = scan(QStringLiteral("{$mode objfpc}{$H+}"), 0);
    ASSERT_EQ(line.spans.size(), 2);
    EXPECT_EQ(line.spans.at(0).kind, Kind::Directive);
    EXPECT_EQ(line.spans.at(1).kind, Kind::Directive);
}

TEST(PascalDiagnostics, LocatedErrorKeepsLineAndColumn)
{
    PascalDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("unit.pas(12,5) Error: Identifier not found \"x\""),
        &diagnostic));
    EXPECT_EQ(diagnostic.file, QStringLiteral("unit.pas"));
    EXPECT_EQ(diagnostic.line, 11);
    EXPECT_EQ(diagnostic.column, 4);
    EXPECT_EQ(diagnostic.severity, 1);
    EXPECT_EQ(diagnostic.message,
              QStringLiteral("Identifier not found \"x\""));
}

TEST(PascalDiagnostics, WarningNoteAndHintSeverities)
{
    PascalDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("main.pas(2) Warning: Variable \"x\" not used"),
        &diagnostic));
    EXPECT_EQ(diagnostic.severity, 2);
    EXPECT_EQ(diagnostic.line, 1);

    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("main.pas(2,1) Note: Local variable \"x\" not used"),
        &diagnostic));
    EXPECT_EQ(diagnostic.severity, 3);

    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("main.pas(2,1) Hint: Local variable \"x\" not used"),
        &diagnostic));
    EXPECT_EQ(diagnostic.severity, 3);
}

TEST(PascalDiagnostics, FatalDriverMessageHasNoLocation)
{
    PascalDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    ASSERT_TRUE(parser.parseLine(
        QStringLiteral("Fatal: Compilation aborted"), &diagnostic));
    EXPECT_TRUE(diagnostic.file.isEmpty());
    EXPECT_EQ(diagnostic.line, 0);
    EXPECT_EQ(diagnostic.severity, 1);
    EXPECT_EQ(diagnostic.message, QStringLiteral("Compilation aborted"));
}

TEST(PascalDiagnostics, BuildProgressIsNotADiagnostic)
{
    PascalDiagnosticsParser parser;
    PluginDiagnostic diagnostic;
    EXPECT_FALSE(parser.parseLine(QStringLiteral("Compiling main.lpr"),
                                  &diagnostic));
    EXPECT_FALSE(parser.parseLine(QStringLiteral("Linking main"), &diagnostic));
}

TEST(PascalProject, LprProgramProducesAnExecutable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("main.lpr")),
              QStringLiteral("program demo;\nbegin\nend.\n"));

    PascalProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("main.lpr")), &error))
        << error.toStdString();
    EXPECT_EQ(project.name, QStringLiteral("demo"));
    EXPECT_EQ(project.unitKind, QStringLiteral("program"));
    EXPECT_TRUE(project.executable);
    EXPECT_TRUE(project.outputFile.contains(QStringLiteral("demo")));
    EXPECT_FALSE(project.lazarusProject);
}

TEST(PascalProject, UnitIsNotRunnable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("unit1.pas")),
              QStringLiteral("unit Unit1;\ninterface\nimplementation\nend.\n"));

    PascalProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("unit1.pas")), &error))
        << error.toStdString();
    EXPECT_EQ(project.unitKind, QStringLiteral("unit"));
    EXPECT_FALSE(project.executable);
    EXPECT_TRUE(project.outputFile.isEmpty());
}

TEST(PascalProject, CanOpenRejectsAUnitBesideADescriptor)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("unit1.pas")),
              QStringLiteral("unit Unit1;\ninterface\nimplementation\nend.\n"));
    EXPECT_TRUE(PascalProject::canOpen(dir.filePath(QStringLiteral("unit1.pas"))));
    writeFile(dir.filePath(QStringLiteral("project1.lpi")),
              QStringLiteral("<CONFIG/>"));
    EXPECT_FALSE(PascalProject::canOpen(dir.filePath(QStringLiteral("unit1.pas"))));
    EXPECT_TRUE(PascalProject::canOpen(dir.filePath(QStringLiteral("project1.lpi"))));
}

TEST(PascalProject, LpiFindsTheMainSourceAndTarget)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(QDir(dir.path()).mkpath(QStringLiteral("bin")));
    writeFile(dir.filePath(QStringLiteral("demo.lpr")),
              QStringLiteral("program demo;\nbegin\nend.\n"));
    writeFile(dir.filePath(QStringLiteral("demo.lpi")),
              QStringLiteral(
                  "<CONFIG>\n"
                  "  <General><Title Value=\"Demo App\"/></General>\n"
                  "  <Target>\n"
                  "    <Filename Value=\"bin/demo\"/>\n"
                  "  </Target>\n"
                  "  <Units><Unit><Filename Value=\"demo.lpr\"/></Unit></Units>\n"
                  "</CONFIG>\n"));

    PascalProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("demo.lpi")), &error))
        << error.toStdString();
    EXPECT_TRUE(project.lazarusProject);
    EXPECT_EQ(project.name, QStringLiteral("demo"));
    EXPECT_EQ(project.entryFile, QDir(dir.path()).filePath(QStringLiteral("demo.lpr")));
    EXPECT_EQ(project.outputFile,
              QDir::cleanPath(QDir(dir.path()).filePath(
                  QStringLiteral("bin/demo")
                  + LightCpp::Plugins::Support::hostExecutableSuffix())));
    EXPECT_TRUE(project.executable);
}

TEST(PascalProject, FpcArgumentsUseTheSelectedModeAndTarget)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("demo.lpr")),
              QStringLiteral("program demo;\nbegin\nend.\n"));
    PascalProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("demo.lpr")), &error))
        << error.toStdString();

    LanguageToolSettings settings;
    settings.standard = QStringLiteral("delphi");
    settings.target = QStringLiteral("linux/x86_64");
    settings.buildArgs = {QStringLiteral("-dTEST")};
    const QStringList args = project.fpcArguments(settings, QStringLiteral("Release"));
    EXPECT_TRUE(args.contains(QStringLiteral("-Mdelphi")));
    EXPECT_TRUE(args.contains(QStringLiteral("-O2")));
    EXPECT_TRUE(args.contains(QStringLiteral("-Tlinux")));
    EXPECT_TRUE(args.contains(QStringLiteral("-Px86_64")));
    EXPECT_TRUE(args.contains(QStringLiteral("-dTEST")));
    EXPECT_TRUE(args.contains(QStringLiteral("-o") + project.outputFile));
    EXPECT_TRUE(args.contains(QStringLiteral("demo.lpr")));

    const QStringList debug = project.fpcArguments(settings, QStringLiteral("Debug"));
    EXPECT_TRUE(debug.contains(QStringLiteral("-g")));
    EXPECT_FALSE(debug.contains(QStringLiteral("-O2")));
}

TEST(PascalProject, DprDefaultsToDelphiMode)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("demo.dpr")),
              QStringLiteral("program demo;\nbegin\nend.\n"));
    PascalProject project;
    QString error;
    ASSERT_TRUE(project.open(dir.filePath(QStringLiteral("demo.dpr")), &error))
        << error.toStdString();
    LanguageToolSettings settings;
    const QStringList args = project.fpcArguments(settings, QStringLiteral("Debug"));
    EXPECT_TRUE(args.contains(QStringLiteral("-Mdelphi")));
}

TEST(PascalFormatter, PasfmtFormatsTheFileInPlace)
{
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/pasfmt");
    PascalFormatter formatter;
    const auto command =
        formatter.commandForFile(QStringLiteral("/tmp/main.pas"), options);
    EXPECT_EQ(command.program, options.toolPath);
    EXPECT_EQ(command.arguments,
              QStringList({QStringLiteral("/tmp/main.pas")}));
}

TEST(PascalFormatter, JcfUsesTheInPlaceCommandLine)
{
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/jcf");
    PascalFormatter formatter;
    const auto command =
        formatter.commandForFile(QStringLiteral("/tmp/main.pas"), options);
    EXPECT_EQ(command.program, options.toolPath);
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-inplace")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-clarify")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("-y")));
    EXPECT_EQ(command.arguments.first(), QStringLiteral("/tmp/main.pas"));
}

TEST(PascalFormatter, BufferUsesPtopStdinOnPosix)
{
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/ptop");
    PascalFormatter formatter;
    const auto command =
        formatter.commandForBuffer(QStringLiteral("/tmp/main.pas"), options);
#ifdef Q_OS_WIN
    EXPECT_TRUE(command.program.isEmpty());
#else
    EXPECT_EQ(command.program, options.toolPath);
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("/dev/stdin")));
    EXPECT_TRUE(command.arguments.contains(QStringLiteral("/dev/stdout")));
#endif
}

TEST(PascalFormatter, ClaimsThePascalExtensions)
{
    PascalFormatter formatter;
    EXPECT_EQ(formatter.languageId(), QStringLiteral("pascal"));
    const QStringList patterns = formatter.filePatterns();
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.pas")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.lpr")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.dpr")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.dpk")));
}
