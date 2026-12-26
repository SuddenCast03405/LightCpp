#include "LightCpp/App/SurfaceCompositor.hpp"

#include "LightCpp/Plugin/PluginManager.hpp"

#include <QColor>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QWidget>

#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <windows.h>
#endif

namespace LightCpp::App {
namespace {

double linearizeChannel(double c)
{
    return (c <= 0.03928) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

QImage boxBlurApprox(const QImage& src, int radius)
{
    if (radius <= 0 || src.isNull()) {
        return src;
    }
    const int factor = std::clamp(radius / 2, 2, 16);
    const int w = std::max(1, src.width() / factor);
    const int h = std::max(1, src.height() / factor);
    const QImage down = src.scaled(w, h, Qt::IgnoreAspectRatio,
                                   Qt::SmoothTransformation);
    return down.scaled(src.size(), Qt::IgnoreAspectRatio,
                       Qt::SmoothTransformation);
}

}  // namespace

SurfaceCompositor::SurfaceCompositor(QObject* parent)
    : QObject(parent)
{
}

void SurfaceCompositor::setConfiguration(const Configuration& config)
{
    config_ = config;
    config_.windowOpacity = std::clamp(config_.windowOpacity, 0.1, 1.0);
    clearCache();
}

void SurfaceCompositor::setPluginManager(
    LightCpp::Plugin::PluginManager* manager)
{
    pluginManager_ = manager;
    clearCache();
}

void SurfaceCompositor::setSurfaceStyle(
    LightCpp::Plugin::SurfaceRole role,
    const LightCpp::Plugin::SurfaceRoleStyle& style)
{
    config_.styles.insert(role, style);
    clearCache();
}

LightCpp::Plugin::SurfaceRoleStyle
SurfaceCompositor::surfaceStyle(LightCpp::Plugin::SurfaceRole role) const
{
    return config_.styles.value(role);
}

LightCpp::Plugin::SurfaceRoleStyle
SurfaceCompositor::effectiveStyle(LightCpp::Plugin::SurfaceRole role) const
{
    const auto direct = config_.styles.value(role);
    if (role == LightCpp::Plugin::SurfaceRole::Window) {
        return direct;
    }
    if (!direct.inheritGlobalBackground) {
        return direct;
    }
    const auto global =
        config_.styles.value(LightCpp::Plugin::SurfaceRole::Window);
    LightCpp::Plugin::SurfaceRoleStyle merged = direct;
    if (merged.backgroundImage.isEmpty() && !global.backgroundImage.isEmpty()) {
        merged.backgroundImage = global.backgroundImage;
        merged.fitMode = global.fitMode;
        if (merged.blurRadius == 0) {
            merged.blurRadius = global.blurRadius;
        }
    }
    if (merged.tintColor.isEmpty() && !global.tintColor.isEmpty()) {
        merged.tintColor = global.tintColor;
    }
    return merged;
}

bool SurfaceCompositor::hasCustomVisuals(
    LightCpp::Plugin::SurfaceRole role) const
{
    if (config_.renderMode != LightCpp::Plugin::WindowRenderMode::Opaque) {
        return true;
    }
    if (effectiveStyle(role).hasCustomVisuals()) {
        return true;
    }
    if (pluginManager_ != nullptr
        && !pluginManager_->activeSurfaceBackdrop(role).isEmpty()) {
        return true;
    }
    return false;
}

void SurfaceCompositor::clearCache()
{
    cache_.clear();
}

double SurfaceCompositor::relativeLuminance(const QColor& color)
{
    const double r = linearizeChannel(color.redF());
    const double g = linearizeChannel(color.greenF());
    const double b = linearizeChannel(color.blueF());
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

double SurfaceCompositor::contrastRatio(const QColor& a, const QColor& b)
{
    const double l1 = relativeLuminance(a);
    const double l2 = relativeLuminance(b);
    const double hi = std::max(l1, l2);
    const double lo = std::min(l1, l2);
    return (hi + 0.05) / (lo + 0.05);
}

QColor SurfaceCompositor::ensureReadableScrim(const QColor& baseTint,
                                              const QColor& fg,
                                              double minContrast)
{
    QColor result = baseTint.isValid() ? baseTint : QColor(0, 0, 0, 0);
    if (!fg.isValid()) {
        return result;
    }
    const double fgLum = relativeLuminance(fg);
    const QColor scrimBase =
        fgLum > 0.5 ? QColor(16, 18, 24) : QColor(248, 249, 251);
    const QColor worstCaseBackdrop =
        fgLum > 0.5 ? QColor(255, 255, 255) : QColor(0, 0, 0);
    QColor blended(result.red(), result.green(), result.blue());
    double alpha = result.alphaF();
    if (!baseTint.isValid() || alpha < 0.01
        || contrastRatio(blended, fg) < minContrast) {
        blended = scrimBase;
    }
    for (int step = 0; step < 14; ++step) {
        const double inv = 1.0 - alpha;
        const QColor composite(
            std::clamp(static_cast<int>(std::lround(
                           blended.red() * alpha + worstCaseBackdrop.red() * inv)),
                       0, 255),
            std::clamp(static_cast<int>(std::lround(
                           blended.green() * alpha + worstCaseBackdrop.green() * inv)),
                       0, 255),
            std::clamp(static_cast<int>(std::lround(
                           blended.blue() * alpha + worstCaseBackdrop.blue() * inv)),
                       0, 255));
        if (contrastRatio(composite, fg) >= minContrast) {
            break;
        }
        alpha = std::min(0.92, alpha + 0.08);
    }
    blended.setAlphaF(alpha);
    return blended;
}

QColor SurfaceCompositor::parseColorOr(const QString& raw,
                                       const QColor& fallback)
{
    if (raw.trimmed().isEmpty()) {
        return fallback;
    }
    const QColor parsed(raw.trimmed());
    return parsed.isValid() ? parsed : fallback;
}

QPixmap SurfaceCompositor::loadScaledBackdrop(
    const QString& imagePath, const QSize& size,
    LightCpp::Plugin::SurfaceFitMode fitMode, int blurRadius)
{
    if (imagePath.isEmpty() || !size.isValid() || size.width() <= 0
        || size.height() <= 0) {
        return {};
    }
    const QString key = QStringLiteral("%1|%2x%3|%4|%5")
                            .arg(imagePath)
                            .arg(size.width())
                            .arg(size.height())
                            .arg(static_cast<int>(fitMode))
                            .arg(blurRadius);
    if (cache_.contains(key)) {
        return cache_.value(key);
    }
    if (!QFileInfo::exists(imagePath)) {
        return {};
    }
    QImage image(imagePath);
    if (image.isNull()) {
        return {};
    }
    QImage prepared;
    switch (fitMode) {
    case LightCpp::Plugin::SurfaceFitMode::Fill:
        prepared = image.scaled(size, Qt::KeepAspectRatioByExpanding,
                                Qt::SmoothTransformation);
        if (prepared.size() != size) {
            const int x = std::max(0, (prepared.width() - size.width()) / 2);
            const int y = std::max(0, (prepared.height() - size.height()) / 2);
            prepared = prepared.copy(x, y, size.width(), size.height());
        }
        break;
    case LightCpp::Plugin::SurfaceFitMode::Fit:
        prepared = image.scaled(size, Qt::KeepAspectRatio,
                                Qt::SmoothTransformation);
        break;
    case LightCpp::Plugin::SurfaceFitMode::Stretch:
        prepared = image.scaled(size, Qt::IgnoreAspectRatio,
                                Qt::SmoothTransformation);
        break;
    case LightCpp::Plugin::SurfaceFitMode::Tile:
        prepared = image;
        break;
    }
    if (blurRadius > 0) {
        prepared = boxBlurApprox(prepared, blurRadius);
    }
    const QPixmap pixmap = QPixmap::fromImage(prepared);
    if (cache_.size() > 24) {
        cache_.clear();
    }
    cache_.insert(key, pixmap);
    return pixmap;
}

bool SurfaceCompositor::paintSurface(QPainter& painter,
                                     const QRect& targetRect,
                                     LightCpp::Plugin::SurfaceRole role,
                                     const QColor& fallbackBase,
                                     const QColor& foregroundColor)
{
    if (!targetRect.isValid()) {
        return false;
    }
    if (!hasCustomVisuals(role)) {
        return false;
    }

    painter.save();
    painter.setClipRect(targetRect);

    LightCpp::Plugin::SurfaceRoleStyle style = effectiveStyle(role);
    bool paintedByPlugin = false;
    if (pluginManager_ != nullptr) {
        const auto spec = pluginManager_->activeSurfaceBackdrop(role);
        if (!spec.isEmpty() && !style.hasCustomVisuals()) {
            style = spec.style;
        }
        paintedByPlugin =
            pluginManager_->safePaintSurfaceBackdrop(painter, targetRect, role);
    }

    const double surfaceAlpha = style.clampedOpacity();
    QColor base = parseColorOr(style.tintColor, fallbackBase);
    if (!base.isValid()) {
        base = fallbackBase;
    }
    if (config_.renderMode
        == LightCpp::Plugin::WindowRenderMode::BackdropTranslucentContentOpaque) {
        base.setAlphaF(std::clamp(surfaceAlpha * config_.windowOpacity, 0.0, 1.0));
    } else if (config_.renderMode
               == LightCpp::Plugin::WindowRenderMode::WindowTranslucent) {
        base.setAlphaF(surfaceAlpha);
    }

    if (!paintedByPlugin) {
        painter.fillRect(targetRect, base);
        if (!style.backgroundImage.isEmpty()) {
            const QPixmap pix = loadScaledBackdrop(
                style.backgroundImage, targetRect.size(), style.fitMode,
                style.clampedBlurRadius());
            if (!pix.isNull()) {
                painter.setOpacity(surfaceAlpha);
                if (style.fitMode == LightCpp::Plugin::SurfaceFitMode::Tile) {
                    painter.drawTiledPixmap(targetRect, pix);
                } else {
                    const int dx =
                        (targetRect.width() - pix.width()) / 2;
                    const int dy =
                        (targetRect.height() - pix.height()) / 2;
                    painter.drawPixmap(targetRect.x() + std::max(0, dx),
                                       targetRect.y() + std::max(0, dy), pix);
                }
                painter.setOpacity(1.0);
                // Add a gentle readability scrim when an image sits under text.
                if (foregroundColor.isValid()) {
                    const QColor scrim = ensureReadableScrim(
                        parseColorOr(style.tintColor, QColor(0, 0, 0, 64)),
                        foregroundColor, 4.5);
                    if (scrim.alpha() > 0) {
                        painter.fillRect(targetRect, scrim);
                    }
                }
            }
        }
    }

    painter.restore();
    return true;
}

bool SurfaceCompositor::applyOsBlurHint(QWidget* window, bool enable,
                                        bool isDark)
{
    if (window == nullptr) {
        return false;
    }
#ifdef Q_OS_WIN
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd == nullptr) {
        return false;
    }
    const BOOL darkValue = isDark ? TRUE : FALSE;
    // DWMWA_USE_IMMERSIVE_DARK_MODE (20)
    DwmSetWindowAttribute(hwnd, 20, &darkValue, sizeof(darkValue));
    // DWMWA_SYSTEMBACKDROP_TYPE (38): 2 = Mica, 1 = None
    const int backdropType = enable ? 2 : 1;
    const HRESULT hr = DwmSetWindowAttribute(hwnd, 38, &backdropType,
                                             sizeof(backdropType));
    return SUCCEEDED(hr);
#else
    Q_UNUSED(enable);
    Q_UNUSED(isDark);
    return false;
#endif
}

}  // namespace LightCpp::App
