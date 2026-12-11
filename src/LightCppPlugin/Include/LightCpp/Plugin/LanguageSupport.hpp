// LanguageSupport — 语言能力扩展点。
//
// IDE 核心不认识任何具体语言。"这是不是 C/C++ 文件"、"怎么高亮"、"发给语言
// 服务器的 languageId"、"能不能切头文件/源文件"这些问题，全部由声明了对应语言的
// 插件回答。核心只做两件事：持有这些对象，按顺序问它们。
//
// 判定顺序就是插件加载顺序（拓扑序，依赖在前），所以一个"扩展语言包"可以排在
// 基础语言后面覆盖它 —— 例如工具链插件接管 C/C++ 的路径与选项，而语法高亮仍
// 由语言插件提供。
//
// 只有被声明为 *primary*（primaryFor 非空）的插件才回答 languageId /
// switchHeaderSource；前者决定 LSP 会话是否接纳这类文件，后者是编辑器命令。
// 依赖同一主语言的插件（例如 Rust 工具链插件依赖 Rust 语言插件）不重复声明
// 主语言，否则同一文件会有两个所有者。

#pragma once

#include <QObject>  // for Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

class LanguageHighlighter;

class LanguageSupport {
public:
    virtual ~LanguageSupport() = default;

    /// 该语言支持的语言 id（"c"、"cpp"、"rust"、"go" ...）。语言 id 同时是
    /// 依赖图上的一种"能力"：别的插件可以 dependencies: ["lang-cpp"]。
    [[nodiscard]] virtual QStringList languages() const = 0;

    /// 认领的文件后缀（不带点，小写），例如 {"cpp","cc","cxx","hpp"}。
    [[nodiscard]] virtual QStringList fileExtensions() const = 0;

    /// 若本插件是某个语言的主实现（负责 languageId 与头/源切换），返回该
    /// 语言 id；否则返回空。同一语言至多一个主实现是配置错误，宿主只认
    /// 加载顺序里的第一个。
    [[nodiscard]] virtual QString primaryLanguage() const { return {}; }

    /// 可选：额外的文件识别规则（没有后缀的文件名之类）。
    [[nodiscard]] virtual bool claimsFile(const QString& /*filePath*/) const
    {
        return false;
    }

    /// 展示用语言名（"C"、"C++"），状态栏显示。
    [[nodiscard]] virtual QString displayName() const = 0;

    /// 交给 LSP 的 languageId。只有主实现会被问。
    [[nodiscard]] virtual QString languageIdForFile(const QString& /*filePath*/) const
    {
        return {};
    }

    /// 头文件 ↔ 源文件切换（C/C++ 专有）。返回空表示不支持。
    [[nodiscard]] virtual QString switchHeaderSource(const QString& /*filePath*/) const
    {
        return {};
    }

    /// 生成一个高亮器实例；宿主传入的 `textDocument` 是一个
    /// QTextDocument* 的裸指针（接口本身不包含 Qt Widgets 头文件）。
    /// 返回 nullptr = 该语言不着色，按纯文本显示。
    [[nodiscard]] virtual LanguageHighlighter* createHighlighter(
        void* /*textDocument*/) const
    {
        return nullptr;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::LanguageSupport,
                    "org.lightcpp.LanguageSupport/1.0")
