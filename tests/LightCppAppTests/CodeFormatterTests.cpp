// LightCppAppTests — the App layer's first suite.
//
// The App layer is mostly Qt widgets, which is why it had no suite; the parts
// that are not widgets but state machines over QProcess are the ones that can
// break without anything on screen saying so, and those are what belongs here.
// CodeFormatter is the first (R2-07).
//
// A note on what needs clang-format: the command-line tests run anywhere, and
// the process tests skip when no clang-format can be found rather than failing
// a machine that simply does not have one.

#include "LightCpp/App/CodeFormatter.hpp"

// The formatter's command line is clang-core's answer now, so the stub that
// stands in for it here is the real implementation rather than a hand-rolled
// copy of its flags. What this suite still owns is the process state machine:
// superseding, timeouts, and what happens with no plugin at all.
#include "ClangFormatFormatter.hpp"
#include "LanguageFormatting.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "ToolFormatter.hpp"

#include <gtest/gtest.h>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <QApplication>
#include <QCoreApplication>
#include <QEventLoop>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QStandardPaths>
#include <QtGlobal>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <cstring>
#include <memory>
#include <optional>

using LightCpp::App::CodeFormatter;
using LightCpp::Plugin::ClangCore::ClangFormatFormatter;
using LightCpp::Plugin::FormatOptions;

namespace {

constexpr int kAnswerTimeoutMs = 8000;

/// The real clang-core formatter, standing in for the plugin. Stateless, so
/// one shared instance is enough.
const ClangFormatFormatter& clangCore()
{
    static const ClangFormatFormatter formatter;
    return formatter;
}

bool haveClangFormat()
{
    return clangCore().isAvailable(FormatOptions{});
}

/// Whether this host lets a process create its pipes at all.
///
/// Not a given on this machine: started from an environment whose handle table
/// is exhausted, QProcess reports "CreateFile failed. (all pipe instances are
/// in use.)" for *every* child — the same thing that stops windeployqt and
/// once made the language server fail to start. Nothing here is a test of that,
/// so the process tests stand down in such an environment instead of reporting
/// a formatter fault that is not one.
bool canSpawnProcesses()
{
    const QString tool = ClangFormatFormatter::resolveProgram(FormatOptions{});
    if (tool.isEmpty()) {
        return false;
    }
    QProcess probe;
    probe.setProgram(tool);
    probe.setArguments({QStringLiteral("--version")});
    probe.start();
    if (!probe.waitForStarted(5000)) {
        return false;
    }
    probe.closeWriteChannel();
    probe.waitForFinished(5000);
    return true;
}

/// Why the process tests cannot run here, or nullopt when they can.
std::optional<QString> processTestBlocker()
{
    if (!haveClangFormat()) {
        return QStringLiteral("no clang-format on this machine");
    }
    if (!canSpawnProcesses()) {
        return QStringLiteral(
            "this environment cannot create process pipes (QProcess: "
            "CreateFile failed), so no child process can be run");
    }
    return std::nullopt;
}

/// Large enough that clang-format is still running when the next request
/// arrives. That is what makes the second request *supersede* the first
/// instead of queueing behind it, and the supersede path is the one that used
/// to leave the formatter unable to answer anything ever again.
QString bigBuffer()
{
    QString text;
    text.reserve(700 * 1024);
    for (int i = 0; i < 20000; ++i) {
        text += QStringLiteral("int   value_%1   =   %1;\n").arg(i);
    }
    return text;
}

/// Run the event loop until the formatter answers, or the deadline passes.
/// Returns the id that was formatted, or -1 when nothing came back in time.
/// A failure counts as an answer for the deadline's purposes and has its id
/// collected in `refused`, so the caller can tell "wrong answer" from "no
/// answer at all".
int waitForAnswer(CodeFormatter* formatter, QList<int>* refused)
{
    int formatted = -1;
    QEventLoop loop;
    const QMetaObject::Connection onFormatted = QObject::connect(
        formatter, &CodeFormatter::formatted, &loop,
        [&formatted, &loop](int id, const QString&) {
            formatted = id;
            loop.quit();
        });
    const QMetaObject::Connection onFailed = QObject::connect(
        formatter, &CodeFormatter::failed, &loop,
        [refused, &loop](int id, const QString&) {
            if (refused != nullptr) {
                refused->append(id);
            }
            loop.quit();
        });
    QTimer::singleShot(kAnswerTimeoutMs, &loop, &QEventLoop::quit);
    loop.exec();
    QObject::disconnect(onFormatted);
    QObject::disconnect(onFailed);
    return formatted;
}

}  // namespace

