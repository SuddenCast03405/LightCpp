// SurfaceRole — unified surface role taxonomy and styling contract (UI-04).
//
// Qt6::Core only: colours stay QString values so LightCppPlugin never links
// Qt6::Gui or Qt6::Widgets.

#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>

#include <algorithm>

namespace LightCpp::Plugin {

enum class SurfaceRole {
    Window,
    TitleBar,
    MenuBar,
    IconRail,
    LeftSideBar,
    RightSideBar,
    Editor,
    LineNumberGutter,
    BottomPanel,
    OutputText,
    StatusBar,
    Popup,
    Toast,
};

enum class SurfaceFitMode {
    Fill,
    Fit,
    Tile,
    Stretch,
};

enum class WindowRenderMode {
    Opaque,
    WindowTranslucent,
    BackdropTranslucentContentOpaque,
};

struct SurfaceRoleStyle {
    QString backgroundImage;
    SurfaceFitMode fitMode = SurfaceFitMode::Fill;
    double opacity = 1.0;
    QString tintColor;
    int blurRadius = 0;
    bool inheritGlobalBackground = true;

    [[nodiscard]] double clampedOpacity() const
    {
        return std::clamp(opacity, 0.0, 1.0);
    }

    [[nodiscard]] int clampedBlurRadius() const
    {
        return std::clamp(blurRadius, 0, 128);
    }

    [[nodiscard]] bool hasCustomVisuals() const
    {
        return !backgroundImage.trimmed().isEmpty()
               || clampedOpacity() < 0.999
               || !tintColor.trimmed().isEmpty()
               || clampedBlurRadius() > 0;
    }

