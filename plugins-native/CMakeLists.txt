# 原生插件实现（清单在仓库根的 plugins/<id>/plugin.json）。
#
# 本目录位于 core/ 之外：core/ 只保留内核（json / manifest / validator /
# resolver / docgen / host / CLI），插件实现统一放在这里，二者可以分别演进。
#
# 目录职责：
#   build_system_common.cpp / .h  构建系统适配器的公共契约与纯函数实现
#   *_generic.cpp                 一类插件的共用代码，差异由 LIGHTC_PLUGIN_ID 决定
#   cpp_base.cpp 等               单个插件的实现
#
# 所有插件都编译成 MODULE 动态库，由宿主用 dlopen / LoadLibrary 加载，
# 与第三方插件走完全相同的路径 —— 宿主能力不会"只有内置插件能用到"。
#
# 构建产物统一落到 <build>/bin/plugins，`lightcpp-pm host` 直接从这里发现实现库。
# 独立构建内核（cmake -S core）时本目录由 core/CMakeLists.txt 添加，
# 根项目构建时由根 CMakeLists.txt 添加，不会重复。

add_subdirectory(BuildSystemCore)
add_subdirectory(CppBasePlugin)
add_subdirectory(ClangCorePlugin)
add_subdirectory(GdbPlugin)
add_subdirectory(TestCorePlugin)

# 语言层插件：每种语言一个实现库。
foreach(_language IN ITEMS RustPlugin GoPlugin PythonPlugin ZigPlugin JavaPlugin
                            HtmlPlugin CssPlugin JavascriptPlugin TypescriptPlugin
                            JsonPlugin YamlPlugin IniPlugin)
    add_subdirectory(${_language})
endforeach()

foreach(_system IN ITEMS CMakePlugin MesonPlugin MakePlugin NinjaPlugin)
    add_subdirectory(${_system})
endforeach()

# 只注册贡献点、不携带额外逻辑的插件（调试器 / 构建系统 / 测试框架 / 包管理器）。
add_subdirectory(RegistrationPlugins)