// ---------------------------------------------------------------------------
// The process state machine
// ---------------------------------------------------------------------------

TEST(CodeFormatterProcess, AnswersTheRequestThatSupersedesAnother)
{
    if (const std::optional<QString> blocker = processTestBlocker()) {
        GTEST_SKIP() << blocker->toStdString();
    }
    CodeFormatter formatter;
    formatter.setCommandProvider(&clangCore());
    QList<int> refused;
    QObject::connect(&formatter, &CodeFormatter::failed,
                     [&refused](int id, const QString&) { refused.append(id); });

    const QString text = bigBuffer();
    const int superseded = formatter.format(text, QStringLiteral("first.cpp"));
    const int current = formatter.format(text, QStringLiteral("second.cpp"));
    ASSERT_NE(superseded, current);

    // The current request must be answered on its own. Superseding used to
    // leave the QProcess alive but with every signal disconnected, and
    // format() only reconnects when its pointer is null — so from the second
    // request on, clang-format ran, its output went nowhere, and the only
    // thing the user ever saw was the 15 s timeout blaming clang-format.
    const int answered = waitForAnswer(&formatter, &refused);
    EXPECT_EQ(answered, current);
    EXPECT_FALSE(refused.contains(current));
    // ...and the abandoned run must not report back as if it were current.
    EXPECT_NE(answered, superseded);
}

TEST(CodeFormatterProcess, KeepsAnsweringAfterASupersede)
{
    if (const std::optional<QString> blocker = processTestBlocker()) {
        GTEST_SKIP() << blocker->toStdString();
    }
    CodeFormatter formatter;
    formatter.setCommandProvider(&clangCore());
    QList<int> refused;
    QObject::connect(&formatter, &CodeFormatter::failed,
                     [&refused](int id, const QString&) { refused.append(id); });

    const QString text = bigBuffer();
    formatter.format(text, QStringLiteral("first.cpp"));
    const int second = formatter.format(text, QStringLiteral("second.cpp"));
    EXPECT_EQ(waitForAnswer(&formatter, &refused), second);

    // A third request, after the one that superseded. This is the part that
    // stayed broken for the rest of the session: the supersede had already
    // spent the only reconnect.
    const int third = formatter.format(text, QStringLiteral("third.cpp"));
    EXPECT_EQ(waitForAnswer(&formatter, &refused), third);
    EXPECT_TRUE(refused.isEmpty());
}

TEST(CodeFormatterProcess, FormatsTextWhenNothingIsInFlight)
{
    if (const std::optional<QString> blocker = processTestBlocker()) {
        GTEST_SKIP() << blocker->toStdString();
    }
    CodeFormatter formatter;
    formatter.setCommandProvider(&clangCore());
    QString formattedText;
    QObject::connect(&formatter, &CodeFormatter::formatted,
                     [&formattedText](int, const QString& result) {
                         formattedText = result;
                     });

    const int id = formatter.format(QStringLiteral("int   a=1;\n"),
                                    QStringLiteral("plain.cpp"));
    QList<int> refused;
    EXPECT_EQ(waitForAnswer(&formatter, &refused), id);
    EXPECT_TRUE(refused.isEmpty());
    // clang-format's Microsoft style collapses the extra spaces.
    EXPECT_TRUE(formattedText.contains(QStringLiteral("int a = 1;")));
    EXPECT_FALSE(formattedText.contains(QStringLiteral("int   a")));
}

TEST(CodeFormatterProcess, RefusesClearlyWhenNoFormatterPluginIsLoaded)
{
    CodeFormatter formatter;  // no provider: the IDE no longer formats by itself
    QString message;
    QObject::connect(&formatter, &CodeFormatter::failed,
                     [&message](int, const QString& why) { message = why; });

    QEventLoop loop;
    QObject::connect(&formatter, &CodeFormatter::failed, &loop,
                     &QEventLoop::quit);
    formatter.format(QStringLiteral("int a;\n"), QStringLiteral("a.cpp"));
    // The refusal is queued, so it needs one event-loop turn; the timeout only
    // guards against a regression that makes the call hang instead.
    QTimer::singleShot(kAnswerTimeoutMs, &loop, &QEventLoop::quit);
    loop.exec();

    EXPECT_FALSE(message.isEmpty());
    // The message must name the missing capability, not a missing binary: the
    // user has to know that installing the plugin is the fix.
    EXPECT_NE(message.indexOf(QStringLiteral("plugin")), -1) << message.toStdString();
}

