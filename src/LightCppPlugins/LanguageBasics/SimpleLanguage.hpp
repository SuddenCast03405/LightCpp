// SimpleLanguage — 一个不需要语法着色、只需要"认领文件"的语言插件实现。
//
// Rust / Go / Zig / Python 的文件识别、languageId、状态栏名称都只是数据，
// 所以四个插件共用这一个实现类：各自由一个极小的 .cpp 提供语言表，模板函数
// 把表实例化成带 Q_PLUGIN_METADATA 的类。着色可选：描述符里给了 highlighter
// 工厂才创建高亮器，没给（Rust/Go/Zig/Python）就返回 nullptr，编辑器会按
// 纯文本显示 —— 这正是"没有插件提供高亮就不着色"的行为。

#pragma once

#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QTextDocument;

namespace LightCpp::Plugins::Basics {

/// 生成高亮器的工厂：宿主交来 QTextDocument*（接口里是 void*），插件返回
/// 一个已挂到该文档上的实例。留空 = 该语言不着色。
using HighlighterFactory =
    std::function<LightCpp::Plugin::LanguageHighlighter*(QTextDocument*)>;

struct LanguageDescriptor {
    const char* pluginName;      ///< 显示名
    const char* version;
    QStringList languages;       ///< 语言 id
    QString primaryLanguage;     ///< 主语言 id
    QStringList extensions;      ///< 认领的后缀
    QString displayName;         ///< 状态栏文字
    QString languageId;          ///< 交给 LSP 的 languageId
    HighlighterFactory highlighter;  ///< 可选：语法着色
};

class SimpleLanguage : public QObject,
                       public LightCpp::Plugin::Plugin,
                       public LightCpp::Plugin::LanguageSupport {
    Q_OBJECT
public:
    explicit SimpleLanguage(LanguageDescriptor descriptor);
    ~SimpleLanguage() override = default;

    QString name() const override
    {
        return QString::fromLatin1(descriptor_.pluginName);
    }
    QString version() const override
    {
        return QString::fromLatin1(descriptor_.version);
    }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override;
    void shutdown() override { services_ = nullptr; }

    QStringList languages() const override { return descriptor_.languages; }
    QStringList fileExtensions() const override
    {
        return descriptor_.extensions;
    }
    QString primaryLanguage() const override
    {
        return descriptor_.primaryLanguage;
    }
    QString displayName() const override { return descriptor_.displayName; }
    QString languageIdForFile(const QString&) const override
    {
        return descriptor_.languageId;
    }
    LightCpp::Plugin::LanguageHighlighter* createHighlighter(
        void* textDocument) const override
    {
        return descriptor_.highlighter
                   ? descriptor_.highlighter(
                         static_cast<QTextDocument*>(textDocument))
                   : nullptr;
    }

private:
    LanguageDescriptor descriptor_;
    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

/// 每个插件自己的 .cpp 里手写这个类（宏里放 Q_PLUGIN_METADATA 会让
/// moc 的位置变得难以诊断，5 行代码不值得冒这个险）：
///
///   class RustLanguagePlugin final : public SimpleLanguage {
///       Q_OBJECT
///       Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
///       Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)
///   public:
///       RustLanguagePlugin() : SimpleLanguage(rustDescriptor()) {}
///   };

}  // namespace LightCpp::Plugins::Basics