    [[nodiscard]] QJsonObject toJson() const;
    [[nodiscard]] static SurfaceRoleStyle fromJson(const QJsonObject& object);
};

[[nodiscard]] inline QList<SurfaceRole> allSurfaceRoles()
{
    return {
        SurfaceRole::Window,
        SurfaceRole::TitleBar,
        SurfaceRole::MenuBar,
        SurfaceRole::IconRail,
        SurfaceRole::LeftSideBar,
        SurfaceRole::RightSideBar,
        SurfaceRole::Editor,
        SurfaceRole::LineNumberGutter,
        SurfaceRole::BottomPanel,
        SurfaceRole::OutputText,
        SurfaceRole::StatusBar,
        SurfaceRole::Popup,
        SurfaceRole::Toast,
    };
}

[[nodiscard]] inline QString surfaceRoleToId(SurfaceRole role)
{
    switch (role) {
    case SurfaceRole::Window:           return QStringLiteral("window");
    case SurfaceRole::TitleBar:         return QStringLiteral("titleBar");
    case SurfaceRole::MenuBar:          return QStringLiteral("menuBar");
    case SurfaceRole::IconRail:         return QStringLiteral("iconRail");
    case SurfaceRole::LeftSideBar:      return QStringLiteral("leftSideBar");
    case SurfaceRole::RightSideBar:     return QStringLiteral("rightSideBar");
    case SurfaceRole::Editor:           return QStringLiteral("editor");
    case SurfaceRole::LineNumberGutter: return QStringLiteral("lineNumberGutter");
    case SurfaceRole::BottomPanel:      return QStringLiteral("bottomPanel");
    case SurfaceRole::OutputText:       return QStringLiteral("outputText");
    case SurfaceRole::StatusBar:        return QStringLiteral("statusBar");
    case SurfaceRole::Popup:            return QStringLiteral("popup");
    case SurfaceRole::Toast:            return QStringLiteral("toast");
    }
    return QStringLiteral("window");
}

[[nodiscard]] inline SurfaceRole surfaceRoleFromId(const QString& raw,
                                                   bool* ok = nullptr)
{
    const QString key = raw.trimmed().toLower();
    if (ok != nullptr) {
        *ok = true;
    }
    if (key == QLatin1String("window")) return SurfaceRole::Window;
    if (key == QLatin1String("titlebar") || key == QLatin1String("title_bar")) {
        return SurfaceRole::TitleBar;
    }
    if (key == QLatin1String("menubar") || key == QLatin1String("menu_bar")) {
        return SurfaceRole::MenuBar;
    }
    if (key == QLatin1String("iconrail") || key == QLatin1String("icon_rail")) {
        return SurfaceRole::IconRail;
    }
    if (key == QLatin1String("leftsidebar")
        || key == QLatin1String("left_side_bar")) {
        return SurfaceRole::LeftSideBar;
    }
    if (key == QLatin1String("rightsidebar")
        || key == QLatin1String("right_side_bar")) {
        return SurfaceRole::RightSideBar;
    }
    if (key == QLatin1String("editor")) return SurfaceRole::Editor;
    if (key == QLatin1String("linenumbergutter")
        || key == QLatin1String("line_number_gutter")
        || key == QLatin1String("gutter")) {
        return SurfaceRole::LineNumberGutter;
    }
    if (key == QLatin1String("bottompanel")
        || key == QLatin1String("bottom_panel")
        || key == QLatin1String("outputpanel")) {
        return SurfaceRole::BottomPanel;
    }
    if (key == QLatin1String("outputtext")
        || key == QLatin1String("output_text")) {
        return SurfaceRole::OutputText;
    }
    if (key == QLatin1String("statusbar")
        || key == QLatin1String("status_bar")) {
        return SurfaceRole::StatusBar;
    }
    if (key == QLatin1String("popup")) return SurfaceRole::Popup;
    if (key == QLatin1String("toast")) return SurfaceRole::Toast;
    if (ok != nullptr) {
        *ok = false;
    }
    return SurfaceRole::Window;
}

[[nodiscard]] inline QString surfaceFitModeToId(SurfaceFitMode mode)
{
    switch (mode) {
    case SurfaceFitMode::Fill:    return QStringLiteral("fill");
    case SurfaceFitMode::Fit:     return QStringLiteral("fit");
    case SurfaceFitMode::Tile:    return QStringLiteral("tile");
    case SurfaceFitMode::Stretch: return QStringLiteral("stretch");
    }
    return QStringLiteral("fill");
}

[[nodiscard]] inline SurfaceFitMode surfaceFitModeFromId(const QString& raw,
                                                         bool* ok = nullptr)
{
    const QString key = raw.trimmed().toLower();
    if (ok != nullptr) {
        *ok = true;
    }
    if (key == QLatin1String("fill") || key == QLatin1String("cover")) {
        return SurfaceFitMode::Fill;
    }
    if (key == QLatin1String("fit") || key == QLatin1String("contain")) {
        return SurfaceFitMode::Fit;
    }
    if (key == QLatin1String("tile") || key == QLatin1String("repeat")) {
        return SurfaceFitMode::Tile;
    }
    if (key == QLatin1String("stretch")) {
        return SurfaceFitMode::Stretch;
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return SurfaceFitMode::Fill;
}

[[nodiscard]] inline QString windowRenderModeToId(WindowRenderMode mode)
{
    switch (mode) {
    case WindowRenderMode::Opaque:
        return QStringLiteral("opaque");
    case WindowRenderMode::WindowTranslucent:
        return QStringLiteral("windowTranslucent");
    case WindowRenderMode::BackdropTranslucentContentOpaque:
        return QStringLiteral("backdropTranslucentContentOpaque");
    }
    return QStringLiteral("opaque");
}

[[nodiscard]] inline WindowRenderMode windowRenderModeFromId(const QString& raw,
                                                             bool* ok = nullptr)
{
    const QString key = raw.trimmed().toLower();
    if (ok != nullptr) {
        *ok = true;
    }
    if (key == QLatin1String("opaque")) {
        return WindowRenderMode::Opaque;
    }
    if (key == QLatin1String("windowtranslucent")
        || key == QLatin1String("window_translucent")
        || key == QLatin1String("translucent")) {
        return WindowRenderMode::WindowTranslucent;
    }
    if (key == QLatin1String("backdroptranslucentcontentopaque")
        || key == QLatin1String("backdrop_translucent_content_opaque")
        || key == QLatin1String("acrylic")
        || key == QLatin1String("glass")) {
        return WindowRenderMode::BackdropTranslucentContentOpaque;
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return WindowRenderMode::Opaque;
}

inline QJsonObject SurfaceRoleStyle::toJson() const
{
    QJsonObject obj;
    if (!backgroundImage.isEmpty()) {
        obj.insert(QStringLiteral("backgroundImage"), backgroundImage);
    }
    obj.insert(QStringLiteral("fitMode"), surfaceFitModeToId(fitMode));
    obj.insert(QStringLiteral("opacity"), clampedOpacity());
    if (!tintColor.isEmpty()) {
        obj.insert(QStringLiteral("tintColor"), tintColor);
    }
    obj.insert(QStringLiteral("blurRadius"), clampedBlurRadius());
    obj.insert(QStringLiteral("inheritGlobalBackground"), inheritGlobalBackground);
    return obj;
}

inline SurfaceRoleStyle SurfaceRoleStyle::fromJson(const QJsonObject& object)
{
    SurfaceRoleStyle style;
    style.backgroundImage =
        object.value(QStringLiteral("backgroundImage")).toString().trimmed();
    if (object.contains(QStringLiteral("fitMode"))) {
        style.fitMode = surfaceFitModeFromId(
            object.value(QStringLiteral("fitMode")).toString());
    }
    if (object.contains(QStringLiteral("opacity"))) {
        style.opacity = std::clamp(
            object.value(QStringLiteral("opacity")).toDouble(1.0), 0.0, 1.0);
    }
    style.tintColor =
        object.value(QStringLiteral("tintColor")).toString().trimmed();
    if (object.contains(QStringLiteral("blurRadius"))) {
        style.blurRadius = std::clamp(
            object.value(QStringLiteral("blurRadius")).toInt(0), 0, 128);
    }
    if (object.contains(QStringLiteral("inheritGlobalBackground"))) {
        style.inheritGlobalBackground =
            object.value(QStringLiteral("inheritGlobalBackground")).toBool(true);
    }
    return style;
}

}  // namespace LightCpp::Plugin
