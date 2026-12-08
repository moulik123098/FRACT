cmake_minimum_required(VERSION 3.16)
project(fract_week1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_library(fract_week1_lib STATIC
    src/target.cpp
    src/mutator.cpp
    src/fuzzer.cpp
)
target_include_directories(fract_week1_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(fract_week1_lib PRIVATE -Wall -Wextra -Wpedantic)

add_executable(target_program src/target_main.cpp)
target_link_libraries(target_program PRIVATE fract_week1_lib)
target_compile_options(target_program PRIVATE -Wall -Wextra -Wpedantic)

add_executable(fuzzer src/fuzzer_main.cpp)
target_link_libraries(fuzzer PRIVATE fract_week1_lib)
target_compile_options(fuzzer PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(week1_tests tests/week1_tests.cpp)
target_link_libraries(week1_tests PRIVATE fract_week1_lib)
target_compile_options(week1_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME week1_tests COMMAND week1_tests)
