cmake_minimum_required(VERSION 3.10)
project(MarketDataStep7)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find dependencies
find_package(Boost REQUIRED COMPONENTS system)
find_package(fmt REQUIRED)

include_directories(${Boost_INCLUDE_DIRS} include)

# Publisher
add_executable(publisher
    src/main_publisher.cpp
)
target_link_libraries(publisher PRIVATE ${Boost_LIBRARIES} fmt::fmt pthread)

# SHM Consumer
add_executable(shm_consumer
    src/main_shm_consumer.cpp
)
target_link_libraries(shm_consumer PRIVATE fmt::fmt pthread)

# TCP Consumer
add_executable(tcp_consumer
    src/main_tcp_consumer.cpp
)
target_link_libraries(tcp_consumer PRIVATE ${Boost_LIBRARIES} fmt::fmt pthread)
