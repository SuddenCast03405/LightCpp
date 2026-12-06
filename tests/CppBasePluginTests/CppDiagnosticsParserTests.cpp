// CppDiagnosticsParserTests — the C/C++ build-log grammar feeding the
// "Problems (Compiler)" list: GNU/Clang and MSVC diagnostic lines, plus the
// driver-level errors that have no source location.
//
// Moved here from LightCppProjectTests together with the parser: the grammar
// now belongs to `cpp-base`, so it is tested where it lives. The assertions
// are unchanged — they are the ones that kept the grammar honest — only the
// entry point differs: a DiagnosticsParser answering a QString line instead
// of a free function over std::string.

#include "CppDiagnosticsParser.hpp"

#include <gtest/gtest.h>

#include <QString>

#include <optional>
#include <string>

namespace {

using LightCpp::Plugin::CppBase::CppDiagnosticsParser;
using LightCpp::Plugin::PluginDiagnostic;

/// Run `line` through the parser the way the host does. An empty optional
/// means "not a diagnostic"; otherwise the filled struct is what Problems
/// would receive.
std::optional<PluginDiagnostic> parseCompilerDiagnostic(const QString& line)
{
    const CppDiagnosticsParser parser;
    PluginDiagnostic out;
    if (!parser.parseLine(line, &out)) {
        return std::nullopt;
    }
    return out;
}

/// Several cases are easier to write with explicit UTF-8 escape sequences
/// (the localized MSVC words). In those the literal is UTF-8 bytes and the
/// conversion is part of the case, so it is spelled out at the call site —
/// this helper only exists to keep that readable.
std::optional<PluginDiagnostic> parseUtf8CompilerDiagnostic(const std::string& line)
{
    return parseCompilerDiagnostic(QString::fromStdString(line));
}

TEST(CppDiagnosticsParser, GnuErrorWithColumn)
{
    const auto d = parseCompilerDiagnostic("E:/msys64/tmp/lightcpp-compile/Untitled-1.cpp:12:34: error: "
        "'x' was not declared in this scope");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "E:/msys64/tmp/lightcpp-compile/Untitled-1.cpp");
    EXPECT_EQ(d->line, 11);      // stored 0-based
    EXPECT_EQ(d->column, 33);
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(), "'x' was not declared in this scope");
}

TEST(CppDiagnosticsParser, GnuErrorWithoutColumn)
{
    const auto d = parseCompilerDiagnostic("main.cpp:3: error: expected ';' before 'return'");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "main.cpp");
    EXPECT_EQ(d->line, 2);
    EXPECT_EQ(d->column, 0);
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(), "expected ';' before 'return'");
}

TEST(CppDiagnosticsParser, GnuFatalError)
{
    const auto d = parseCompilerDiagnostic("foo.h:1:10: fatal error: no_such.h: No such file or directory");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "foo.h");
    EXPECT_EQ(d->line, 0);
    EXPECT_EQ(d->column, 9);
    EXPECT_EQ(d->severity, 1);
}

TEST(CppDiagnosticsParser, GnuWarning)
{
    const auto d = parseCompilerDiagnostic("E:/src/a.cpp:8:5: warning: unused variable 'y' [-Wunused-variable]");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "E:/src/a.cpp");
    EXPECT_EQ(d->line, 7);
    EXPECT_EQ(d->column, 4);
    EXPECT_EQ(d->severity, 2);
    EXPECT_EQ(d->message.toStdString(), "unused variable 'y' [-Wunused-variable]");
}

TEST(CppDiagnosticsParser, GnuRelativePathWithDirectories)
{
    const auto d = parseCompilerDiagnostic("src/sub/dir/file.cpp:100:1: error: something broke");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "src/sub/dir/file.cpp");
    EXPECT_EQ(d->line, 99);
    EXPECT_EQ(d->column, 0);
}

TEST(CppDiagnosticsParser, MsvcErrorWithCode)
{
    const auto d = parseCompilerDiagnostic("E:/proj/main.cpp(5,3): error C2065: 'x': undeclared identifier");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "E:/proj/main.cpp");
    EXPECT_EQ(d->line, 4);
    EXPECT_EQ(d->column, 2);
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(), "'x': undeclared identifier");
}

TEST(CppDiagnosticsParser, MsvcErrorWithoutColumnAndCode)
{
    const auto d = parseCompilerDiagnostic("main.cpp(12): error: syntax error");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "main.cpp");
    EXPECT_EQ(d->line, 11);
    EXPECT_EQ(d->column, 0);
    EXPECT_EQ(d->severity, 1);
}

