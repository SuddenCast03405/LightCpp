#pragma once

/// 工具位置查找 —— 不绑定任何具体语言或工具名的通用机制。
///
/// 核心与插件都会用到它：宿主在没有任何 kit/设置指明工具时需要一个兜底
/// 位置，插件在探测 PATH 时也要同样的"先看工具链目录、再看 PATH"顺序。
///
/// 这里**不出现**任何程序名（g++/clangd/...）：名字由 ToolchainProvider 的
/// 角色清单提供，本文件只负责"在某个目录里找第一个存在的可执行文件"和
/// "在一串候选里选第一个被接受的"。上一版把 clangd / clang-format / git
/// 写死在这里，是核心硬绑生态的一处残留。

#include <QString>
#include <QStringList>

#include <functional>
#include <initializer_list>

namespace LightCpp::Plugin::ToolchainLocator {

/// 第一个被谓词接受的候选，否则空。谓词注入而不是直接碰文件系统，
/// 是为了让"顺序"能在没有 MSYS2 的机器上被测试。
[[nodiscard]] QString firstWithTool(
    const QStringList& candidates,
    const std::function<bool(const QString&)>& hasTool);

/// 一个工具链根目录下可能放工具的 bin 目录（按优先级）。
/// 用于 $MINGW_PREFIX、$MSYS2_ROOT 这类"根/子环境/bin"的布局。
[[nodiscard]] QStringList candidateBinDirectories(const QString& root);

/// 在 `bin` 里按 `fileNames` 顺序找第一个可执行文件；都没有则空。
[[nodiscard]] QString findInBin(const QString& bin,
                                const QStringList& fileNames);

/// 一个工具：先看 `bin`（工具链目录），再看 PATH。
/// `fileNames` 应同时包含 Unix 名与 Windows .exe 名。
[[nodiscard]] QString locateTool(const QString& bin,
                                 const QStringList& fileNames);

/// 该目录是否"像"一个编译器目录：containsAny 里至少有一个可执行文件。
[[nodiscard]] bool directoryHasAny(const QString& dir,
                                   const QStringList& fileNames);

/// 宿主兜底 bin 目录：$MINGW_PREFIX、$MSYS2_ROOT 的子环境、MSYS2 根目录，
/// 最后是 PATH。**完全由调用方给出文件名**，因此不假设任何编译器名字。
[[nodiscard]] QString hostBin(const QStringList& compilerFileNames);

/// 清空 hostBin 的进程级缓存（设置改变后重新探测时调用）。
void resetHostBinCache();

}  // namespace LightCpp::Plugin::ToolchainLocator
