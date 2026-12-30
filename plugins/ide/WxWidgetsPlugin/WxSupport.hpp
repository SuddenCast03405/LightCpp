// WxSupport — wx-config discovery, build presets and the starter project.
//
// A wxWidgets project is a C++ project plus a library that has to be found
// and linked with the right flags. `wx-config` owns that knowledge: it
// prints the compiler and linker flags for one configuration (static or
// shared, debug or release, Unicode or ANSI). The backend already parses
// Code::Blocks projects; this module adds the missing half — where wx-config
// is, which preset to ask it for, and a project template that is already
// wired to it.

#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::WxWidgets {

struct WxConfig {
    QString program;
    QString version;
    bool staticBuild = false;
    bool debug = false;
    bool unicode = true;
};

/// `wx-config`, `wx-config-3.2`, ... found on PATH. Empty when absent.
[[nodiscard]] QString findWxConfig();

/// Query the version string (`--version`); empty when it cannot be run.
[[nodiscard]] QString wxConfigVersion(const QString& program);

struct WxPreset {
    QString name;          ///< "Debug shared Unicode"
    bool staticBuild = false;
    bool debug = false;
    bool unicode = true;

    [[nodiscard]] QStringList configArguments() const;
    /// CMake definitions for find_package(wxWidgets): wxWidgets_USE_STATIC,
    /// wxWidgets_USE_DEBUG, wxWidgets_USE_UNICODE.
    [[nodiscard]] QStringList cmakeDefinitions() const;
};

/// The four presets users actually pick between.
[[nodiscard]] QList<WxPreset> standardPresets();

/// Files of a starter project: main.cpp with a frame and an event table,
/// CMakeLists.txt that asks wx-config through find_package, and a resource
/// script with an application icon.
[[nodiscard]] QMap<QString, QString> starterProject(const QString& projectName);

/// Windows resource script that embeds `iconPath` as the application icon.
[[nodiscard]] QString iconResourceScript(const QString& iconPath);

}  // namespace LightCpp::Plugins::WxWidgets