TEST(CppDiagnosticsParser, MsvcWarningWithCode)
{
    const auto d = parseCompilerDiagnostic("E:/proj/main.cpp(7): warning C4101: 'y': unreferenced local variable");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "E:/proj/main.cpp");
    EXPECT_EQ(d->line, 6);
    EXPECT_EQ(d->severity, 2);
}

TEST(CppDiagnosticsParser, MsvcFatalErrorInclude)
{
    const auto d = parseCompilerDiagnostic("main.cpp(3): fatal error C1083: Cannot open include file: "
        "'nope.h': No such file or directory");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->line, 2);
}

TEST(CppDiagnosticsParser, DriverErrorClang)
{
    // The bug that motivated this module: clang rejects -fexec-charset=GBK.
    const auto d = parseCompilerDiagnostic("clang++: error: invalid value 'GBK' in '-fexec-charset=GBK'");
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->file.isEmpty());
    EXPECT_EQ(d->line, 0);
    EXPECT_EQ(d->column, 0);
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(), "invalid value 'GBK' in '-fexec-charset=GBK'");
}

TEST(CppDiagnosticsParser, DriverErrorCollect2)
{
    const auto d = parseCompilerDiagnostic("collect2.exe: error: ld returned 1 exit status");
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->file.isEmpty());
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(), "ld returned 1 exit status");
}

TEST(CppDiagnosticsParser, IgnoresNonDiagnosticLines)
{
    EXPECT_FALSE(parseCompilerDiagnostic("").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("--- Compiling: clang++.exe -Wall -O0 main.cpp ---").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("In file included from main.cpp:2:").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("main.cpp:3:5: note: declared here").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("Scanning dependencies of target app").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("[ 50%] Building CXX object CMakeFiles/app.dir/main.cpp.obj").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("Build finished, 1 error").has_value());
}

TEST(CppDiagnosticsParser, GnuLinesThatAreNotReports)
{
    // "file:line:" without a severity word must not be misread.
    EXPECT_FALSE(parseCompilerDiagnostic("main.cpp:3:5: something else entirely").has_value());
    // A drive letter alone is not a path anchor.
    EXPECT_FALSE(parseCompilerDiagnostic("E:/some/directory exists").has_value());
}

}  // namespace

// --- localized MSVC output ----------------------------------------------

TEST(CppDiagnosticsParser, ChineseMsvcErrorParses)
{
    // A localized Visual Studio prints 错误/警告 instead of error/warning;
    // the bytes arrive as UTF-8 (the console decoder already normalized).
    // "错误" = E9 94 99 E8 AF AF, "警告" = E8 AD A6 E5 91 8A.
    const std::string line =
        "E:/proj/main.cpp(12,5): \xE9\x94\x99\xE8\xAF\xAF C2065: "
        "\xE6\x9C\xAA\xE5\xA3\xB0\xE6\x98\x8E";   // 未声明
    const auto d = parseUtf8CompilerDiagnostic(line);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "E:/proj/main.cpp");
    EXPECT_EQ(d->line, 11);
    EXPECT_EQ(d->column, 4);
    EXPECT_EQ(d->severity, 1);
}

TEST(CppDiagnosticsParser, ChineseMsvcWarningParses)
{
    const std::string line =
        "main.cpp(7): \xE8\xAD\xA6\xE5\x91\x8A C4101: unused";
    const auto d = parseUtf8CompilerDiagnostic(line);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->severity, 2);
    EXPECT_EQ(d->line, 6);
}

TEST(CppDiagnosticsParser, ChineseMsvcFatalErrorParses)
{
    // 致命错误 = fatal error
    const std::string line =
        "main.cpp(3): \xE8\x87\xB4\xE5\x91\xBD\xE9\x94\x99\xE8\xAF\xAF C1083: nope";
    const auto d = parseUtf8CompilerDiagnostic(line);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->severity, 1);
}

TEST(CppDiagnosticsParser, MsvcLineWithParenthesisInTheMessage)
{
    // The LAST '(' in the line is inside the message; the location
    // parenthesis is the first one whose contents parse as numbers.
    const auto d = parseCompilerDiagnostic("main.cpp(4): error C2059: syntax error: unmatched '('");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "main.cpp");
    EXPECT_EQ(d->line, 3);
    EXPECT_EQ(d->severity, 1);
}

TEST(CppDiagnosticsParser, MsvcLineWithParenthesisInPath)
{
    // Parenthesised directories ("Program Files (x86)") stay intact.
    const auto d = parseCompilerDiagnostic("E:/Tools (x86)/proj/main.cpp(9,2): error C2143: missing ';'");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "E:/Tools (x86)/proj/main.cpp");
    EXPECT_EQ(d->line, 8);
    EXPECT_EQ(d->column, 1);
}