TEST(CodeFormatter, ForwardsRangeAndDiscoversConfig)
{
    struct StubRangeFormatter final : LightCpp::Plugin::DocumentFormatter {
        mutable LightCpp::Plugin::FormatRange lastRange{};
        mutable bool usedRange = false;
        QString languageId() const override { return QStringLiteral("cpp"); }
        QStringList filePatterns() const override
        {
            return {QStringLiteral("*.cpp")};
        }
        bool isAvailable(const LightCpp::Plugin::FormatOptions&) const override
        {
            return true;
        }
        LightCpp::Plugin::FormatCommand
        commandForBuffer(const QString&,
                         const LightCpp::Plugin::FormatOptions&) const override
        {
            return {};
        }
        LightCpp::Plugin::FormatCommand
        commandForFile(const QString&,
                       const LightCpp::Plugin::FormatOptions&) const override
        {
            return {};
        }
        LightCpp::Plugin::FormatCommand
        commandForRange(const QString&,
                        const LightCpp::Plugin::FormatRange& range,
                        const LightCpp::Plugin::FormatOptions&) const override
        {
            usedRange = true;
            lastRange = range;
            return {};
        }
        LightCpp::Plugin::FormatConfigInfo
        discoverConfig(const QString& filePath) const override
        {
            LightCpp::Plugin::FormatConfigInfo info;
            info.found = filePath.endsWith(QLatin1String(".cpp"));
            info.styleName = QStringLiteral("file");
            return info;
        }
        bool supportsFormatOnSave() const override { return true; }
    };

    StubRangeFormatter stub;
    LightCpp::App::CodeFormatter formatter;
    formatter.setCommandProvider(&stub);
    EXPECT_TRUE(formatter.discoverConfig(QStringLiteral("main.cpp")).found);
    formatter.formatRange(QStringLiteral("int x;"), QStringLiteral("main.cpp"),
                          LightCpp::Plugin::FormatRange{2, 5});
    EXPECT_TRUE(stub.usedRange);
    EXPECT_EQ(stub.lastRange.startLine, 2);
    EXPECT_EQ(stub.lastRange.endLine, 5);
}

// ---------------------------------------------------------------------------
// The shared ToolFormatter, run through the real process
// ---------------------------------------------------------------------------

