cmake_minimum_required(VERSION 3.10)
project(MarketData)

set(CMAKE_CXX_STANDARD 17)

find_package(Threads REQUIRED)

add_executable(publisher publisher.cpp)
add_executable(shm_consumer shm_consumer.cpp)
add_executable(tcp_consumer tcp_consumer.cpp)

target_link_libraries(publisher Threads::Threads)
target_link_libraries(shm_consumer Threads::Threads)
target_link_libraries(tcp_consumer Threads::Threads)

target_link_libraries(publisher Threads::Threads)
target_link_libraries(shm_consumer Threads::Threads)
target_link_libraries(tcp_consumer Threads::Threads)