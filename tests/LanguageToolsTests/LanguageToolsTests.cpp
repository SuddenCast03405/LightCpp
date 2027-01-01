// LanguageToolsTests — the formatter command lines and the build-tool
// diagnostic grammars the language plugins contribute (plugins/ide/Support).
//
// No formatter binary and no compiler is needed: the tests either pin an
// executable through the settings override or assert the arguments the host
// would run. The grammars are fed lines captured from the real tools, which is
// what the IDE does with every build-log line.

#include <gtest/gtest.h>

#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "ToolDiagnostics.hpp"
#include "ToolFormatter.hpp"

using LightCpp::Plugin::FormatCommand;
using LightCpp::Plugin::FormatOptions;
using LightCpp::Plugin::PluginDiagnostic;
using LightCpp::Plugins::Support::basicsDiagnosticGrammars;
using LightCpp::Plugins::Support::basicsFormatterSpecs;
using LightCpp::Plugins::Support::goDiagnosticGrammars;
using LightCpp::Plugins::Support::goFormatterSpecs;
using LightCpp::Plugins::Support::javaDiagnosticGrammars;
using LightCpp::Plugins::Support::pythonDiagnosticGrammars;
using LightCpp::Plugins::Support::pythonFormatterSpecs;
using LightCpp::Plugins::Support::rustDiagnosticGrammars;
using LightCpp::Plugins::Support::rustFormatterSpecs;
using LightCpp::Plugins::Support::ToolDiagnosticsParser;
using LightCpp::Plugins::Support::ToolFormatter;
using LightCpp::Plugins::Support::typescriptDiagnosticGrammars;
using LightCpp::Plugins::Support::zigDiagnosticGrammars;
using LightCpp::Plugins::Support::zigFormatterSpecs;

namespace {

QString executableName(const QString& base)
{
#ifdef Q_OS_WIN
    return base + QStringLiteral(".exe");
#else
    return base;
#endif
}

/// A file that exists and is executable, for isAvailable().
QString makeExecutable(const QTemporaryDir& dir, const QString& base)
{
    const QString path = dir.filePath(executableName(base));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    file.write("#!/bin/sh\n");
    file.close();
    QFile::setPermissions(path, QFile::permissions(path)
                                    | QFileDevice::ReadOwner
                                    | QFileDevice::WriteOwner
                                    | QFileDevice::ExeOwner
                                    | QFileDevice::ReadGroup
                                    | QFileDevice::ExeGroup
                                    | QFileDevice::ReadOther
                                    | QFileDevice::ExeOther);
    return path;
}

PluginDiagnostic parse(const ToolDiagnosticsParser& parser,
                       const QString& line)
{
    PluginDiagnostic diagnostic;
    EXPECT_TRUE(parser.parseLine(line, &diagnostic)) << line.toStdString();
    return diagnostic;
}

/// LSP severity codes: 1 = Error, 2 = Warning, 3 = Information.
constexpr int kError = 1;
constexpr int kWarning = 2;

}  // namespace

// ---------------------------------------------------------------------------
// Formatter command lines
// ---------------------------------------------------------------------------

TEST(FormatterTools, GoBufferRunFeedsStdinWithNoArguments)
{
    // gofmt with no arguments filters stdin to stdout, which is exactly the
    // buffer contract the host uses.
    ToolFormatter formatter(QStringLiteral("go"), goFormatterSpecs());
    const FormatCommand buffer = formatter.commandForBuffer(
        QStringLiteral("/p/main.go"), FormatOptions{});
    EXPECT_TRUE(buffer.arguments.isEmpty());
    EXPECT_EQ(formatter.commandForFile(QStringLiteral("/p/main.go"),
                                       FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("-w"),
                           QStringLiteral("/p/main.go")}));
}

TEST(FormatterTools, RustfmtKeepsTheBufferOutOfTheSourceFile)
{
    ToolFormatter formatter(QStringLiteral("rust"), rustFormatterSpecs());
    EXPECT_EQ(
        formatter.commandForBuffer(QStringLiteral("/p/main.rs"), FormatOptions{})
            .arguments,
        (QStringList{QStringLiteral("--emit"), QStringLiteral("stdout"),
                     QStringLiteral("--edition"), QStringLiteral("2021")}));
    EXPECT_EQ(
        formatter.commandForFile(QStringLiteral("/p/main.rs"), FormatOptions{})
            .arguments,
        (QStringList{QStringLiteral("--edition"), QStringLiteral("2021"),
                     QStringLiteral("/p/main.rs")}));
}