TEST(CodeFormatterTool, ThePluginCommandLineRoundTripsTheBuffer)
{
    // The other tests in this file drive clang-core's formatter. This one
    // covers the half the language plugins add: the command a plugin declares
    // in Support/LanguageFormatting.hpp is what CodeFormatter actually runs,
    // with the buffer on stdin and the formatted text read back from stdout.
    // A two-line sh script stands in for the tool, so no gofmt, rustfmt or
    // prettier has to be installed.
    //
    // Only the shell's own builtins appear in the script, so it does not
    // depend on coreutils being installed next to it.
    // Windows cannot start a script as a process: QProcess needs a shell to
    // interpret it, and the tool a language plugin declares is always a real
    // executable. The command-table half is still covered by
    // LanguageToolsTests everywhere; the process half runs on Linux and macOS.
#ifdef Q_OS_WIN
    const QString blocker = QStringLiteral("a shell script is not a process "
                                          "on Windows");
#else
    const QString blocker =
        QStandardPaths::findExecutable(QStringLiteral("sh")).isEmpty()
            ? QStringLiteral("no sh on this machine")
            : QString();
#endif
    if (!blocker.isEmpty()) {
        GTEST_SKIP() << blocker.toStdString();
    }
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString script = dir.filePath(QStringLiteral("fakefmt"));
    {
        QFile file(script);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        // Appends a "!" to every line: a visible, reversible change that
        // proves the text went through the child process and came back.
        file.write("while IFS= read -r line; do printf '%s!\\n' \"$line\"; done\n");
    }
    ASSERT_TRUE(QFileInfo(script).exists());

    // The declaration a plugin makes for a tool that reads stdin and writes
    // stdout: the executable plus the arguments that put it in that mode.
    LightCpp::Plugins::Support::FormatterTool tool;
    tool.executable = QStringLiteral("sh");
    tool.bufferArguments = {script};
    tool.fileArguments = {script};
    LightCpp::Plugins::Support::FormatterSpec spec;
    spec.id = QStringLiteral("fakefmt");
    spec.filePatterns = {QStringLiteral("*.go")};
    spec.tools = {tool};
    const LightCpp::Plugins::Support::ToolFormatter provider(
        QStringLiteral("go"), {spec});
    ASSERT_TRUE(provider.isAvailable(FormatOptions{}));

    CodeFormatter formatter;
    formatter.setCommandProvider(&provider);
    QString answer;
    QString failure;
    QEventLoop loop;
    const QMetaObject::Connection onFormatted = QObject::connect(
        &formatter, &CodeFormatter::formatted, &loop,
        [&answer, &loop](int, const QString& text) {
            answer = text;
            loop.quit();
        });
    const QMetaObject::Connection onFailed = QObject::connect(
        &formatter, &CodeFormatter::failed, &loop,
        [&failure, &loop](int, const QString& message) {
            failure = message;
            loop.quit();
        });
    formatter.format(QStringLiteral("hello\n"), QStringLiteral("/p/a.go"));
    QTimer::singleShot(kAnswerTimeoutMs, &loop, &QEventLoop::quit);
    loop.exec();
    QObject::disconnect(onFormatted);
    QObject::disconnect(onFailed);

    EXPECT_TRUE(failure.isEmpty()) << failure.toStdString();
    EXPECT_EQ(answer, QStringLiteral("hello!\n"));
}

int main(int argc, char** argv)
{
    // ctest's discovery pass only lists tests. Creating a QApplication there
    // needs a Qt platform plugin, and on Windows a missing one can block in a
    // loader dialog until discovery times out, so keep discovery GUI-free.
    QString filter;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--gtest_list_tests") == 0) {
            ::testing::InitGoogleTest(&argc, argv);
            return RUN_ALL_TESTS();
        }
        if (std::strncmp(argv[i], "--gtest_filter=", 15) == 0) {
            filter = QString::fromLocal8Bit(argv[i] + 15);
        }
    }

    // Only the widget suites need the GUI half. A QCoreApplication is enough
    // for QProcess, QTimer and the event loop, and it does not load a platform
    // plugin, which keeps the other tests independent of Qt's deployment.
    const bool needsWidgets =
        filter.isEmpty() || filter == QLatin1String("*")
        || filter.startsWith(QLatin1String("CodeEditorTests."))
        || filter.startsWith(QLatin1String("GitInitWizardTests."))
        || filter.startsWith(QLatin1String("GitDialogsTest."))
        || filter.startsWith(QLatin1String("DebugViewTest."))
        || filter.startsWith(QLatin1String("DebugLogWindowTest."))
        || filter.startsWith(QLatin1String("TestExplorerTest."))
        || filter.startsWith(QLatin1String("TestExplorerPanelTest."))
        || filter.startsWith(QLatin1String("ProjectManagerTest."))
        || filter.startsWith(QLatin1String("ProjectSearchDialogTests."))
        || filter.startsWith(QLatin1String("ProjectWizardTests."))
        || filter.startsWith(QLatin1String("RunConfigurationTests."))
        || filter.startsWith(QLatin1String("ThemeTest."))
        || filter.startsWith(QLatin1String("SettingsDialogTest."))
        || filter.startsWith(QLatin1String("FileExplorerTest."))
        || filter.startsWith(QLatin1String("FileOperationsTest."));

    // No display: a CI machine has none. Setting it here covers every caller
    // that actually runs tests — the build, `ctest`, and a person running the
    // binary.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    // It must be *the* application object, because a second one created inside
    // a test cannot coexist with this one.
    std::unique_ptr<QCoreApplication> app;
    if (needsWidgets) {
        app = std::make_unique<QApplication>(argc, argv);
    } else {
        app = std::make_unique<QCoreApplication>(argc, argv);
    }
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
