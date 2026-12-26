cmake_minimum_required(VERSION 3.16)
project(FRACT VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/eval/stats/CMakeLists.txt")
    add_subdirectory(eval/stats)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/eval/runner/CMakeLists.txt")
    add_subdirectory(eval/runner)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
