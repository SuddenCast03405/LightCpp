// ThemeProvider — declarative theme contribution extension point (API-01).

#pragma once

#include "LightCpp/Plugin/SurfaceRole.hpp"

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>

namespace LightCpp::Plugin {

struct PluginThemeDescriptor {
    QString id;
    QString displayName;
    bool isDark = false;
    QMap<QString, QString> colorTokens;
    QString fontFamily;
    int fontPointSize = 0;
    QString iconTintColor;
    QMap<QString, QString> actionIcons;
    QMap<SurfaceRole, SurfaceRoleStyle> surfaceStyles;
    QMap<SurfaceRole, QString> surfaceQssFragments;
    QString globalQssFragment;

    [[nodiscard]] bool isValid() const
    {
        return !id.trimmed().isEmpty();
    }
};

class ThemeProvider {
public:
    virtual ~ThemeProvider() = default;

    [[nodiscard]] virtual QList<PluginThemeDescriptor> themes() const = 0;
    [[nodiscard]] virtual int priority() const { return 0; }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::ThemeProvider,
                    "org.lightcpp.ThemeProvider/1.0")
