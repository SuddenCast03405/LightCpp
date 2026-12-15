# 内核原生插件（清单在仓库根的 manifests/<id>/plugin.json）。
#
# 所有内核插件都编译成 MODULE 动态库，由内核宿主用 dlopen / LoadLibrary 加载，
# 与第三方插件走完全相同的路径 —— 宿主能力不会"只有内置插件能用到"。
#
# 构建产物统一落到 <LIGHTC_OUTPUT_DIR>/plugins（默认 <build>/bin/plugins），
# `lightcpp-pm host` 直接从这里发现实现库。

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/KernelPlugins.cmake")

add_subdirectory(BuildSystemCore)
add_subdirectory(CppBasePlugin)
add_subdirectory(ClangCorePlugin)
add_subdirectory(GdbPlugin)
add_subdirectory(TestCorePlugin)

foreach(_system IN ITEMS CMakePlugin MesonPlugin MakePlugin NinjaPlugin)
    add_subdirectory(${_system})
endforeach()
