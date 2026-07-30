cmake_minimum_required(VERSION 3.16)
project(qsearch VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find threads (needed for std::thread in parallel search)
find_package(Threads REQUIRED)

# Source files
set(QSEARCH_SOURCES
    src/main.cpp
    src/extract.cpp
    src/search.cpp
    src/output.cpp
)

add_executable(qsearch ${QSEARCH_SOURCES})
target_include_directories(qsearch PRIVATE src)
target_link_libraries(qsearch PRIVATE Threads::Threads)

# Install target
install(TARGETS qsearch DESTINATION bin)

# Build type defaults to Release
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

# Enable -march=native for release builds
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-O3 -march=native -DNDEBUG)
    endif()
endif()
