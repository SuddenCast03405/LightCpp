// SurfaceBackgroundProvider — custom surface backdrop assets and paint hooks (API-02).

#pragma once

#include "LightCpp/Plugin/SurfaceRole.hpp"

#include <QObject>
#include <QRect>
#include <QString>

class QPainter;

namespace LightCpp::Plugin {

struct SurfaceBackdropSpec {
    SurfaceRoleStyle style;
    bool animated = false;

    [[nodiscard]] bool isEmpty() const
    {
        return !style.hasCustomVisuals();
    }
};

class SurfaceBackgroundProvider {
public:
    virtual ~SurfaceBackgroundProvider() = default;

    [[nodiscard]] virtual QString id() const = 0;
    [[nodiscard]] virtual QString displayName() const { return id(); }
    [[nodiscard]] virtual int priority() const { return 0; }

    [[nodiscard]] virtual bool hasBackdropFor(SurfaceRole role) const
    {
        Q_UNUSED(role);
        return false;
    }

    [[nodiscard]] virtual SurfaceBackdropSpec backdropFor(SurfaceRole role) const
    {
        Q_UNUSED(role);
        return {};
    }

    virtual bool paintBackdrop(QPainter& painter, const QRect& rect,
                               SurfaceRole role)
    {
        Q_UNUSED(painter);
        Q_UNUSED(rect);
        Q_UNUSED(role);
        return false;
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::SurfaceBackgroundProvider,
                    "org.lightcpp.SurfaceBackgroundProvider/1.0")
