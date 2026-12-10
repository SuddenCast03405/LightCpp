# LightCppPlugin — the plugin framework: base interfaces, project-backend
# extension point, the QPluginLoader-based manager and the plugins-directory
# resolution. Qt Core only; the IdeServices implementation lives in the App
# (it touches widgets).

add_library(LightCppPlugin STATIC
    Include/LightCpp/Plugin/Plugin.hpp
    Include/LightCpp/Plugin/PluginDependencyGraph.hpp
    Include/LightCpp/Plugin/PluginManager.hpp
    Include/LightCpp/Plugin/PluginManifest.hpp
    Include/LightCpp/Plugin/PluginPaths.hpp
    Include/LightCpp/Plugin/PluginSettings.hpp
    Include/LightCpp/Plugin/PluginStorage.hpp
    Include/LightCpp/Plugin/PluginTypes.hpp
    Include/LightCpp/Plugin/ProjectBackend.hpp
    Include/LightCpp/Plugin/ProjectTemplateProvider.hpp
    Include/LightCpp/Plugin/LanguageSupport.hpp
    Include/LightCpp/Plugin/LanguageHighlighter.hpp
    Include/LightCpp/Plugin/ToolchainProvider.hpp
    Include/LightCpp/Plugin/ToolchainLocator.hpp
    Include/LightCpp/Plugin/TitleBarContent.hpp
    Include/LightCpp/Plugin/IdeUiExtension.hpp
    Include/LightCpp/Plugin/DialogProvider.hpp
    Include/LightCpp/Plugin/MenuBarContribution.hpp
    Source/PluginDependencyGraph.cpp
    Source/PluginManager.cpp
    Source/PluginManifest.cpp
    Source/PluginPaths.cpp
    Source/PluginStorage.cpp
    Source/ToolchainLocator.cpp
)

# PluginManager is a Q_OBJECT class: AUTOMOC must run for this target or
# the linker fails with an undefined vtable / staticMetaObject.
set_target_properties(LightCppPlugin PROPERTIES AUTOMOC ON)

add_library(LightCpp::Plugin ALIAS LightCppPlugin)

target_include_directories(LightCppPlugin PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(LightCppPlugin PUBLIC cxx_std_20)

# The extension interfaces mention QWidget* only as opaque pointers (no Qt
# Widgets header is included), but ToolchainLocator and the UI extension
# contract are compiled into the same library as the rest of the framework.
target_link_libraries(LightCppPlugin
    PUBLIC Qt6::Core
    PRIVATE LightCppWarnings
)
