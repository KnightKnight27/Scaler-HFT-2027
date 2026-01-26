cmake_minimum_required(VERSION 3.10)
project(market_data)

set(CMAKE_CXX_STANDARD 17)
add_definitions(-O3 -march=native)

find_package(Boost REQUIRED COMPONENTS system)
find_package(fmt REQUIRED)
find_package(nlohmann_json REQUIRED)

include_directories(include)

add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher Boost::system fmt::fmt nlohmann_json::nlohmann_json rt pthread)

add_executable(shm_consumer src/shm_consumer.cpp)
target_link_libraries(shm_consumer fmt::fmt rt pthread)

add_executable(tcp_consumer src/tcp_consumer.cpp)
target_link_libraries(tcp_consumer Boost::system fmt::fmt nlohmann_json::nlohmann_json pthread)
