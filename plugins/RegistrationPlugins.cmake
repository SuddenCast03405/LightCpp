# 只做贡献点注册的插件集合。
#
# 这些插件在清单里声明了宿主必须能按 id 找到的贡献点（buildSystems /
# debuggers / lsp / testFramework / packageManager），但运行时行为由宿主
# 统一调度，插件侧只需要把 id 登记到注册表。共同的入口实现在
# RegistrationPlugin.cpp，避免 19 份完全相同的样板。

function(lightcpp_registration_plugin target output plugin_id type id)
    lightcpp_add_plugin(${target} OUTPUT_OUT ${output}
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/RegistrationPlugin.cpp")
    # 入口源文件在本目录（插件根），把插件根加入包含路径以便找到 plugin_helpers.h。
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${target} PRIVATE
        LIGHTC_PLUGIN_ID="${plugin_id}"
        LIGHTC_PLUGIN_VERSION="0.2.0"
        LIGHTC_REGISTER_TYPE="${type}"
        LIGHTC_REGISTER_ID="${id}")
endfunction()

# 调试器
lightcpp_registration_plugin(lightcpp_plugin_lldb lldb lldb debuggers lldb)
lightcpp_registration_plugin(lightcpp_plugin_cdb cdb cdb debuggers cdb)
# vs-debugger 的清单条目没有 id，运行时沿用 debugger type "vs"。
lightcpp_registration_plugin(lightcpp_plugin_vs_debugger vs_debugger vs-debugger debuggers vs)

# 语言服务器：ccls 同时登记 lsp 与 languageServers。
lightcpp_registration_plugin(lightcpp_plugin_ccls ccls ccls lsp ccls)
target_compile_definitions(lightcpp_plugin_ccls PRIVATE
    LIGHTC_REGISTER_TYPE2="languageServers"
    LIGHTC_REGISTER_ID2="ccls")

# 构建系统
lightcpp_registration_plugin(lightcpp_plugin_bazel bazel bazel buildSystems bazel)
lightcpp_registration_plugin(lightcpp_plugin_vs_project vs_project vs-project buildSystems msbuild)
lightcpp_registration_plugin(lightcpp_plugin_devcpp devcpp devcpp buildSystems devcpp)
lightcpp_registration_plugin(lightcpp_plugin_xcodebuild xcodebuild xcodebuild buildSystems xcodebuild)
lightcpp_registration_plugin(lightcpp_plugin_compile_commands compile_commands compile-commands
    buildSystems compile-commands)
lightcpp_registration_plugin(lightcpp_plugin_custom_command custom_command custom-command
    buildSystems custom)

# qmake 同时登记语言，供 *.pro / *.pri 使用。
lightcpp_registration_plugin(lightcpp_plugin_qmake qmake qmake buildSystems qmake)
target_compile_definitions(lightcpp_plugin_qmake PRIVATE
    LIGHTC_REGISTER_TYPE2="languages"
    LIGHTC_REGISTER_ID2="qmake")

# 测试框架
lightcpp_registration_plugin(lightcpp_plugin_gtest gtest gtest testFramework gtest)
lightcpp_registration_plugin(lightcpp_plugin_catch2 catch2 catch2 testFramework catch2)
lightcpp_registration_plugin(lightcpp_plugin_boost_test boost_test boost-test testFramework boost-test)
lightcpp_registration_plugin(lightcpp_plugin_ctest ctest ctest testFramework ctest)

# 包管理器
lightcpp_registration_plugin(lightcpp_plugin_pkg_vcpkg pkg_vcpkg pkg-vcpkg packageManager vcpkg)
lightcpp_registration_plugin(lightcpp_plugin_pkg_conan pkg_conan pkg-conan packageManager conan)
lightcpp_registration_plugin(lightcpp_plugin_pkg_hunter pkg_hunter pkg-hunter packageManager hunter)
lightcpp_registration_plugin(lightcpp_plugin_pkg_native pkg_native pkg-native packageManager native)
