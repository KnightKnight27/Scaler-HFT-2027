cmake_minimum_required(VERSION 3.17)
project(HFT_Market_Data LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC")

# Find packages
find_package(Boost CONFIG REQUIRED)
find_package(fmt REQUIRED)
find_package(nlohmann_json REQUIRED)

include_directories(${BOOST_INCLUDE_DIR})
include_directories(src/common)

# Publisher
add_executable(publisher
    src/publisher/main.cpp
    src/publisher/data_generator.hpp
)
target_link_libraries(publisher PRIVATE fmt::fmt nlohmann_json::nlohmann_json)

# TCP Consumer
add_executable(tcp_consumer src/tcp_consumer/main.cpp)
target_link_libraries(tcp_consumer PRIVATE fmt::fmt nlohmann_json::nlohmann_json)

# SHM Consumer
add_executable(shm_consumer src/shm_consumer/main.cpp)
target_link_libraries(shm_consumer PRIVATE fmt::fmt nlohmann_json::nlohmann_json)

# Optimization flags
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto")
