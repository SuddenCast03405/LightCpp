cmake_minimum_required(VERSION 3.16)

# LightCpp 内核分支的便捷入口：直接把 core/ 挂到仓库根，`cmake -S . -B build`
# 就能配置内核、宿主、lightcpp-pm 与内核测试。
#
# 需要完整插件树时（插件清单 + core/plugins 实现），把 plugins 分支的目录
# 检出到本仓库的 plugins/、core/plugins/，内核会自动启用插件用例与端到端测试。
project(LightCppKernel LANGUAGES CXX)

# core/ 在子目录里调用 enable_testing()，顶层也要声明一次，否则顶层
# CTest 看不到任何用例。
enable_testing()

add_subdirectory(core)
