cmake_minimum_required(VERSION 3.16)
project(MarketDataSystem)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED COMPONENTS system)
find_package(fmt REQUIRED)
find_package(nlohmann_json REQUIRED)

include_directories(${Boost_INCLUDE_DIRS})

add_executable(publisher publisher.cpp ring_buffer.h tcp_server.h message.h)
target_link_libraries(publisher ${Boost_LIBRARIES} fmt::fmt)

add_executable(consumer_shm consumer_shm.cpp ring_buffer.h message.h)
target_link_libraries(consumer_shm fmt::fmt)

add_executable(consumer_tcp consumer_tcp.cpp message.h)
target_link_libraries(consumer_tcp ${Boost_LIBRARIES} fmt::fmt nlohmann_json::nlohmann_json)