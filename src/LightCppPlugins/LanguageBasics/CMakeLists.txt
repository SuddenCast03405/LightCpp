# 四个"只有数据"的语言插件共用 SimpleLanguage 实现类。每个插件是单独的
# MODULE 库，元数据文件各不相同，因此各自有独立的 id / 能力声明。
function(lightcpp_add_simple_language target source metadata)
    add_library(${target} MODULE
        ${source}
        SimpleLanguage.cpp
        SimpleLanguage.hpp
        ${metadata}
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
    )
    target_include_directories(${target} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugin/Include
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Support
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(${target} PRIVATE
        LightCppPlugin
        Qt6::Core
        LightCppWarnings
    )
    if(MINGW)
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
    endif()
    if(TARGET lightcpp)
        add_dependencies(lightcpp ${target})
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    ${CMAKE_BINARY_DIR}/dist/plugins
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:${target}>
                    ${CMAKE_BINARY_DIR}/dist/plugins/
            COMMENT "Staging ${target} into dist/plugins"
        )
    endif()
endfunction()

lightcpp_add_simple_language(RustLanguagePlugin rust.cpp metadata-rust.json)
lightcpp_add_simple_language(GoLanguagePlugin go.cpp metadata-go.json)
lightcpp_add_simple_language(ZigLanguagePlugin zig.cpp metadata-zig.json)
lightcpp_add_simple_language(PythonLanguagePlugin python.cpp metadata-python.json)
