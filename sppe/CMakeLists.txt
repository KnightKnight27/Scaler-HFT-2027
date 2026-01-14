cmake_minimum_required(VERSION 3.16)
project(MarketDataSystem VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optimization flags for release build
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -mtune=native -ffast-math -funroll-loops -DNDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fsanitize=address,undefined")

# Default to Release build
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Find required packages
find_package(Threads REQUIRED)

# Try to find fmt
find_package(fmt QUIET)
if(NOT fmt_FOUND)
    message(STATUS "fmt not found via find_package, using FetchContent")
    include(FetchContent)
    FetchContent_Declare(
        fmt
        GIT_REPOSITORY https://github.com/fmtlib/fmt.git
        GIT_TAG 10.2.1
    )
    FetchContent_MakeAvailable(fmt)
endif()

# Try to find nlohmann_json
find_package(nlohmann_json QUIET)
if(NOT nlohmann_json_FOUND)
    message(STATUS "nlohmann_json not found via find_package, using FetchContent")
    include(FetchContent)
    FetchContent_Declare(
        nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Common libraries
set(COMMON_LIBS fmt::fmt nlohmann_json::nlohmann_json Threads::Threads)

# Process A - Market Data Publisher
add_executable(publisher
    src/publisher.cpp
)
target_link_libraries(publisher ${COMMON_LIBS})

# Process B - Shared Memory Consumer
add_executable(shm_consumer
    src/shm_consumer.cpp
)
target_link_libraries(shm_consumer ${COMMON_LIBS})

# Process C - TCP Consumer
add_executable(tcp_consumer
    src/tcp_consumer.cpp
)
target_link_libraries(tcp_consumer ${COMMON_LIBS})

# Platform-specific settings
if(APPLE)
    # macOS specific
    target_compile_definitions(publisher PRIVATE PLATFORM_MACOS)
    target_compile_definitions(shm_consumer PRIVATE PLATFORM_MACOS)
    target_compile_definitions(tcp_consumer PRIVATE PLATFORM_MACOS)
elseif(UNIX)
    # Linux specific - add rt library for shm_open
    target_link_libraries(publisher rt)
    target_link_libraries(shm_consumer rt)
    target_compile_definitions(publisher PRIVATE PLATFORM_LINUX)
    target_compile_definitions(shm_consumer PRIVATE PLATFORM_LINUX)
    target_compile_definitions(tcp_consumer PRIVATE PLATFORM_LINUX)
endif()

# Compiler warnings
target_compile_options(publisher PRIVATE -Wall -Wextra -Wpedantic)
target_compile_options(shm_consumer PRIVATE -Wall -Wextra -Wpedantic)
target_compile_options(tcp_consumer PRIVATE -Wall -Wextra -Wpedantic)