TEST(FormatterTools, PrettierIsGivenTheBufferPath)
{
    ToolFormatter formatter(QStringLiteral("json"),
                            basicsFormatterSpecs(QStringLiteral("json")));
    EXPECT_EQ(formatter
                  .commandForBuffer(QStringLiteral("/p/data.json"),
                                    FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("--stdin-filepath"),
                           QStringLiteral("/p/data.json")}));
    EXPECT_EQ(formatter
                  .commandForFile(QStringLiteral("/p/data.json"), FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("--write"),
                           QStringLiteral("/p/data.json")}));
}

TEST(FormatterTools, AnUnsavedBufferGetsALanguageFileName)
{
    // prettier picks its parser from the file name; an empty path would make
    // it fail instead of formatting the buffer.
    ToolFormatter formatter(QStringLiteral("typescript"),
                            basicsFormatterSpecs(QStringLiteral("typescript")));
    EXPECT_EQ(formatter.commandForBuffer(QString(), FormatOptions{}).arguments,
              (QStringList{QStringLiteral("--stdin-filepath"),
                           QStringLiteral("untitled.ts")}));
}

TEST(FormatterTools, ThePinnedPythonFormatterSelectsItsOwnArguments)
{
    ToolFormatter black(QStringLiteral("python"), pythonFormatterSpecs(), [] {
        return QStringLiteral("/opt/black");
    });
    EXPECT_EQ(black.commandForBuffer(QStringLiteral("/p/a.py"), FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("-")}));

    ToolFormatter ruff(QStringLiteral("python"), pythonFormatterSpecs(), [] {
        return QStringLiteral("/usr/bin/ruff");
    });
    EXPECT_EQ(ruff.commandForBuffer(QStringLiteral("/p/a.py"), FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("format"), QStringLiteral("-")}));
}

TEST(FormatterTools, TheExplicitToolPathBeatsTheSettingsValue)
{
    ToolFormatter formatter(QStringLiteral("python"), pythonFormatterSpecs(),
                            [] { return QStringLiteral("/opt/ruff"); });
    FormatOptions options;
    options.toolPath = QStringLiteral("/opt/black");
    const FormatCommand buffer =
        formatter.commandForBuffer(QStringLiteral("/p/a.py"), options);
    EXPECT_EQ(buffer.program, QStringLiteral("/opt/black"));
    EXPECT_EQ(buffer.arguments, (QStringList{QStringLiteral("-")}));
}

TEST(FormatterTools, ZigRunsTheFmtSubcommand)
{
    ToolFormatter formatter(QStringLiteral("zig"), zigFormatterSpecs());
    EXPECT_EQ(formatter
                  .commandForBuffer(QStringLiteral("/p/main.zig"),
                                    FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("fmt"),
                           QStringLiteral("--stdin")}));
    EXPECT_EQ(formatter
                  .commandForFile(QStringLiteral("/p/main.zig"), FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("fmt"),
                           QStringLiteral("/p/main.zig")}));
}

TEST(FormatterTools, JavaFormatsStdinAndRewritesInPlace)
{
    ToolFormatter formatter(QStringLiteral("java"),
                            basicsFormatterSpecs(QStringLiteral("java")));
    EXPECT_EQ(formatter
                  .commandForBuffer(QStringLiteral("/p/Main.java"),
                                    FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("-")}));
    EXPECT_EQ(formatter
                  .commandForFile(QStringLiteral("/p/Main.java"), FormatOptions{})
                  .arguments,
              (QStringList{QStringLiteral("-i"),
                           QStringLiteral("/p/Main.java")}));
}

TEST(FormatterTools, IniDeclaresNoFormatter)
{
    // No external tool formats the INI family, so the plugin must not claim a
    // formatter the user could not install.
    ToolFormatter formatter(QStringLiteral("ini"),
                            basicsFormatterSpecs(QStringLiteral("ini")));
    EXPECT_TRUE(formatter.filePatterns().isEmpty());
    EXPECT_FALSE(formatter.isAvailable(FormatOptions{}));
    EXPECT_TRUE(
        formatter.commandForBuffer(QStringLiteral("/p/a.ini"), FormatOptions{})
            .program.isEmpty());
}

