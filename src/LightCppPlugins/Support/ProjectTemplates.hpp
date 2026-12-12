// ProjectTemplates — 每个工程格式插件都实现的一小段"创建项目"逻辑。
//
// 模板内容直接内联在这里，而不是放到模板目录里：一个 Cargo 包只需要
// Cargo.toml 与 src/main.rs 两个文件，模板目录会让分发多一层资源路径
// （插件是 .so，找不到自己的数据目录），收益不如内联。

#pragma once

#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"

#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Support {

/// 一个文件模板。
inline LightCpp::Plugin::ProjectTemplateFile file(const QString& relative,
                                                  const QString& contents)
{
    LightCpp::Plugin::ProjectTemplateFile out;
    out.relativePath = relative;
    out.contents = contents;
    return out;
}

inline LightCpp::Plugin::ProjectTemplateDefinition makeTemplate(
    const QString& name, const QString& description,
    const QString& suggestedDirectory, const QString& openAfterCreate,
    const QString& projectDescriptor,
    const QVector<LightCpp::Plugin::ProjectTemplateFile>& files)
{
    LightCpp::Plugin::ProjectTemplateDefinition t;
    t.name = name;
    t.description = description;
    t.suggestedDirectory = suggestedDirectory;
    t.openAfterCreate = openAfterCreate;
    t.projectDescriptor = projectDescriptor;
    t.files = files;
    return t;
}

/// Fill the chooser metadata without making every template literal carry a
/// second block of assignments.
inline LightCpp::Plugin::ProjectTemplateDefinition& describe(
    LightCpp::Plugin::ProjectTemplateDefinition& t, const QString& language,
    const QStringList& platforms, const QStringList& tags,
    const QString& icon, bool needsKit = true)
{
    t.language = language;
    t.platforms = platforms;
    t.tags = tags;
    t.icon = icon;
    t.needsKit = needsKit;
    return t;
}

}  // namespace LightCpp::Plugins::Support
