// LanguageHighlighter — 插件提供语法高亮的最小接口（Qt Widgets 版）。
//
// 插件继承 QSyntaxHighlighter 并实现本接口；宿主只看到一个 QObject。
// 放在独立的头文件里，是为了让 LanguageSupport.hpp 保持"零 Qt Widgets"
// —— 依赖图、插件清单这些只在 Qt Core 下工作的代码也要能包含它。
//
// 约定：createHighlighter() 返回的实例必须已经挂到 document 上
// （通常就是把 document 交给 QSyntaxHighlighter 的构造函数）。

#pragma once

#include <QObject>

namespace LightCpp::Plugin {

class LanguageHighlighter : public QObject {
    Q_OBJECT
public:
    explicit LanguageHighlighter(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~LanguageHighlighter() override = default;

    /// 显示用的名字（"C/C++"），仅用于日志与调试。
    [[nodiscard]] virtual QString highlighterName() const = 0;
};

}  // namespace LightCpp::Plugin
