lightcpp_add_language_plugin(GdbPassive
    PASSIVE
    METADATA ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin/metadata.json
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin/GdbPlugin.cpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin/GdbDialect.cpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin/GdbPlugin.hpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin/GdbDialect.hpp
)
target_include_directories(GdbPassive PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin)
