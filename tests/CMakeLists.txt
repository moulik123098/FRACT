add_executable(stats_test stats_test.cpp)
target_link_libraries(stats_test PRIVATE fract_stats)
target_compile_options(stats_test PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME stats_test COMMAND stats_test)

add_executable(runner_test runner_test.cpp)
target_link_libraries(runner_test PRIVATE fract_runner_lib)
target_compile_options(runner_test PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME runner_test COMMAND runner_test)
