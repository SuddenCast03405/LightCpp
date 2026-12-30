// CppToolchainPlugin — C/C++ 的工具链与构建配置。
//
// 上一轮把 C/C++ 的"户口"搬进了 CppSupportPlugin，但它只声明能力、给出一页
// 设置；核心仍然知道 g++/clangd/MSBuild.exe 这些名字，仍然自己扫目录、自己
// 写默认 kits。这一轮把那些知识也搬到这里：
//
//   * ToolCandidate 清单：哪些程序算编译器/调试器/语言工具/构建工具；
//   * presets()：从 PATH 探测出 GCC/Clang 的默认工具链与默认 kit（Debug/
//     Release 两套配置、warning 参数、C++20 标准）；
//   * settingsSchema()：VSCode 风格的完整设置（编译器路径/家族/ABI/版本、
//     C 与 C++ 标准、宏与 Include/Lib/链接选项、clangd 路径、格式化风格、
//     clang-tidy、clangd 开关）。
//
// 核心拿到的是数据，不是代码：它按 ToolCandidate 去扫目录，按 preset 写
// kits.json，按 schema 画设置页。禁用本插件 -> 不再生成工具链、C/C++ 设置页
// 消失、默认 kits 不再出现，但用户已有的 kits.json 原样保留。

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ToolchainLocator.hpp"
#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"
#include "LightCpp/Plugin/ToolchainProvider.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"

#include "CppTemplates.hpp"
#include "CppToolchainScan.hpp"

#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

namespace LightCpp::Plugins::CppToolchain {

namespace {

using LightCpp::Plugin::PluginSettingField;
using LightCpp::Plugin::PluginSettingGroup;
using LightCpp::Plugin::PluginSettingsSchema;
using LightCpp::Plugin::CompilerInfo;
using LightCpp::Plugin::ToolCandidate;
using LightCpp::Plugin::ToolchainPreset;

PluginSettingField field(const QString& key, const QString& label,
                         const QString& kind, const QString& defaultValue,
                         const QString& tooltip = {})
{
    PluginSettingField f;
    f.key = key;
    f.label = label;
    f.kind = kind;
    f.defaultValue = defaultValue;
    f.tooltip = tooltip;
    return f;
}

/// A path field bound to a tool role: the IDE can hand the chosen path to the
/// active kit as the compiler/debugger/language-server of that role.
PluginSettingField toolField(const QString& key, const QString& label,
                             const QString& role, const QString& group,
                             const QString& tooltip)
{
    PluginSettingField f =
        field(key, label, QStringLiteral("path"), QString(), tooltip);
    f.toolRole = role;
    f.toolGroup = group;
    return f;
}

/// 附带下载入口：页面会显示“下载”按钮，URL 交给宿主，由宿主确认后下载。
PluginSettingField downloadable(PluginSettingField f, const QString& url)
{
    f.downloadUrl = url;
    return f;
}

/// 语义标记：core 按槽名读这个值，插件可以改名。
PluginSettingField semantic(PluginSettingField f, const char* slot)
{
    f.semantic = QString::fromLatin1(slot);
    return f;
}

PluginSettingField choice(const QString& key, const QString& label,
                          const QStringList& options, const QString& value,
                          const QString& tooltip = {})
{
    PluginSettingField f =
        field(key, label, QStringLiteral("enum"), value, tooltip);
    f.options = options;
    return f;
}

const QStringList kCppCompilerNames = {QStringLiteral("g++"),
                                       QStringLiteral("g++.exe"),
                                       QStringLiteral("clang++"),
                                       QStringLiteral("clang++.exe")};

/// Run a compiler with one argument and return its first non-empty line of
/// either stream. Never throws, never blocks longer than two seconds: a
/// compiler that hangs must not hang the About box.
QString askCompiler(const QString& path, const QStringList& arguments)
{
    QProcess process;
    process.setProgram(path);
    process.setArguments(arguments);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();
    if (!process.waitForStarted(1500)) {
        return {};
    }
    if (!process.waitForFinished(2000)) {
        process.kill();
        process.waitForFinished(500);
        return {};
    }
    const QStringList lines =
        QString::fromLocal8Bit(process.readAll()).split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            return trimmed;
        }
    }
    return {};
}

