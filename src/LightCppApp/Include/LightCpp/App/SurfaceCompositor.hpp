// SurfaceCompositor — unified surface backdrop painting, inheritance, caching,
// contrast/scrim guards, and optional OS blur hints (UI-02, UI-04, UI-05).

#pragma once

#include "LightCpp/Plugin/SurfaceRole.hpp"

#include <QColor>
#include <QMap>
#include <QObject>
#include <QPixmap>
#include <QRect>
#include <QString>

class QPainter;
class QWidget;

namespace LightCpp::Plugin {
class PluginManager;
}

namespace LightCpp::App {

class SurfaceCompositor : public QObject {
    Q_OBJECT
public:
    struct Configuration {
        LightCpp::Plugin::WindowRenderMode renderMode =
            LightCpp::Plugin::WindowRenderMode::Opaque;
        double windowOpacity = 1.0;
        bool enableOsBlur = false;
        QMap<LightCpp::Plugin::SurfaceRole, LightCpp::Plugin::SurfaceRoleStyle>
            styles;
    };

    explicit SurfaceCompositor(QObject* parent = nullptr);
    ~SurfaceCompositor() override = default;

    void setConfiguration(const Configuration& config);
    [[nodiscard]] const Configuration& configuration() const { return config_; }

    void setPluginManager(LightCpp::Plugin::PluginManager* manager);

    void setSurfaceStyle(LightCpp::Plugin::SurfaceRole role,
                         const LightCpp::Plugin::SurfaceRoleStyle& style);
    [[nodiscard]] LightCpp::Plugin::SurfaceRoleStyle
    surfaceStyle(LightCpp::Plugin::SurfaceRole role) const;
    [[nodiscard]] LightCpp::Plugin::SurfaceRoleStyle
    effectiveStyle(LightCpp::Plugin::SurfaceRole role) const;
    [[nodiscard]] bool hasCustomVisuals(
        LightCpp::Plugin::SurfaceRole role) const;

    /// Paint a surface backdrop respecting inheritance, fit mode, tint scrim,
    /// blur caching, and fault-isolated plugin background providers.
    /// Returns true if a custom backdrop was painted.
    bool paintSurface(QPainter& painter, const QRect& targetRect,
                      LightCpp::Plugin::SurfaceRole role,
                      const QColor& fallbackBase,
                      const QColor& foregroundColor);

    /// Clear cached scaled/blurred backdrop pixmaps.
    void clearCache();

    /// WCAG relative luminance & contrast ratio helpers (UI-04).
    [[nodiscard]] static double relativeLuminance(const QColor& color);
    [[nodiscard]] static double contrastRatio(const QColor& a, const QColor& b);
    /// Ensures the scrim tint achieves at least `minContrast` against `fg`.
    [[nodiscard]] static QColor ensureReadableScrim(const QColor& baseTint,
                                                    const QColor& fg,
                                                    double minContrast = 4.5);

    /// Best-effort native OS blur hint (Windows DWM Mica/Acrylic when available).
    static bool applyOsBlurHint(QWidget* window, bool enable, bool isDark);

    /// Helper: parse #RRGGBB / #AARRGGBB safely with fallback.
    [[nodiscard]] static QColor parseColorOr(const QString& raw,
                                             const QColor& fallback);

private:
    [[nodiscard]] QPixmap loadScaledBackdrop(
        const QString& imagePath, const QSize& size,
        LightCpp::Plugin::SurfaceFitMode fitMode, int blurRadius);

    Configuration config_;
    LightCpp::Plugin::PluginManager* pluginManager_ = nullptr;
    QMap<QString, QPixmap> cache_;
};

}  // namespace LightCpp::App
