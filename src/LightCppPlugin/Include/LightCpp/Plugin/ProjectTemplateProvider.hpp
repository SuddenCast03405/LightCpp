// ProjectTemplateProvider — "创建项目"菜单条目的来源。
//
// 核心没有"新建 C++ 项目"这种条目：菜单里出现的每一项都由声明了语言的
// 插件提供。插件给出模板名、说明和要写入的文件，宿主负责询问目录、处理
// 覆盖确认、写出文件，然后打开刚创建的项目。
//
// 与 ProjectBackend 的分工：
//   ProjectBackend        —— 打开/构建一个已存在的工程描述文件
//   ProjectTemplateProvider —— 从零写出一组文件（Cargo.toml + src/main.rs、
//                             go.mod + main.go、build.zig + src/main.zig ...）

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace LightCpp::Plugin {

/// 模板要写出的一个文件。
struct ProjectTemplateFile {
    /// 相对项目根目录的路径（"src/main.rs"）。不允许绝对路径或 ".."。
    QString relativePath;
    /// 文件内容（UTF-8 文本）。
    QString contents;
};

/// 一个可创建的项目模板。
struct ProjectTemplate {
    /// 菜单里显示的基名："C++ 控制台程序"。
    QString name;
    /// 一句话说明，作为菜单项的 tooltip。
    QString description;
    /// 项目目录的默认建议名（"hello-rust"）。
    QString suggestedDirectory;
    /// 创建后打开哪个文件（相对路径），空表示只用文件夹打开。
    QString openAfterCreate;
    /// 交付给 ProjectBackend 的项目描述文件名（"Cargo.toml"），用于
    /// 判定创建完成后该走哪个后端。空表示纯文件夹项目。
    QString projectDescriptor;
    QVector<ProjectTemplateFile> files;
};

class ProjectTemplateProvider {
public:
    virtual ~ProjectTemplateProvider() = default;

    /// 本插件负责的语言 id（与 LanguageSupport::languages() 对应）。
    [[nodiscard]] virtual QStringList languages() const = 0;

    /// 本插件提供的模板。宿主会为每个模板生成一个菜单项和一个命令 id
    /// （"<plugin id>.new.<name>"），插件无需自己注册命令。
    [[nodiscard]] virtual QVector<ProjectTemplate> templates() const = 0;
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::ProjectTemplateProvider,
                    "org.lightcpp.ProjectTemplateProvider/1.0")
