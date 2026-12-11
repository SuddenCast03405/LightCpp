# 语言插件共用 SimpleLanguage 实现类（词表 + 可选高亮工厂）。每个插件是
# 单独的 MODULE 库，元数据文件各不相同，因此各自有独立的 id / 能力声明。
# SimpleHighlighter 依赖 QSyntaxHighlighter，因此目标还要链接 Qt6::Gui。
function(lightcpp_add_simple_language target source metadata)
    add_library(${target} MODULE
        ${source}
        SimpleLanguage.cpp
        SimpleLanguage.hpp
        SimpleHighlighter.cpp
        SimpleHighlighter.hpp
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
        Qt6::Gui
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
lightcpp_add_simple_language(YamlLanguagePlugin yaml.cpp metadata-yaml.json)
lightcpp_add_simple_language(JsonLanguagePlugin json.cpp metadata-json.json)
lightcpp_add_simple_language(CssLanguagePlugin css.cpp metadata-css.json)
lightcpp_add_simple_language(JavaScriptLanguagePlugin javascript.cpp metadata-javascript.json)
lightcpp_add_simple_language(HtmlLanguagePlugin html.cpp metadata-html.json)
lightcpp_add_simple_language(TypeScriptLanguagePlugin typescript.cpp metadata-typescript.json)
lightcpp_add_simple_language(JavaLanguagePlugin java.cpp metadata-java.json)
