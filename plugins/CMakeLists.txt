# plugins/ 只放清单（plugins/<id>/plugin.json），本身不需要编译。
#
# 39 个内置 C++ 插件实现在 core/plugins/ 下，由仓库根的 CMakeLists.txt 构建。
# Lua 脚本插件由 app 分支的沙箱宿主从 <exe>/plugins/lua 加载，其设置页与命令
# 声明在 plugins/lua/plugin.json。
#
# 本文件保留为目录说明，不参与任何构建；不要在这里添加 add_subdirectory，
# 以免把插件清单目录和 app 分支的 QPlugin 源码混在一起。
