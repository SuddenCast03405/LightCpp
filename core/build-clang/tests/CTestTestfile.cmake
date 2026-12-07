# CMake generated Testfile for 
# Source directory: /workspace/core/tests
# Build directory: /workspace/core/build-clang/tests
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(unit "/workspace/core/build-clang/bin/lightcpp_tests")
set_tests_properties(unit PROPERTIES  _BACKTRACE_TRIPLES "/workspace/core/tests/CMakeLists.txt;32;add_test;/workspace/core/tests/CMakeLists.txt;0;")
add_test(cli_validate "/workspace/core/build-clang/bin/lightcpp-pm" "validate" "--strict" "--root" "/workspace/core/..")
set_tests_properties(cli_validate PROPERTIES  _BACKTRACE_TRIPLES "/workspace/core/tests/CMakeLists.txt;35;add_test;/workspace/core/tests/CMakeLists.txt;0;")
add_test(cli_docs_check "/workspace/core/build-clang/bin/lightcpp-pm" "docs" "--check" "--root" "/workspace/core/..")
set_tests_properties(cli_docs_check PROPERTIES  _BACKTRACE_TRIPLES "/workspace/core/tests/CMakeLists.txt;36;add_test;/workspace/core/tests/CMakeLists.txt;0;")
add_test(cli_resolve "/workspace/core/build-clang/bin/lightcpp-pm" "resolve" "cmake" "--root" "/workspace/core/..")
set_tests_properties(cli_resolve PROPERTIES  _BACKTRACE_TRIPLES "/workspace/core/tests/CMakeLists.txt;37;add_test;/workspace/core/tests/CMakeLists.txt;0;")
add_test(cli_host "/workspace/core/build-clang/bin/lightcpp-pm" "host" "--root" "/workspace/core/.." "--lib-dir" "/workspace/core/build-clang/bin/plugins")
set_tests_properties(cli_host PROPERTIES  _BACKTRACE_TRIPLES "/workspace/core/tests/CMakeLists.txt;38;add_test;/workspace/core/tests/CMakeLists.txt;0;")