TEST(FormatterTools, AvailabilityFollowsTheConfiguredExecutable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString tool = makeExecutable(dir, QStringLiteral("gofmt"));
    ASSERT_FALSE(tool.isEmpty());
    ASSERT_TRUE(QFileInfo(tool).exists());

    ToolFormatter installed(QStringLiteral("go"), goFormatterSpecs(),
                            [tool] { return tool; });
    EXPECT_TRUE(installed.isAvailable(FormatOptions{}));

    ToolFormatter missing(QStringLiteral("go"), goFormatterSpecs(), [] {
        return QStringLiteral("/nonexistent/tools/gofmt");
    });
    EXPECT_FALSE(missing.isAvailable(FormatOptions{}));
}

// ---------------------------------------------------------------------------
// Diagnostic grammars
// ---------------------------------------------------------------------------

TEST(ToolDiagnostics, GoBuildAndVetShareTheLocationShape)
{
    ToolDiagnosticsParser parser(QStringLiteral("go"), goDiagnosticGrammars());

    const PluginDiagnostic build =
        parse(parser, QStringLiteral("./main.go:12:5: undefined: foo"));
    EXPECT_EQ(build.file, QStringLiteral("./main.go"));
    EXPECT_EQ(build.line, 11);
    EXPECT_EQ(build.column, 4);
    EXPECT_EQ(build.severity, kError);
    EXPECT_EQ(build.message, QStringLiteral("undefined: foo"));

    // go vet findings are warnings, and carry the tool's prefix.
    const PluginDiagnostic vet = parse(
        parser,
        QStringLiteral(
            "vet: ./main.go:9:2: printf: non-constant format string in call"));
    EXPECT_EQ(vet.file, QStringLiteral("./main.go"));
    EXPECT_EQ(vet.line, 8);
    EXPECT_EQ(vet.severity, kWarning);
}

TEST(ToolDiagnostics, GoIgnoresUnrelatedLogLines)
{
    ToolDiagnosticsParser parser(QStringLiteral("go"), goDiagnosticGrammars());
    PluginDiagnostic diagnostic;
    EXPECT_FALSE(parser.parseLine(
        QStringLiteral("make[1]: Entering directory '/src'"), &diagnostic));
    EXPECT_FALSE(
        parser.parseLine(QStringLiteral("# example.com/mod"), &diagnostic));
}

TEST(ToolDiagnostics, RustShortFormIsOneLine)
{
    ToolDiagnosticsParser parser(QStringLiteral("rust"),
                                 rustDiagnosticGrammars());
    const PluginDiagnostic diagnostic = parse(
        parser, QStringLiteral("src/main.rs:3:9: error[E0308]: mismatched types"));
    EXPECT_EQ(diagnostic.file, QStringLiteral("src/main.rs"));
    EXPECT_EQ(diagnostic.line, 2);
    EXPECT_EQ(diagnostic.column, 8);
    EXPECT_EQ(diagnostic.severity, kError);
    EXPECT_EQ(diagnostic.message, QStringLiteral("mismatched types"));
}

TEST(ToolDiagnostics, RustBlockFormCompletesOnTheLocationLine)
{
    // Plain `cargo build` splits one diagnostic over two lines: the header
    // names severity and message, the arrow line names the location. The
    // header alone is not a diagnostic, otherwise every error shows twice.
    ToolDiagnosticsParser parser(QStringLiteral("rust"),
                                 rustDiagnosticGrammars());
    PluginDiagnostic diagnostic;
    EXPECT_FALSE(parser.parseLine(
        QStringLiteral("error[E0308]: mismatched types"), &diagnostic));
    EXPECT_TRUE(
        parser.parseLine(QStringLiteral("  --> src/main.rs:3:9"), &diagnostic));
    EXPECT_EQ(diagnostic.file, QStringLiteral("src/main.rs"));
    EXPECT_EQ(diagnostic.line, 2);
    EXPECT_EQ(diagnostic.column, 8);
    EXPECT_EQ(diagnostic.severity, kError);
    EXPECT_EQ(diagnostic.message, QStringLiteral("mismatched types"));
}

