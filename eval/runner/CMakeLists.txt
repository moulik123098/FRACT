add_library(fract_runner_lib STATIC
    ../../src/common/simple_json.cpp
    adapters/aflpp_adapter.cpp
    adapters/libfuzzer_adapter.cpp
    runner.cpp
)
target_include_directories(fract_runner_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/common
)
target_link_libraries(fract_runner_lib PUBLIC fract_stats)
target_compile_options(fract_runner_lib PRIVATE -Wall -Wextra -Wpedantic)

add_executable(fract-exp main.cpp)
target_link_libraries(fract-exp PRIVATE fract_runner_lib)
target_compile_options(fract-exp PRIVATE -Wall -Wextra -Wpedantic)
