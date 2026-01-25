cmake_minimum_required(VERSION 3.16)
project(market_data_system VERSION 1.0.0 LANGUAGES CXX)

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags for performance
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

# Boost.Asio is header-only in modern Boost (1.69+)
# Just need to find the headers
find_package(Boost 1.69 REQUIRED)
find_package(fmt REQUIRED)

# Common include directory
include_directories(${CMAKE_SOURCE_DIR}/common)

# ============================================================
# Process A: Market Data Publisher
# ============================================================
add_executable(publisher
    publisher/main.cpp
)

target_include_directories(publisher PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(publisher PRIVATE
    fmt::fmt
    pthread
)

# macOS doesn't need -lrt, Linux does
if(NOT APPLE)
    target_link_libraries(publisher PRIVATE rt)
endif()

# ============================================================
# Process B: SHM Consumer
# ============================================================
add_executable(shm_consumer
    shm_consumer/main.cpp
)

target_link_libraries(shm_consumer PRIVATE
    fmt::fmt
    pthread
)

if(NOT APPLE)
    target_link_libraries(shm_consumer PRIVATE rt)
endif()

# ============================================================
# Process C: TCP Consumer
# ============================================================
add_executable(tcp_consumer
    tcp_consumer/main.cpp
)

target_include_directories(tcp_consumer PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(tcp_consumer PRIVATE
    fmt::fmt
    pthread
)

if(NOT APPLE)
    target_link_libraries(tcp_consumer PRIVATE rt)
endif()

# ============================================================
# Installation
# ============================================================
install(TARGETS publisher shm_consumer tcp_consumer
    RUNTIME DESTINATION bin
)

# Print configuration summary
message(STATUS "")
message(STATUS "=== Market Data System Configuration ===")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Boost Include: ${Boost_INCLUDE_DIRS}")
message(STATUS "fmt Version: ${fmt_VERSION}")
message(STATUS "")
