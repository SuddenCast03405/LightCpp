// PtyProcess — the Windows half of a real terminal.
//
// A real pty on Windows is ConPTY (CreatePseudoConsole). This build does not
// implement it yet, so the class reports itself unsupported and every
// operation fails cleanly. MainWindow already falls back when isSupported()
// is false, so the terminal simply is not offered rather than silently
// behaving like a pipe.
//
// This file exists instead of compiling the POSIX implementation on every
// platform: poll.h, fork, termios and waitpid do not exist on Windows, and
// switching the source at configure time is the same split the rest of the
// repository uses for ProcessTree.

#include "LightCpp/Workbench/PtyProcess.hpp"

namespace LightCpp::Workbench::Terminal {

PtyProcess::PtyProcess() = default;

PtyProcess::~PtyProcess() = default;

bool PtyProcess::isSupported() { return false; }

bool PtyProcess::start(const PtyCommand&, int, int)
{
    lastError_ = QStringLiteral("terminal (pty) is not implemented on Windows yet");
    if (onFailure_) {
        onFailure_(lastError_);
    }
    return false;
}

void PtyProcess::resize(int, int) {}

void PtyProcess::write(const QByteArray&) {}

void PtyProcess::sendSignal(TerminalSignal) {}

void PtyProcess::stop() {}

}  // namespace LightCpp::Workbench::Terminal
