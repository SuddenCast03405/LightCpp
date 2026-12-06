# 测试：不依赖第三方框架，clone 下来有编译器就能跑。
#
# 命名约定：可执行文件 lightcpp_tests，支持用第一个参数按用例名过滤
#   例如 ./bin/lightcpp_tests json
#
# 内核可以脱离插件树单独构建（本仓库把内核、应用、插件拆在三个分支）。
# 插件纯函数测试与端到端用例需要 core/plugins/ 实现和仓库根的插件清单，
# 两者都在时才启用；缺失时只跑内核自身用例，而不是让构建直接失败。
set(LIGHTC_HAS_PLUGIN_TREE OFF)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../plugins/CMakeLists.txt"
   AND EXISTS "${LIGHTC_ROOT}/plugins/CMakeLists.txt")
    set(LIGHTC_HAS_PLUGIN_TREE ON)
endif()

set(LIGHTC_TEST_SOURCES
    lightcpp_test_main.cpp
    test_json.cpp
    test_validator.cpp)

if(LIGHTC_HAS_PLUGIN_TREE)
    list(APPEND LIGHTC_TEST_SOURCES test_runtime.cpp)
endif()

add_executable(lightcpp_tests ${LIGHTC_TEST_SOURCES})

target_link_libraries(lightcpp_tests PRIVATE lightcpp_host lightcpp_warnings)

target_compile_definitions(lightcpp_tests PRIVATE
    LIGHTC_ROOT="${LIGHTC_ROOT}"
    LIGHTC_CLI="$<TARGET_FILE:lightcpp-pm>")

add_test(NAME unit COMMAND lightcpp_tests)

if(LIGHTC_HAS_PLUGIN_TREE)
    target_compile_definitions(lightcpp_tests PRIVATE LIGHTC_HAS_PLUGIN_TREE)

    # 插件纯函数测试直接编译插件源码，不加载动态库，便于在 CI 里定位失败。
    target_sources(lightcpp_tests PRIVATE
        ../plugins/BuildSystemCore/BuildSystemSpec.cpp
        ../plugins/BuildSystemCore/BuildSystemFactory.cpp
        ../plugins/ClangCorePlugin/ClangCoreSpec.cpp
        ../plugins/GdbPlugin/GdbBreakpoints.cpp
        ../plugins/TestCorePlugin/TestCoreSpec.cpp)

    target_include_directories(lightcpp_tests PRIVATE
        ../plugins/BuildSystemCore
        ../plugins/ClangCorePlugin
        ../plugins/GdbPlugin
        ../plugins/TestCorePlugin)

    target_compile_definitions(lightcpp_tests PRIVATE
        LIGHTC_PLUGIN_DIR="${LIGHTC_OUTPUT_DIR}/plugins")

    # 端到端：用编译好的 CLI 跑一遍真实命令，确保安装后的行为与开发时一致。
    add_test(NAME cli_validate COMMAND lightcpp-pm validate --strict --root "${LIGHTC_ROOT}")
    add_test(NAME cli_docs_check COMMAND lightcpp-pm docs --check --root "${LIGHTC_ROOT}")
    add_test(NAME cli_resolve COMMAND lightcpp-pm resolve cmake --root "${LIGHTC_ROOT}")
    add_test(NAME cli_host COMMAND lightcpp-pm host --root "${LIGHTC_ROOT}"
                                        --lib-dir "${LIGHTC_OUTPUT_DIR}/plugins")
    message(STATUS "lightcpp 测试：发现插件树，启用插件用例与 CLI 端到端用例")
else()
    message(STATUS "lightcpp 测试：未发现插件树，仅运行内核单元测试")
endif()
