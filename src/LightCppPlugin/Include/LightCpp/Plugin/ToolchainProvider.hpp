// ToolchainProvider — 工具链（编译器/调试器/构建工具）发现与配置扩展点。
//
// 核心不再知道 "g++"、"clangd"、"MSBuild.exe" 这些名字。启动时核心只问：
// "有哪些插件能提供工具链？" 每个 provider 交回自己认识的工具清单、扫描规则
// 和一套声明式设置页；默认设置的生成、PATH 搜索、编译器路径补全全部由它回答。
//
// 一个 provider 通常同时是一个 LanguageSupport，但两者是独立的接口：
// 工具链插件可以只补路径（例如一个 MSVC 工具链插件），语言插件可以只提供
// 语法与文件识别（例如一个只做高亮的语言包）。

#pragma once

#include <QString>
#include <QHash>
#include <QStringList>
#include <QVector>

#include "LightCpp/Plugin/PluginSettings.hpp"

namespace LightCpp::Plugin {


/// 扫描目录时的一个候选可执行文件。
struct ToolCandidate {
    /// 稳定的角色键（"gcc"、"g++"、"clangd" ...），被 kits/toolchains 引用。
    QString role;
    /// 候选文件名，按优先级排列（"g++"、"g++.exe"）。
    QStringList fileNames;
    /// 该角色属于哪一组："compiler" | "debugger" | "language-tool" | "build"。
    QString group;
    /// 展示名（"GCC C++ compiler"）。
    QString displayName;
    /// 是否参与"这个目录是不是一套工具链"的判定（编译器为 true）。
    bool identifiesToolchain = false;
    /// 用户没给本项目设置工具路径时，是否可以用它去 `hostBin()`（编译器
    /// 所在目录）里找同名工具。语言服务器、格式化器这类"通常和编译器一起
    /// 装"的工具为 true；调试器、构建工具为 false —— 它们可能来自完全
    /// 另一套安装（Windows 上的 VS、系统包管理器）。
    bool deriveFromHostBin = false;
};

/// 一套工具链的默认值模板：核心据此写出默认的 toolchains.json / kits.json。
struct ToolchainPreset {
    QString id;             ///< 工具链 id，例如 "system-gcc"
    QString name;           ///< 展示名
    QString family;         ///< "gcc" | "clang" | "msvc" | "custom"
    /// 编译器家族（写进 kit 的 compilerFamily）："gcc" | "llvm" | "msvc" | ""
    QString compilerFamily;
    /// C / C++ 编译器在工具清单里的角色键（"gcc"/"g++"、"clang"/"clang++"、
    /// "cl"）。核心据此把扫描到的路径填进 kit。
    QString cToolRole;
    QString cppToolRole;
    /// 调试器 / 语言服务器角色键（"gdb"、"lldb"、"clangd"）。
    QString debuggerRole;
    QString languageServerRole;
    /// 该工具链默认使用的构建工具角色（"ninja"、"msbuild" ...）。
    QStringList buildTools;
    /// 该 kit 的语言标准（"gnu++20"），可空。
    QString languageStandard;

    // --- 默认 kit 的三套配置 ------------------------------------------------
    struct Configuration {
        QString name;            ///< "Debug" / "Release"
        QStringList compilerArgs;///< 编译期额外参数
        QStringList linkerArgs;  ///< 链接期额外参数
        QStringList defines;     ///< 预定义宏
        QString languageStandard;///< 该语言的标准（"c++20"），可空
        bool debugInfo = false;
        bool optimize = false;
    };
    QVector<Configuration> configurations;
    /// 默认 kit 的展示名，例如 "GCC 13.2 (System)"。
    QString defaultKitName;
};

/// 一台具体编译器的自述。核心只负责显示，不解析任何工具输出：版本字符串
/// 的格式、`--version` 与 `cl` 的差异、ABI 的名字，全部由插件回答。
struct CompilerInfo {
    QString name;     ///< "GCC" / "Clang" / "MSVC"
    QString version;  ///< "13.2.0" / "18.1.8" / "19.40.33811"
    QString abi;      ///< "Itanium C++ ABI" / "MSVC ABI"
    QString target;   ///< "x86_64-linux-gnu" / "x86_64-pc-windows-msvc"
    QString path;     ///< 实际被问到的那个可执行文件

    [[nodiscard]] bool isEmpty() const noexcept
    {
        return name.isEmpty() && version.isEmpty() && abi.isEmpty()
               && target.isEmpty() && path.isEmpty();
    }
};

class ToolchainProvider {
public:
    virtual ~ToolchainProvider() = default;

    /// 本插件负责的语言 id（与 LanguageSupport::languages() 对齐）。
    [[nodiscard]] virtual QStringList languages() const = 0;

    /// 完整的工具清单：核心的"识别文件夹"、"PATH 搜索"都按它来。
    [[nodiscard]] virtual QVector<ToolCandidate> toolCandidates() const = 0;

    /// 生成默认预设（可能在内部探测 PATH）。返回空表示本插件不参与默认配置。
    [[nodiscard]] virtual QVector<ToolchainPreset> presets() const = 0;

    /// 交给核心的设置页，通常就是本插件自己 settingsSchema() 的某个分类。
    [[nodiscard]] virtual PluginSettingsSchema settingsSchema() const = 0;

    /// 问一个具体编译器"你是谁"：名称、版本、ABI、目标三元组。`path` 为空
    /// 表示当前 kit 没有配编译器，返回空即可。`family` 是 kit 的
    /// compilerFamily（"gcc" / "llvm" / "msvc"），让插件在不能执行程序时
    ///（交叉编译、权限不足、路径指向一个包装脚本）仍能给出 ABI。
    ///
    /// 默认返回空：一个只补路径的工具链插件不需要回答这个问题，核心于是
    /// 只显示路径，而不是猜一个可能错的版本号。
    [[nodiscard]] virtual CompilerInfo describeCompiler(const QString& path,
                                                        const QString& family) const
    {
        Q_UNUSED(path)
        Q_UNUSED(family)
        return {};
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::ToolchainProvider,
                    "org.lightcpp.ToolchainProvider/1.0")