TEST(CppDiagnosticsParser, StripsMsbuildLinePrefix)
{
    // msbuild's console logger prefixes every line with "<n>>". Left in the
    // file part, the Problems entry reads "1>main.cpp" and the double-click
    // cannot open it.
    const auto msvc = parseCompilerDiagnostic("1>main.cpp(10): error C2065: 'x': undeclared identifier");
    ASSERT_TRUE(msvc.has_value());
    EXPECT_EQ(msvc->file.toStdString(), "main.cpp");
    EXPECT_EQ(msvc->line, 9);
    EXPECT_EQ(msvc->severity, 1);

    const auto gnu = parseCompilerDiagnostic("2>src/util.cpp:12:7: warning: unused variable 'y'");
    ASSERT_TRUE(gnu.has_value());
    EXPECT_EQ(gnu->file.toStdString(), "src/util.cpp");
    EXPECT_EQ(gnu->line, 11);
    EXPECT_EQ(gnu->column, 6);
    EXPECT_EQ(gnu->severity, 2);
}

TEST(CppDiagnosticsParser, LeavesDigitColonLinesAlone)
{
    // A leading digit is only a prefix when a '>' follows; "3:x.cpp..." is a
    // line number and must not be trimmed.
    EXPECT_FALSE(parseCompilerDiagnostic("3:x.cpp: not a report").has_value());
}

TEST(CppDiagnosticsParser, DriverLineWithSpaceBeforeColon)
{
    // GNU linker output: "main.obj : error LNK2019: ...". The space before the
    // colon used to make the program name fail looksLikeDriverName, dropping
    // the line — a link failure then produced no Problems entry at all.
    const auto d = parseCompilerDiagnostic("main.obj : error LNK2019: unresolved external symbol _main");
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->file.isEmpty());
    EXPECT_EQ(d->line, 0);
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(),
              "unresolved external symbol _main");
}

TEST(CppDiagnosticsParser, MakeSummaryLineIsAnError)
{
    // "make: *** [...] Error 1" carries no "error:" word — the word is
    // capitalised and behind "***" — so nothing matched it and a build that
    // failed at the make level reached Problems as zero errors.
    const std::string line = "make: *** [Makefile.win:12: all] Error 1";
    const auto d = parseUtf8CompilerDiagnostic(line);
    ASSERT_TRUE(d.has_value());
    EXPECT_TRUE(d->file.isEmpty());
    EXPECT_EQ(d->line, 0);
    EXPECT_EQ(d->column, 0);
    EXPECT_EQ(d->severity, 1);
    EXPECT_EQ(d->message.toStdString(), line);  // the tool's name is the subject here
}

TEST(CppDiagnosticsParser, MakeSummaryUnderItsFullPathIsRecognised)
{
    // make prints itself by whatever name invoked it, full path included.
    const auto d = parseCompilerDiagnostic("E:/msys64/ucrt64/bin/mingw32-make.exe: *** [Makefile.win:5: all] Error 2");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->severity, 1);
    EXPECT_TRUE(d->file.isEmpty());
}

TEST(CppDiagnosticsParser, MakeNoRuleSummaryIsAnError)
{
    const auto d = parseCompilerDiagnostic("mingw32-make: *** No rule to make target 'main.o', needed by 'hello.exe'.  Stop.");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->severity, 1);
    EXPECT_TRUE(d->file.isEmpty());
}

TEST(CppDiagnosticsParser, NinjaStoppedIsAnError)
{
    const auto d = parseCompilerDiagnostic("ninja: build stopped: subcommand failed.");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->severity, 1);
    EXPECT_TRUE(d->file.isEmpty());
}

TEST(CppDiagnosticsParser, OtherProgramsBehindStarsAreNotDiagnostics)
{
    // The allowlist is the point: "***" alone is not a diagnostic, and a
    // wrong match here would put a bogus entry in Problems.
    EXPECT_FALSE(parseCompilerDiagnostic("myapp: *** something went wrong").has_value());
    EXPECT_FALSE(parseCompilerDiagnostic("make.bat: *** [x] Error 1").has_value());
}

TEST(CppDiagnosticsParser, ARealDiagnosticStillWinsOverTheSummaryShape)
{
    // A source line echoed by a compiler could contain "***"; the located
    // forms are tried first, so they keep their own meaning.
    const auto d = parseCompilerDiagnostic("main.cpp:3:5: error: bad *** thing");
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->file.toStdString(), "main.cpp");
    EXPECT_EQ(d->line, 2);
    EXPECT_EQ(d->column, 4);
}


