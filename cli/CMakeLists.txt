# pit-tool: dumps and checks for CI and for the agent. Links only the core.
add_executable(pit-tool main.cpp)
target_link_libraries(pit-tool PRIVATE pit_core)
