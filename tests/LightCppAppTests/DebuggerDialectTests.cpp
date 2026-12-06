// DebuggerDialectTests — the commands each debugger plugin spells.
//
// A dialect is a table of claims about what a debugger's console accepts, so
// the only honest test is "did the debugger accept it" — that is what
// DebugInspectEndToEndTests does for gdb, with a real gdb. This suite covers
// the part that cannot be checked that way on every machine: the shape of the
// commands themselves, the cases that must be refused rather than guessed at,
// and the agreement between the three plugins that they all answer the same
// question.
//
// The interrupt commands are pinned here because two of the three debuggers
// are not installed on this machine. The gdb one was measured (see
// GdbDialect::miAsyncCommand); for lldb and cdb the test asserts the exact
// string so a future change is a deliberate act rather than a typo.

#include "GdbDialect.hpp"
#include "LldbDialect.hpp"
#include "CdbDialect.hpp"

#include <gtest/gtest.h>

namespace {

using LightCpp::Plugin::DebuggerDialect;
using Kind = LightCpp::Plugin::DebuggerDialect::AttachRequest::Kind;

DebuggerDialect::AttachRequest request(Kind kind, const QString& target,
                                       const QString& executable = QString())
{
    DebuggerDialect::AttachRequest value;
    value.kind = kind;
    value.target = target;
    value.executable = executable;
    return value;
}

// ---------------------------------------------------------------------------
// GDB
// ---------------------------------------------------------------------------

TEST(GdbDialectTest, InterruptIsExecInterruptAndAsyncIsASeparateSetting)
{
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    EXPECT_EQ(dialect.interruptCommand(), QStringLiteral("-exec-interrupt"));
    // Not the same thing: mi-async is what makes the interrupt reach a
    // running target, and it has to go out before the first run. Sending it
    // as part of the interrupt would be too late (measured on gdb 15.1).
    EXPECT_EQ(LightCpp::Plugin::Gdb::GdbDialect::miAsyncCommand(),
              QStringLiteral("-gdb-set mi-async on"));
}

TEST(GdbDialectTest, AttachToProcessLoadsSymbolsThenAttaches)
{
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const auto plan = dialect.attachCommands(
        request(Kind::Process, QStringLiteral("4321"), QStringLiteral("/tmp/a.out")));

    ASSERT_EQ(plan.startCommands.size(), 3);
    // Async first, so Pause works on the attached process straight away.
    EXPECT_EQ(plan.startCommands.at(0), QStringLiteral("-gdb-set mi-async on"));
    EXPECT_EQ(plan.startCommands.at(1),
              QStringLiteral("-file-exec-and-symbols /tmp/a.out"));
    EXPECT_EQ(plan.startCommands.at(2),
              QStringLiteral("-interpreter-exec console \"attach 4321\""));
}

TEST(GdbDialectTest, AttachToProcessWithoutExecutableStillAttachesByPid)
{
    // gdb reads the executable from /proc; symbols are the only thing the
    // path adds. Refusing without it would make "attach by pid" impossible.
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const auto plan = dialect.attachCommands(request(Kind::Process, QStringLiteral("99")));
    ASSERT_EQ(plan.startCommands.size(), 2);
    EXPECT_EQ(plan.startCommands.at(1),
              QStringLiteral("-interpreter-exec console \"attach 99\""));
}

TEST(GdbDialectTest, AttachRejectsANonNumericPid)
{
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const auto plan = dialect.attachCommands(request(Kind::Process, QStringLiteral("firefox")));
    EXPECT_TRUE(plan.startCommands.isEmpty());
    EXPECT_FALSE(plan.reason.isEmpty());
}

TEST(GdbDialectTest, CoreLoadsExecutableBeforeTheCore)
{
    // Order is the whole point: a core read before its executable prints
    // frames as raw addresses, which is the state the panel cannot parse.
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const auto plan = dialect.attachCommands(request(Kind::Core,
                                                     QStringLiteral("/tmp/core.1"),
                                                     QStringLiteral("/tmp/crash")));
    ASSERT_EQ(plan.startCommands.size(), 3);
    EXPECT_EQ(plan.startCommands.at(1),
              QStringLiteral("-file-exec-and-symbols /tmp/crash"));
    EXPECT_EQ(plan.startCommands.at(2),
              QStringLiteral("-interpreter-exec console \"core-file /tmp/core.1\""));
}

TEST(GdbDialectTest, CoreWithoutAFileIsRefused)
{
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const auto plan = dialect.attachCommands(request(Kind::Core, QString()));
    EXPECT_TRUE(plan.startCommands.isEmpty());
    EXPECT_FALSE(plan.reason.isEmpty());
}

TEST(GdbDialectTest, RemoteUsesTargetSelectAndEscapesTheExecutablePath)
{
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    // A path with a backslash and a quote must survive MI's own quoting.
    const auto plan = dialect.attachCommands(
        request(Kind::Remote, QStringLiteral("192.168.1.5:2345"),
                QStringLiteral("C:\\a b\\run.exe")));
    ASSERT_EQ(plan.startCommands.size(), 3);
    EXPECT_TRUE(plan.startCommands.at(1).contains(QLatin1String("\\\\")));
    EXPECT_EQ(plan.startCommands.at(2),
              QStringLiteral("-target-select remote 192.168.1.5:2345"));
}

// ---------------------------------------------------------------------------
// LLDB
// ---------------------------------------------------------------------------

TEST(LldbDialectTest, InterruptIsProcessInterrupt)
{
    LightCpp::Plugin::Lldb::LldbDialect dialect;
    EXPECT_EQ(dialect.interruptCommand(), QStringLiteral("process interrupt"));
}

TEST(LldbDialectTest, AttachKindsMapToLldbVerbs)
{
    LightCpp::Plugin::Lldb::LldbDialect dialect;
    EXPECT_EQ(dialect.attachCommands(request(Kind::Process, QStringLiteral("77")))
                  .startCommands,
              QStringList({QStringLiteral("process attach --pid 77")}));
    EXPECT_EQ(dialect.attachCommands(request(Kind::Core, QStringLiteral("/tmp/core")))
                  .startCommands,
              QStringList({QStringLiteral("process attach --core /tmp/core")}));
    EXPECT_EQ(dialect.attachCommands(request(Kind::Remote, QStringLiteral("h:1234")))
                  .startCommands,
              QStringList({QStringLiteral("gdb-remote h:1234")}));
}

TEST(LldbDialectTest, RefusesWhatItCannotDo)
{
    LightCpp::Plugin::Lldb::LldbDialect dialect;
    EXPECT_TRUE(dialect.attachCommands(request(Kind::Process, QString())).startCommands.isEmpty());
    EXPECT_TRUE(dialect.attachCommands(request(Kind::Core, QString())).startCommands.isEmpty());
    EXPECT_TRUE(dialect.attachCommands(request(Kind::Remote, QString())).startCommands.isEmpty());
}

// ---------------------------------------------------------------------------
// cdb
// ---------------------------------------------------------------------------

TEST(CdbDialectTest, InterruptIsBreak)
{
    LightCpp::Plugin::Cdb::CdbDialect dialect;
    EXPECT_EQ(dialect.interruptCommand(), QStringLiteral("Break"));
}

TEST(CdbDialectTest, AttachKindsMapToDotCommands)
{
    LightCpp::Plugin::Cdb::CdbDialect dialect;
    EXPECT_EQ(dialect.attachCommands(request(Kind::Process, QStringLiteral("404")))
                  .startCommands,
              QStringList({QStringLiteral(".attach 404")}));
    EXPECT_EQ(dialect.attachCommands(request(Kind::Core, QStringLiteral("C:\\d\\a.dmp")))
                  .startCommands,
              QStringList({QStringLiteral(".opendump C:\\d\\a.dmp")}));
    EXPECT_EQ(dialect.attachCommands(request(Kind::Remote, QStringLiteral("tcp:port=5005")))
                  .startCommands,
              QStringList({QStringLiteral(".remote tcp:port=5005")}));
}

TEST(CdbDialectTest, CoreAttachNamesTheRightWord)
{
    // cdb calls it a dump; the reason a user sees has to use cdb's word or
    // they will go looking for a "core file" that Windows never produces.
    LightCpp::Plugin::Cdb::CdbDialect dialect;
    const auto plan = dialect.attachCommands(request(Kind::Core, QString()));
    EXPECT_TRUE(plan.startCommands.isEmpty());
    EXPECT_TRUE(plan.reason.contains(QLatin1String("dump"))) << plan.reason.toStdString();
}

// ---------------------------------------------------------------------------
// Output shapes that bit once
// ---------------------------------------------------------------------------

TEST(GdbDialectTest, MemoryDumpIsOneRowPerAddressWithAPrintableColumn)
{
    // The dump formats what it is given, one row per address. (The duplicate
    // rows that used to appear came from the controller delivering each
    // console line twice; that is fixed at the source — handleLine() — rather
    // than papered over here, so this test pins the formatting only.)
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const QStringList lines{
        QStringLiteral("0x7fffffffc890:\\t0x41\\t0x42\\t0x43\\t0x44"),
        QStringLiteral("0x7fffffffc894:\\t0x00\\t0x01\\t0x41\\t0x42"),
    };
    const QString dump = dialect.formatMemoryDump(lines);
    EXPECT_EQ(dump.count(QLatin1String("0x7fffffffc890")), 1) << dump.toStdString();
    EXPECT_EQ(dump.count(QLatin1String("0x7fffffffc894")), 1) << dump.toStdString();
    // Two addresses, two rows.
    EXPECT_EQ(dump.count(QLatin1Char('\n')), 2) << dump.toStdString();
    // 0x41..0x44 are "ABCD"; 0x00 and 0x01 are not printable and print as '.'.
    EXPECT_TRUE(dump.contains(QLatin1String("ABCD"))) << dump.toStdString();
    EXPECT_TRUE(dump.contains(QLatin1String("..AB"))) << dump.toStdString();
}

TEST(GdbDialectTest, DisassemblyStripsTheMiConsoleWrapper)
{
    // ~"..." is an MI transport detail; a listing the user reads must not
    // contain it.
    LightCpp::Plugin::Gdb::GdbDialect dialect;
    const QStringList lines{
        QStringLiteral("Dump of assembler code for function main():"),
        QStringLiteral("   0x000055555555517c <+0>:\\tendbr64"),
    };
    const QString text = dialect.formatDisassembly(lines);
    EXPECT_FALSE(text.contains(QLatin1String("~\""))) << text.toStdString();
    EXPECT_TRUE(text.contains(QLatin1String("endbr64"))) << text.toStdString();
}

// ---------------------------------------------------------------------------
// The contract every dialect shares
// ---------------------------------------------------------------------------

TEST(DebuggerDialectContractTest, EveryDialectAnswersTheSameQuestions)
{
    // A host cannot branch on "which debugger is this" for these: the whole
    // point of the interface is that the question is the dialect's, not the
    // caller's. Both answers are allowed to be "cannot", but each must be
    // expressible without knowing the backend.
    LightCpp::Plugin::Gdb::GdbDialect gdb;
    LightCpp::Plugin::Lldb::LldbDialect lldb;
    LightCpp::Plugin::Cdb::CdbDialect cdb;
    for (const DebuggerDialect* dialect : {static_cast<const DebuggerDialect*>(&gdb),
                                           static_cast<const DebuggerDialect*>(&lldb),
                                           static_cast<const DebuggerDialect*>(&cdb)}) {
        EXPECT_FALSE(dialect->interruptCommand().isEmpty());
        for (Kind kind : {Kind::Process, Kind::Core, Kind::Remote}) {
            const auto plan = dialect->attachCommands(request(kind, QStringLiteral("x")));
            // Either it produced commands, or it said why not — never both
            // empty (which the panel would show as an unexplained failure).
            EXPECT_TRUE(!plan.startCommands.isEmpty() || !plan.reason.isEmpty());
        }
    }
}

}  // namespace
