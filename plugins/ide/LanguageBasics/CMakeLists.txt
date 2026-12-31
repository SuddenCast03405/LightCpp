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
        RUNTIME_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
        LIBRARY_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
    )
    target_include_directories(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_INCLUDE_DIR}
        ${LIGHTCPP_SUPPORT_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_TARGET}
        Qt6::Core
        Qt6::Gui
        ${LIGHTCPP_WARNINGS_TARGET}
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

lightcpp_add_simple_language(JsonLanguagePlugin json.cpp metadata-json.json)
lightcpp_add_simple_language(YamlLanguagePlugin yaml.cpp metadata-yaml.json)
lightcpp_add_simple_language(CssLanguagePlugin css.cpp metadata-css.json)
lightcpp_add_simple_language(HtmlLanguagePlugin html.cpp metadata-html.json)
lightcpp_add_simple_language(JavaScriptLanguagePlugin javascript.cpp metadata-javascript.json)
lightcpp_add_simple_language(TypeScriptLanguagePlugin typescript.cpp metadata-typescript.json)
lightcpp_add_simple_language(JavaLanguagePlugin java.cpp metadata-java.json)
lightcpp_add_simple_language(IniLanguagePlugin ini.cpp metadata-ini.json)
lightcpp_add_simple_language(ScssLanguagePlugin scss.cpp metadata-scss.json)
lightcpp_add_simple_language(LessLanguagePlugin less.cpp metadata-less.json)
lightcpp_add_simple_language(CmakeLanguagePlugin cmake.cpp metadata-cmake.json)
lightcpp_add_simple_language(LuaLanguagePlugin lua.cpp metadata-lua.json)
lightcpp_add_simple_language(XmlLanguagePlugin xml.cpp metadata-xml.json)
lightcpp_add_simple_language(MakefileLanguagePlugin makefile.cpp metadata-makefile.json)
lightcpp_add_simple_language(MesonLanguagePlugin meson.cpp metadata-meson.json)
lightcpp_add_simple_language(BazelLanguagePlugin bazel.cpp metadata-bazel.json)
lightcpp_add_simple_language(NinjaLanguagePlugin ninja.cpp metadata-ninja.json)
