lightcpp_add_language_plugin(CdbPassive
    PASSIVE
    METADATA ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin/metadata.json
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin/CdbPlugin.cpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin/CdbDialect.cpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin/CdbPlugin.hpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin/CdbDialect.hpp
)
target_include_directories(CdbPassive PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin)