TEST(ToolDiagnostics, PythonCoversPyrightRuffAndMypy)
{
    ToolDiagnosticsParser parser(QStringLiteral("python"),
                                 pythonDiagnosticGrammars());

    const PluginDiagnostic pyright = parse(
        parser,
        QStringLiteral("src/app.py:4:1 - error: \"os\" is not defined"));
    EXPECT_EQ(pyright.file, QStringLiteral("src/app.py"));
    EXPECT_EQ(pyright.line, 3);
    EXPECT_EQ(pyright.severity, kError);

    // The rule code decides severity: W-codes are warnings, the rest errors.
    const PluginDiagnostic ruffError =
        parse(parser, QStringLiteral("src/app.py:1:1: E501 Line too long"));
    EXPECT_EQ(ruffError.severity, kError);
    const PluginDiagnostic ruffWarning = parse(
        parser, QStringLiteral("src/app.py:2:18: W291 Trailing whitespace"));
    EXPECT_EQ(ruffWarning.severity, kWarning);

    const PluginDiagnostic mypy =
        parse(parser, QStringLiteral("src/app.py:7: error: Incompatible types"));
    EXPECT_EQ(mypy.line, 6);
    EXPECT_EQ(mypy.column, 0);
    EXPECT_EQ(mypy.severity, kError);
}

TEST(ToolDiagnostics, ZigReportsASeverityWord)
{
    ToolDiagnosticsParser parser(QStringLiteral("zig"),
                                 zigDiagnosticGrammars());
    const PluginDiagnostic diagnostic = parse(
        parser,
        QStringLiteral("src/main.zig:3:5: error: expected ';' after statement"));
    EXPECT_EQ(diagnostic.file, QStringLiteral("src/main.zig"));
    EXPECT_EQ(diagnostic.line, 2);
    EXPECT_EQ(diagnostic.column, 4);
    EXPECT_EQ(diagnostic.severity, kError);
}

TEST(ToolDiagnostics, JavaCoversJavacAndMaven)
{
    ToolDiagnosticsParser parser(QStringLiteral("java"),
                                 javaDiagnosticGrammars());

    const PluginDiagnostic javac =
        parse(parser, QStringLiteral("src/Main.java:3: error: ';' expected"));
    EXPECT_EQ(javac.file, QStringLiteral("src/Main.java"));
    EXPECT_EQ(javac.line, 2);
    EXPECT_EQ(javac.column, 0);

    const PluginDiagnostic maven = parse(
        parser,
        QStringLiteral("[ERROR] /src/Main.java:[12,5] cannot find symbol"));
    EXPECT_EQ(maven.file, QStringLiteral("/src/Main.java"));
    EXPECT_EQ(maven.line, 11);
    EXPECT_EQ(maven.column, 4);
    EXPECT_EQ(maven.severity, kError);
}

TEST(ToolDiagnostics, TypeScriptCoversTscAndEslint)
{
    ToolDiagnosticsParser parser(QStringLiteral("typescript"),
                                 typescriptDiagnosticGrammars());

    const PluginDiagnostic tsc = parse(
        parser,
        QStringLiteral(
            "src/app.ts(3,5): error TS2322: Type 'string' is not assignable"));
    EXPECT_EQ(tsc.file, QStringLiteral("src/app.ts"));
    EXPECT_EQ(tsc.line, 2);
    EXPECT_EQ(tsc.column, 4);
    EXPECT_EQ(tsc.message, QStringLiteral("Type 'string' is not assignable"));

    const PluginDiagnostic eslint = parse(
        parser,
        QStringLiteral(
            "/p/app.ts: line 4, col 7, Warning - 'x' is assigned but never used"));
    EXPECT_EQ(eslint.line, 3);
    EXPECT_EQ(eslint.column, 6);
    EXPECT_EQ(eslint.severity, kWarning);
}

TEST(ToolDiagnostics, LanguagesWithoutGrammarsRejectEverything)
{
    // JSON, YAML, CSS, HTML and INI take their problems from the language
    // server; their parser must stay silent rather than guess.
    ToolDiagnosticsParser parser(
        QStringLiteral("yaml"),
        basicsDiagnosticGrammars(QStringLiteral("yaml")));
    PluginDiagnostic diagnostic;
    EXPECT_FALSE(parser.parseLine(
        QStringLiteral("src/app.yaml:3:5: error: bad indentation"),
        &diagnostic));
}
