cmake_minimum_required(VERSION 3.16)
project(MarketDataSystem CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Aggressive compiler optimizations for HFT
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -mtune=native -flto -ffast-math -funroll-loops -finline-functions -fomit-frame-pointer -DNDEBUG")

# Enable link-time optimization
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

# Find required packages
# Boost 1.90+ changed CMake structure, use manual approach
find_package(Boost 1.70 REQUIRED)
find_package(fmt REQUIRED)

# Manually set up Boost for compatibility with 1.90+
if(NOT TARGET Boost::system)
    add_library(Boost::system INTERFACE IMPORTED)
    target_include_directories(Boost::system INTERFACE ${Boost_INCLUDE_DIRS})
    target_link_libraries(Boost::system INTERFACE ${Boost_LIBRARIES})
endif()

# Common library (header-only)
add_library(market_common INTERFACE)
target_include_directories(market_common INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/common
)

# Process A: Publisher
add_executable(publisher
    publisher/main.cpp
    publisher/publisher.cpp
)
target_link_libraries(publisher PRIVATE
    market_common
    Boost::system
    fmt::fmt
    pthread
)

# Platform-specific libraries
if(UNIX AND NOT APPLE)
    # Linux: link librt for shm_open/shm_unlink
    target_link_libraries(publisher PRIVATE rt)
endif()

# Process B: SHM Consumer
add_executable(shm_consumer
    shm_consumer/main.cpp
    shm_consumer/shm_consumer.cpp
)
target_link_libraries(shm_consumer PRIVATE
    market_common
    fmt::fmt
    pthread
)

if(UNIX AND NOT APPLE)
    target_link_libraries(shm_consumer PRIVATE rt)
endif()

# Process C: TCP Consumer
add_executable(tcp_consumer
    tcp_consumer/main.cpp
    tcp_consumer/tcp_consumer.cpp
)
target_link_libraries(tcp_consumer PRIVATE
    market_common
    Boost::system
    fmt::fmt
    pthread
)

# Compiler warnings
target_compile_options(publisher PRIVATE -Wall -Wextra)
target_compile_options(shm_consumer PRIVATE -Wall -Wextra)
target_compile_options(tcp_consumer PRIVATE -Wall -Wextra)

# Print build configuration
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "Boost version: ${Boost_VERSION}")
