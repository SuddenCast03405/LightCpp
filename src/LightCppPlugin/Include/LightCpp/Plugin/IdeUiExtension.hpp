// IdeUiExtension — unified area mounting extension point with SurfaceContext (API-04).

#pragma once

#include "LightCpp/Plugin/SurfaceRole.hpp"

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

class QWidget;

namespace LightCpp::Plugin {

class IdeUiExtension {
public:
    virtual ~IdeUiExtension() = default;

    enum class Area {
        StartupPage,   ///< 启动页
        Editor,        ///< 编辑区（Central）
        LeftSideBar,   ///< 左侧栏
        RightSideBar,  ///< 右侧栏
        BottomBar,     ///< 底部栏
        StatusBar,     ///< 状态栏右端
        TitleBar,      ///< 可选无边框自绘标题栏扩展槽位（UI-06 / API-04）
    };

    enum class Slot {
        Replace,  ///< 替换核心默认（同一区域只有一个替换者生效）
        Append,   ///< 追加（侧边栏的额外一页、状态栏的额外标签）
    };

    /// Background / theme context passed to extensions so mounted widgets blend
    /// cleanly with translucent and themed host surfaces (API-04).
    struct SurfaceContext {
        SurfaceRole role = SurfaceRole::Window;
        QString filePath;
        QString themeId = QStringLiteral("default");
        bool isDarkTheme = false;
        WindowRenderMode renderMode = WindowRenderMode::Opaque;
        double windowOpacity = 1.0;
        SurfaceRoleStyle surfaceStyle;
        QMap<QString, QString> colorTokens;
    };

    [[nodiscard]] virtual Area area() const = 0;
    [[nodiscard]] virtual Slot slot() const { return Slot::Append; }
    [[nodiscard]] virtual QString label() const = 0;
    [[nodiscard]] virtual QStringList fileExtensions() const { return {}; }
    [[nodiscard]] virtual QWidget* createWidget(QWidget* parent,
                                                const QString& context) = 0;

    /// Surface-aware factory; defaults to createWidget(parent, context.filePath).
    [[nodiscard]] virtual QWidget*
    createWidgetForSurface(QWidget* parent, const SurfaceContext& context)
    {
        return createWidget(parent, context.filePath);
    }

    /// Notified when the active theme, render mode or surface backdrop changes.
    virtual void onSurfaceContextChanged(const SurfaceContext& context)
    {
        Q_UNUSED(context);
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::IdeUiExtension,
                    "org.lightcpp.IdeUiExtension/1.0")