/// ABI of a compiler family. The two that matter when linking objects
/// together: Itanium (GCC/Clang) and MSVC.
QString abiForFamily(const QString& family)
{
    if (family == QLatin1String("msvc")) {
        return QStringLiteral("MSVC ABI");
    }
    if (family == QLatin1String("gcc") || family == QLatin1String("llvm")) {
        return QStringLiteral("Itanium C++ ABI");
    }
    return {};
}

}  // namespace

class CppToolchainPlugin final : public QObject,
                                 public LightCpp::Plugin::Plugin,
                                 public LightCpp::Plugin::ToolchainProvider,
                                 public LightCpp::Plugin::ProjectTemplateProvider,
                                 public LightCpp::Plugin::MenuBarActionProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ToolchainProvider
                 LightCpp::Plugin::ProjectTemplateProvider
                 LightCpp::Plugin::MenuBarActionProvider)

public:
    QString name() const override { return QStringLiteral("CppToolchain"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(
                tr("C/C++ toolchain support ready (%1 tool roles).")
                    .arg(toolCandidates().size()));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    // --- ToolchainProvider ---------------------------------------------------
    QStringList languages() const override
    {
        return {QStringLiteral("lang-cpp"), QStringLiteral("lang-c")};
    }

    QVector<ToolCandidate> toolCandidates() const override
    {
        QVector<ToolCandidate> out;
        // identifies = 该角色决定"这个目录是不是一套工具链"；
        // derive    = 用户没指定本工具时，允许去编译器目录里找同名程序
        //             （clangd/clang-format 通常和 clang 一起装）。
        const auto add = [&out](const QString& role, const QStringList& names,
                                const QString& group, const QString& display,
                                bool identifies, bool derive) {
            ToolCandidate c;
            c.role = role;
            c.fileNames = names;
            c.group = group;
            c.displayName = display;
            c.identifiesToolchain = identifies;
            c.deriveFromHostBin = derive;
            out.append(c);
        };
        // Compilers (the identifying ones: a directory is a toolchain when
        // it holds at least one of these).
        add(QStringLiteral("gcc"), {QStringLiteral("gcc"),
                                    QStringLiteral("gcc.exe")},
            QStringLiteral("compiler"), QStringLiteral("GCC C compiler"), true,
            false);
        add(QStringLiteral("g++"), {QStringLiteral("g++"),
                                    QStringLiteral("g++.exe")},
            QStringLiteral("compiler"), QStringLiteral("GCC C++ compiler"), true,
            false);
        add(QStringLiteral("clang"), {QStringLiteral("clang"),
                                      QStringLiteral("clang.exe")},
            QStringLiteral("compiler"), QStringLiteral("Clang C compiler"), true,
            false);
        add(QStringLiteral("clang++"), {QStringLiteral("clang++"),
                                        QStringLiteral("clang++.exe")},
            QStringLiteral("compiler"), QStringLiteral("Clang C++ compiler"),
            true, false);
        add(QStringLiteral("cl"), {QStringLiteral("cl.exe")},
            QStringLiteral("compiler"), QStringLiteral("MSVC compiler"), true,
            false);
        // Debuggers live in their own installation often enough that they are
        // never guessed from the compiler directory.
        add(QStringLiteral("gdb"), {QStringLiteral("gdb"),
                                    QStringLiteral("gdb.exe")},
            QStringLiteral("debugger"), QStringLiteral("GDB"), false, false);
        add(QStringLiteral("lldb"), {QStringLiteral("lldb"),
                                     QStringLiteral("lldb.exe")},
            QStringLiteral("debugger"), QStringLiteral("LLDB"), false, false);
        // Language tools.
        add(QStringLiteral("clangd"), {QStringLiteral("clangd"),
                                       QStringLiteral("clangd.exe")},
            QStringLiteral("language-tool"), QStringLiteral("clangd"), false,
            true);
        add(QStringLiteral("clangFormat"),
            {QStringLiteral("clang-format"),
             QStringLiteral("clang-format.exe")},
            QStringLiteral("language-tool"), QStringLiteral("clang-format"),
            false, true);
        add(QStringLiteral("ccls"), {QStringLiteral("ccls"),
                                     QStringLiteral("ccls.exe")},
            QStringLiteral("language-tool"), QStringLiteral("ccls"), false,
            true);
        // Cross compilers are not called g++/clang++; the scanner knows the
        // real names, so they become candidates of their own. Without this a
        // preset for aarch64-linux-gnu-g++ could never be filled.
        for (const DiscoveredToolchain& toolchain : discoveredToolchains()) {
            if (!toolchain.usable) {
                continue;
            }
            const QString stem =
                QFileInfo(toolchain.compilerPath).completeBaseName();
            if (stem == QLatin1String("g++")
                || stem == QLatin1String("clang++")
                || stem == QLatin1String("cl.exe")) {
                continue;
            }
            add(stem, {stem}, QStringLiteral("compiler"), stem, true, false);
        }
        return out;
    }

    QVector<ToolchainPreset> presets() const override
    {
        QVector<ToolchainPreset> out;
        QSet<QString> seen;
        const auto sanitize = [](const QString& text) {
            QString id = text;
            for (QChar& c : id) {
                if (!c.isLetterOrNumber() && c != QLatin1Char('-')) {
                    c = QLatin1Char('-');
                }
            }
            return id;
        };
        for (const DiscoveredToolchain& toolchain : discoveredToolchains()) {
            if (!toolchain.usable
                || (toolchain.family != QLatin1String("gcc")
                    && toolchain.family != QLatin1String("llvm"))) {
                continue;
            }
            const QString stem =
                QFileInfo(toolchain.compilerPath).completeBaseName();
            const QString key = toolchain.family + QLatin1Char('|')
                                + toolchain.binDir;
            if (seen.contains(key)) {
                continue;
            }
            seen.insert(key);

            ToolchainPreset preset = gnuPreset(toolchain.family, stem);
            if (stem != QLatin1String("g++")
                && stem != QLatin1String("clang++")) {
                // A cross compiler has no plain "g++" role to resolve.
                preset.cToolRole = stem;
                preset.cppToolRole = stem;
            }
            preset.id = QStringLiteral("system-") + toolchain.family
                        + QLatin1Char('-') + sanitize(stem);
            preset.name = toolchain.name + QStringLiteral(" @ ")
                          + toolchain.binDir;
            preset.defaultKitName = preset.name;
            out.append(preset);
        }
        if (!out.isEmpty()) {
            return out;
        }

        // Fallback for a machine where the scan found nothing but PATH does:
        // keep the old single-kit behaviour rather than returning empty.
        const QString bin =
            LightCpp::Plugin::ToolchainLocator::hostBin(kCppCompilerNames);
        if (bin.isEmpty()) {
            return out;
        }
        const QString gxx = LightCpp::Plugin::ToolchainLocator::findInBin(
            bin, {QStringLiteral("g++"), QStringLiteral("g++.exe")});
        const QString clangxx = LightCpp::Plugin::ToolchainLocator::findInBin(
            bin, {QStringLiteral("clang++"), QStringLiteral("clang++.exe")});
        const QString stem = QFileInfo(bin).dir().dirName();
        if (!gxx.isEmpty()) {
            ToolchainPreset p = gnuPreset(QStringLiteral("gcc"),
                                          QStringLiteral("gcc"));
            p.id = QStringLiteral("system-gcc");
            p.name = stem + QStringLiteral(" GCC");
            p.defaultKitName = p.name;
            out.append(p);
        }
        if (!clangxx.isEmpty()) {
            ToolchainPreset p = gnuPreset(QStringLiteral("llvm"),
                                          QStringLiteral("clang"));
            p.id = QStringLiteral("system-clang");
            p.name = stem + QStringLiteral(" Clang");
            p.defaultKitName = p.name;
            out.append(p);
        }
        return out;
    }

    // --- ProjectTemplateProvider ---------------------------------------------
    QVector<LightCpp::Plugin::ProjectTemplateDefinition> templates() const override
    {
        return cppTemplates();
    }

    // --- settings ------------------------------------------------------------
    PluginSettingsSchema settingsSchema() const override
    {
        PluginSettingsSchema schema;
        schema.title = tr("C/C++ Toolchain");
        schema.category = QStringLiteral("语言");
        schema.order = 10;
        // The General page's "Language services" group is the same C/C++
        // controls under a core-owned title. This page replaces it so the
        // setting lives in exactly one place.
        schema.replaces = QStringLiteral("general.languageServices");
        // The toolchain registry editor moves under this page: the IDE no
        // longer owns a Toolchains page.
        schema.ownsToolchains = true;
        schema.fileName = QStringLiteral("settings.json");

        PluginSettingGroup compiler;
        compiler.title = QStringLiteral("编译器");
        compiler.description = QStringLiteral(
            "与 VSCode 的 C/C++ 扩展同样的思路：先选编译器，再看 ABI 与标准。"
            "留空表示沿用当前 Kit 的解析结果。");
        compiler.fields = {
            downloadable(
                toolField(QStringLiteral("compiler.path"),
                          QStringLiteral("C++ 编译器路径"), QStringLiteral("g++"),
                          QStringLiteral("compiler"),
                          QStringLiteral("例如 /usr/bin/g++、clang++ 或 cl.exe")),
                QStringLiteral("https://releases.llvm.org/")),
            downloadable(
                toolField(QStringLiteral("compiler.pathC"),
                          QStringLiteral("C 编译器路径"), QStringLiteral("gcc"),
                          QStringLiteral("compiler"),
                          QStringLiteral("留空 = 由 C++ 编译器推导")),
                QStringLiteral("https://releases.llvm.org/")),
            choice(QStringLiteral("compiler.family"),
                   QStringLiteral("编译器家族"),
                   {QStringLiteral("auto"), QStringLiteral("gcc"),
                    QStringLiteral("llvm"), QStringLiteral("msvc")},
                   QStringLiteral("auto")),
            choice(QStringLiteral("compiler.abi"),
                   QStringLiteral("编译器 ABI"),
                   {QStringLiteral("auto"), QStringLiteral("itanium"),
                    QStringLiteral("msvc")},
                   QStringLiteral("auto"),
                   QStringLiteral("Itanium C++ ABI（GCC/Clang）或 MSVC ABI")),
            toolField(QStringLiteral("debugger.path"),
                      QStringLiteral("调试器路径"), QStringLiteral("gdb"),
                      QStringLiteral("debugger"),
                      QStringLiteral("gdb / lldb / cdb 的完整路径")),
        };
        schema.groups.append(compiler);

        PluginSettingGroup standards;
        standards.title = QStringLiteral("语言标准");
        standards.fields = {
            choice(QStringLiteral("standard.cpp"), QStringLiteral("C++ 标准"),
                   {QStringLiteral("c++23"), QStringLiteral("c++20"),
                    QStringLiteral("c++17"), QStringLiteral("c++14"),
                    QStringLiteral("gnu++20"), QStringLiteral("gnu++17")},
                   QStringLiteral("c++20")),
            choice(QStringLiteral("standard.c"), QStringLiteral("C 标准"),
                   {QStringLiteral("c17"), QStringLiteral("c11"),
                    QStringLiteral("c99"), QStringLiteral("gnu17")},
                   QStringLiteral("c17")),
            field(QStringLiteral("standard.version"),
                  QStringLiteral("编译器版本覆盖"), QStringLiteral("text"),
                  QString(), QStringLiteral("留空 = 运行时执行 --version 检测")),
        };
        schema.groups.append(standards);

        PluginSettingGroup flags;
        flags.title = QStringLiteral("编译与链接选项");
        flags.description = QStringLiteral(
            "每行一项。用于单文件编译/运行，也作为构建系统的附加参数。");
        flags.fields = {
            field(QStringLiteral("flags.defines"), QStringLiteral("宏定义"),
                  QStringLiteral("multiline"), QString(),
                  QStringLiteral("-DDEBUG\n-DVERSION=1")),
            field(QStringLiteral("flags.includes"), QStringLiteral("头文件搜索路径"),
                  QStringLiteral("multiline"), QStringLiteral("-Iinclude")),
            field(QStringLiteral("flags.compile"), QStringLiteral("编译选项"),
                  QStringLiteral("multiline"),
                  QStringLiteral("-O2\n-Wall")),
            field(QStringLiteral("flags.link.paths"), QStringLiteral("库搜索路径"),
                  QStringLiteral("multiline"), QStringLiteral("-Llib")),
            field(QStringLiteral("flags.link.libs"), QStringLiteral("链接库"),
                  QStringLiteral("multiline"), QStringLiteral("-lm")),
        };
        schema.groups.append(flags);

        PluginSettingGroup intel;
        intel.title = QStringLiteral("代码智能");
        intel.description = QStringLiteral(
            "这些开关原来在 preferences.json 的 languageService 里；现在已经"
            "搬到这里，随插件启用/禁用而生效。");
        intel.fields = {
            downloadable(
                toolField(QStringLiteral("clangd.path"),
                          QStringLiteral("clangd 路径"), QStringLiteral("clangd"),
                          QStringLiteral("language-tool"),
                          QStringLiteral("留空 = 使用 Kit 或 PATH 上的 clangd")),
                QStringLiteral("https://github.com/clangd/clangd/releases")),
            semantic(choice(QStringLiteral("clangd.backend"),
                            QStringLiteral("补全后端"),
                            {QStringLiteral("clangd"), QStringLiteral("libclang"),
                             QStringLiteral("ccls")},
                            QStringLiteral("clangd")),
                     LightCpp::Plugin::Semantics::LanguageServerBackend),
            semantic(choice(QStringLiteral("clangd.enabled"),
                            QStringLiteral("启用语言服务"),
                            {QStringLiteral("on"), QStringLiteral("off")},
                            QStringLiteral("on")),
                     LightCpp::Plugin::Semantics::LanguageServerEnabled),
            semantic(choice(QStringLiteral("clangd.completion"),
                            QStringLiteral("代码补全"),
                            {QStringLiteral("on"), QStringLiteral("off")},
                            QStringLiteral("on")),
                     LightCpp::Plugin::Semantics::LanguageServerCompletion),
            semantic(choice(QStringLiteral("clangd.diagnostics"),
                            QStringLiteral("语法诊断"),
                            {QStringLiteral("on"), QStringLiteral("off")},
                            QStringLiteral("on")),
                     LightCpp::Plugin::Semantics::LanguageServerDiagnostics),
            semantic(choice(QStringLiteral("clangd.indexing"),
                            QStringLiteral("跳转/索引"),
                            {QStringLiteral("on"), QStringLiteral("off")},
                            QStringLiteral("on")),
                     LightCpp::Plugin::Semantics::LanguageServerIndexing),
            semantic(choice(QStringLiteral("clangd.tidy"),
                            QStringLiteral("clang-tidy"),
                            {QStringLiteral("off"), QStringLiteral("on")},
                            QStringLiteral("off")),
                     LightCpp::Plugin::Semantics::LanguageServerTidy),
        };
        schema.groups.append(intel);

        PluginSettingGroup format;
        format.title = QStringLiteral("格式化");
        format.fields = {
            downloadable(
                toolField(QStringLiteral("clangd.formatPath"),
                          QStringLiteral("clang-format 路径"),
                          QStringLiteral("clangFormat"),
                          QStringLiteral("language-tool"),
                          QStringLiteral("留空 = 使用 Kit 或 PATH 上的 clang-format")),
                QStringLiteral("https://releases.llvm.org/")),
            semantic(choice(QStringLiteral("format.enabled"),
                            QStringLiteral("启用格式化"),
                            {QStringLiteral("on"), QStringLiteral("off")},
                            QStringLiteral("on")),
                     LightCpp::Plugin::Semantics::FormatterEnabled),
            semantic(choice(QStringLiteral("format.onSave"),
                            QStringLiteral("保存时格式化"),
                            {QStringLiteral("on"), QStringLiteral("off")},
                            QStringLiteral("off")),
                     LightCpp::Plugin::Semantics::FormatterOnSave),
            semantic(choice(QStringLiteral("clangd.formatStyle"),
                            QStringLiteral("clang-format 风格"),
                            {QStringLiteral("file"), QStringLiteral("LLVM"),
                             QStringLiteral("Google"), QStringLiteral("Chromium"),
                             QStringLiteral("Mozilla"), QStringLiteral("WebKit")},
                            QStringLiteral("file")),
                     LightCpp::Plugin::Semantics::FormatterStyle),
            field(QStringLiteral("format.defaultStyleContent"),
                  QStringLiteral("默认 .clang-format 内容"),
                  QStringLiteral("multiline"), QString(),
                  QStringLiteral("生成 .clang-format 时使用（保留字段）")),
        };
        schema.groups.append(format);

        PluginSettingGroup shortcuts;
        shortcuts.title = QStringLiteral("快捷键");
        shortcuts.description = QStringLiteral(
            "这两个快捷键原来在 IDE 的常规设置里，现在随 C/C++ 插件走。");
        shortcuts.fields = {
            semantic(field(QStringLiteral("shortcut.syntaxCheck"),
                           QStringLiteral("语法检查"), QStringLiteral("shortcut"),
                           QStringLiteral("Alt+G"), QStringLiteral("留空 = 不绑定")),
                     LightCpp::Plugin::Semantics::ShortcutSyntaxCheck),
            semantic(field(QStringLiteral("shortcut.formatDocument"),
                           QStringLiteral("格式化文档"), QStringLiteral("shortcut"),
                           QStringLiteral("Shift+Alt+F"),
                           QStringLiteral("留空 = 使用 IDE 内置快捷键")),
                     LightCpp::Plugin::Semantics::ShortcutFormatDocument),
        };
        schema.groups.append(shortcuts);

        return schema;
    }

    // --- MenuBarActionProvider --------------------------------------------
    QList<LightCpp::Plugin::MenuBarAction> menuBarActions() const override
    {
        LightCpp::Plugin::MenuBarAction action;
        action.id = QStringLiteral("toolchain-health");
        action.text = tr("Toolchain Health");
        action.tooltip = tr("Scan installed C/C++ toolchains and check them");
        return {action};
    }

    void triggerMenuBarAction(const QString& id) override
    {
        if (id != QLatin1String("toolchain-health") || services_ == nullptr) {
            return;
        }
        const QVector<DiscoveredToolchain>& toolchains = discoveredToolchains();
        services_->log(tr("Toolchain scan: %1 compiler(s) found.")
                           .arg(toolchains.size()));
        for (const DiscoveredToolchain& toolchain : toolchains) {
            const HealthReport health = checkHealth(toolchain);
            QString line = QStringLiteral("%1 (%2) -> %3")
                               .arg(toolchain.name, toolchain.binDir,
                                    health.ok ? tr("ok") : tr("problems"));
            if (!health.problems.isEmpty()) {
                line += QStringLiteral(": ")
                        + health.problems.join(QStringLiteral("; "));
            }
            services_->log(line);
        }
    }

    // --- 编译器自述 -----------------------------------------------------------
    // 关于窗口要显示"编译器 / 版本 / ABI"。这些信息只有认识编译器输出格式的
    // 人才能给：核心不执行编译器、也不解析版本字符串。
    CompilerInfo describeCompiler(const QString& path,
                                  const QString& family) const override
    {
        CompilerInfo info;
        if (path.isEmpty()) {
            // No compiler configured yet, but the kit still names a family:
            // answering the ABI tells the user what they would be linking
            // against once they install one.
            info.abi = abiForFamily(family);
            return info;
        }
        info.path = path;

        const QString exe = QFileInfo(path).fileName().toLower();
        QString effective = family;
        if (effective.isEmpty()) {
            // No family recorded (a hand-written kit): the executable name is
            // the only evidence there is, and this plugin is the only place
            // that knows those names.
            if (exe.startsWith(QLatin1String("clang"))) {
                effective = QStringLiteral("llvm");
            } else if (exe == QLatin1String("cl") || exe == QLatin1String("cl.exe")) {
                effective = QStringLiteral("msvc");
            } else {
                effective = QStringLiteral("gcc");
            }
        }
        info.abi = abiForFamily(effective);
        const bool msvc = effective == QLatin1String("msvc");

        // cl prints its banner when started with no arguments; every other
        // driver has --version. Both write to different streams, hence the
        // merged channel in askCompiler().
        const QString banner =
            askCompiler(path, msvc ? QStringList{}
                                   : QStringList{QStringLiteral("--version")});
        if (banner.isEmpty()) {
            // The file exists but would not run (wrong architecture, missing
            // loader). Naming it beats pretending to know a version.
            info.name = QFileInfo(path).fileName();
            return info;
        }

        static const QRegularExpression msvcRe(
            QStringLiteral("Microsoft\\s*\\(R\\)[^-]*Version\\s+(\\S+)"));
        static const QRegularExpression clangRe(
            QStringLiteral("(Apple )?clang\\s+version\\s+(\\S+)"));
        static const QRegularExpression gccRe(
            QStringLiteral("\\)\\s+([0-9][0-9A-Za-z.\\-]*)"));
        static const QRegularExpression anyVersionRe(
            QStringLiteral("([0-9]+\\.[0-9]+(?:\\.[0-9]+)*)"));

        QRegularExpressionMatch match = msvcRe.match(banner);
        if (match.hasMatch()) {
            info.name = QStringLiteral("MSVC");
            info.version = match.captured(1);
        } else if ((match = clangRe.match(banner)).hasMatch()) {
            info.name = match.captured(1).isEmpty() ? QStringLiteral("Clang")
                                                    : QStringLiteral("Apple Clang");
            info.version = match.captured(2);
        } else if ((match = gccRe.match(banner)).hasMatch()) {
            info.name = QStringLiteral("GCC");
            info.version = match.captured(1);
        } else if ((match = anyVersionRe.match(banner)).hasMatch()) {
            info.name = QFileInfo(path).completeBaseName();
            info.version = match.captured(1);
        } else {
            info.name = QFileInfo(path).completeBaseName();
        }

        if (!msvc) {
            info.target = askCompiler(path, {QStringLiteral("-dumpmachine")});
            if (info.target.contains(QLatin1Char(' '))) {
                info.target.clear();  // not a triple: the driver refused
            }
        }
        return info;
    }

private:
    /// Scanning runs three short subprocesses per compiler. It happens once
    /// per process: both toolCandidates() and presets() ask for the result.
    static const QVector<DiscoveredToolchain>& discoveredToolchains()
    {
        static const QVector<DiscoveredToolchain> value =
            scanRoots(defaultSearchRoots());
        return value;
    }

    static ToolchainPreset gnuPreset(const QString& family,
                                     const QString& toolPrefix)
    {
        ToolchainPreset preset;
        preset.compilerFamily = family;
        preset.cToolRole = family == QLatin1String("llvm")
                               ? QStringLiteral("clang")
                               : QStringLiteral("gcc");
        preset.cppToolRole = family == QLatin1String("llvm")
                                 ? QStringLiteral("clang++")
                                 : QStringLiteral("g++");
        preset.debuggerRole = family == QLatin1String("llvm")
                                  ? QStringLiteral("lldb")
                                  : QStringLiteral("gdb");
        preset.languageServerRole = QStringLiteral("clangd");
        preset.languageStandard = family == QLatin1String("llvm")
                                      ? QStringLiteral("c++20")
                                      : QStringLiteral("gnu++20");
        (void)toolPrefix;

        ToolchainPreset::Configuration debug;
        debug.name = QStringLiteral("Debug");
        debug.compilerArgs = {QStringLiteral("-g"), QStringLiteral("-O0")};
        debug.debugInfo = true;

        ToolchainPreset::Configuration release;
        release.name = QStringLiteral("Release");
        release.compilerArgs = {QStringLiteral("-O2"),
                                QStringLiteral("-DNDEBUG")};
        release.optimize = true;

        preset.configurations = {debug, release};
        return preset;
    }

    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::CppToolchain

#include "CppToolchainPlugin.moc"
