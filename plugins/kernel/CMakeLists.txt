# 内核原生插件（清单在仓库根的 manifests/<id>/plugin.json）。
#
# 所有内核插件都编译成 MODULE 动态库，由内核宿主用 dlopen / LoadLibrary 加载，
# 与第三方插件走完全相同的路径 —— 宿主能力不会"只有内置插件能用到"。
#
# 构建产物统一落到 <LIGHTC_OUTPUT_DIR>/plugins（默认 <build>/bin/plugins），
# `lightcpp-pm host` 直接从这里发现实现库。

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/KernelPlugins.cmake")

# 构建系统适配器的公共实现，必须先于使用它的四个构建系统插件定义。
add_subdirectory(BuildSystemCore)

# 有独立实现的内核插件。
add_subdirectory(ClangCorePlugin)
add_subdirectory(CppBasePlugin)
add_subdirectory(GdbPlugin)
add_subdirectory(TestCorePlugin)
add_subdirectory(CMakePlugin)
add_subdirectory(MakePlugin)
add_subdirectory(MesonPlugin)
add_subdirectory(NinjaPlugin)

# 语言层插件。
foreach(_language IN ITEMS AsmPlugin CssPlugin GoPlugin HtmlPlugin IniPlugin JavaPlugin
                          JavascriptPlugin JsonPlugin PythonPlugin RustPlugin
                          TypescriptPlugin YamlPlugin ZigPlugin)
    add_subdirectory(${_language})
endforeach()

# 只登记贡献点的插件（共用 RegistrationPlugin.cpp）。
include("${CMAKE_CURRENT_SOURCE_DIR}/RegistrationPlugins.cmake")
