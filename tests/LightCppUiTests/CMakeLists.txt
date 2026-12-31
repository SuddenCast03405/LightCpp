# LightCppUiTests — 需要 QApplication 的单元测试。
#
# 只编译被测试的源文件（PluginSettingsPage），不链接整个 lightcpp 可执行文件：
# 应用窗口带起语言服务器、进程树和一大串平台依赖，测试不该为了一页表单把它们
# 全部拖进来。PluginSettingsPage 只依赖 Qt Widgets 与 LightCppPlugin。

add_executable(LightCppUiTests
    main.cpp
    NotificationCenterTests.cpp
    OutputPanelTests.cpp
    PluginSettingsPageTests.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/NotificationCenter.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/NotificationCenter.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/OutputPanel.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/OutputPanel.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/SurfaceCompositor.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/SurfaceCompositor.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/PluginSettingsPage.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/PluginSettingsPage.hpp
)

set_target_properties(LightCppUiTests PROPERTIES AUTOMOC ON)

target_include_directories(LightCppUiTests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include
)

target_link_libraries(LightCppUiTests PRIVATE
    LightCppPlugin
    Qt6::Widgets
    $<$<PLATFORM_ID:Windows>:dwmapi>
    GTest::gtest
    LightCppWarnings
)

if(MINGW)
    target_link_options(LightCppUiTests PRIVATE -static-libgcc -static-libstdc++)
endif()

# Qt 的平台插件在 Windows 上通过 windeployqt 部署；测试只需要 offscreen 或
# 默认平台，缺插件时 Qt 会直接报错，因此这里不做额外部署。
include(GoogleTest)
gtest_discover_tests(LightCppUiTests
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
