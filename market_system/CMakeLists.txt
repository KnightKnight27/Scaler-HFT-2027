cmake_minimum_required(VERSION 3.10)
project(market_system LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# HFT flags: -O3, native arch, thin LTO (parallel)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-O3 -march=native -pipe -flto=auto -fno-fat-lto-objects)
    add_link_options(-flto=auto)
endif()

# Dependencies
find_package(Threads REQUIRED)
find_package(fmt REQUIRED)
find_package(Boost REQUIRED COMPONENTS system)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FLATBUFFERS REQUIRED flatbuffers)

include_directories(${Boost_INCLUDE_DIRS})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Common library: cycle_clock (RDTSC) + shm_ring (SPSC)
add_library(common STATIC src/cycle_clock.cpp src/shm_ring.cpp)
target_link_libraries(common PUBLIC Threads::Threads fmt::fmt rt)

# Publisher: TCP (FlatBuffers) + SHM (binary)
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher PRIVATE common ${Boost_LIBRARIES} ${FLATBUFFERS_LIBRARIES})

# TCP Consumer: FlatBuffers zero-copy deserialize
add_executable(tcp_consumer src/tcp_consumer.cpp)
target_link_libraries(tcp_consumer PRIVATE common ${Boost_LIBRARIES} ${FLATBUFFERS_LIBRARIES})

# SHM Consumer: Lock-free SPSC ring buffer
add_executable(shm_consumer src/shm_consumer.cpp)
target_link_libraries(shm_consumer PRIVATE common)

install(TARGETS publisher tcp_consumer shm_consumer DESTINATION bin)
