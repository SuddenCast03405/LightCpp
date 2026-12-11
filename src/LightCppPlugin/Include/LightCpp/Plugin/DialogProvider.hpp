// DialogProvider — 打开 / 保存 / 另存为 / 选择文件夹 对话框的替换点。
//
// 核心的默认实现是 QFileDialog。插件可以整体接管某一类对话框，例如：
//   * 一个"远程/容器文件系统"插件，用自己的浏览器选择远端路径；
//   * 一个"模板化保存"插件，保存时要求先选模板；
//   * 一个平台集成插件，用系统原生的选择器替代 Qt 自绘的那个。
//
// 返回空字符串 = 用户在对话框里取消。核心只在插件返回非空时才继续保存/
// 打开流程，所以替换实现必须自己完成"选好了/取消了"的判断。

#pragma once

#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// 对话框的调用上下文。
struct FileDialogRequest {
    enum class Kind { OpenFile, SaveFile, OpenFolder };

    Kind kind = Kind::OpenFile;
    QString title;             ///< 窗口标题（已本地化）
    QString initialPath;       ///< 初始目录或文件
    QStringList filters;       ///< "C++ files (*.cpp *.hpp)"，可空
    QString selectedFilter;    ///< 当前过滤器
    bool confirmOverwrite = false;
};

class DialogProvider {
public:
    virtual ~DialogProvider() = default;

    /// 是否接管这一类对话框。
    [[nodiscard]] virtual bool handles(FileDialogRequest::Kind kind) const = 0;

    /// 显示对话框，返回选中的路径（保存/打开时是文件，OpenFolder 时是目录）。
    /// 取消返回空。
    [[nodiscard]] virtual QString selectPath(const FileDialogRequest& request) = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::DialogProvider,
                    "org.lightcpp.DialogProvider/1.0")
