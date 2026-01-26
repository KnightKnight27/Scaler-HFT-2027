cmake_minimum_required(VERSION 3.17)
project("Market Data Publisher" CXX) # Project name set as requested

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Optimization flags for HFT (O3 for speed, pthread for threading)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=native -Wall -Wextra -pthread")

# Include the header files directory
include_directories(include)

# Find the fmt logging library
find_package(fmt REQUIRED)

# --- Executable 1: The Publisher ---
add_executable(publisher src/publisher.cpp
        include/common.h)
target_link_libraries(publisher fmt::fmt rt) # 'rt' is needed for shared memory on Linux

# --- Executable 2: Consumer (Shared Memory) ---
add_executable(consumer_shm src/consumer_shm.cpp
        include/common.h)
target_link_libraries(consumer_shm fmt::fmt rt)

# --- Executable 3: Consumer (TCP) ---
add_executable(consumer_tcp src/consumer_tcp.cpp
        include/common.h)
target_link_libraries(consumer_tcp fmt::fmt)