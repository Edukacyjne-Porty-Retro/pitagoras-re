add_executable(pit_core_tests core_tests.cpp)
target_link_libraries(pit_core_tests PRIVATE pit_core)
add_test(NAME pit_core_tests COMMAND pit_core_tests)

add_test(NAME pit_tool_version COMMAND pit-tool --version)
set_tests_properties(pit_tool_version PROPERTIES PASS_REGULAR_EXPRESSION "^pit-tool ${PROJECT_VERSION}")
