add_library(fract_stats STATIC
    stats.cpp
)
target_include_directories(fract_stats PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(fract_stats PRIVATE -Wall -Wextra -Wpedantic)
