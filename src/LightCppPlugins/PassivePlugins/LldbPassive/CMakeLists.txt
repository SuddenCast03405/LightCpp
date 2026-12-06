lightcpp_add_language_plugin(LldbPassive
    PASSIVE
    METADATA ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin/metadata.json
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin/LldbPlugin.cpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin/LldbDialect.cpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin/LldbPlugin.hpp
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin/LldbDialect.hpp
)
target_include_directories(LldbPassive PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin)
