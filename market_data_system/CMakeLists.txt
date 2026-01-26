cmake_minimum_required(VERSION 3.14)
project(market_data_system)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Optimization flags
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native")

# Find fmt library
find_package(fmt REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Process A - Publisher
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher fmt::fmt)

# Process B - SHM Consumer
add_executable(shm_consumer src/shm_consumer.cpp)
target_link_libraries(shm_consumer fmt::fmt)

# Process C - TCP Consumer
add_executable(tcp_consumer src/tcp_consumer.cpp)
target_link_libraries(tcp_consumer fmt::fmt)
