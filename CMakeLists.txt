cmake_minimum_required(VERSION 3.10)
project(MarketDataSystem)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find dependencies
find_package(fmt REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(Boost REQUIRED)

# Include directories
include_directories(include ${Boost_INCLUDE_DIRS})

# Executables
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher fmt::fmt nlohmann_json::nlohmann_json ${Boost_LIBRARIES} pthread)

add_executable(shm_consumer src/shm_consumer.cpp)
target_link_libraries(shm_consumer fmt::fmt nlohmann_json::nlohmann_json ${Boost_LIBRARIES} pthread)

add_executable(tcp_consumer src/tcp_consumer.cpp)
target_link_libraries(tcp_consumer fmt::fmt nlohmann_json::nlohmann_json ${Boost_LIBRARIES} pthread)
