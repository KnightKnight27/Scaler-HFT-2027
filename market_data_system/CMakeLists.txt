cmake_minimum_required(VERSION 3.16)
project(market_data_system LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

find_package(Boost 1.69 REQUIRED)
find_package(fmt REQUIRED)

add_executable(publisher publisher/main.cpp)
target_include_directories(publisher PRIVATE ${Boost_INCLUDE_DIRS} common)
target_link_libraries(publisher PRIVATE fmt::fmt pthread)

add_executable(shm_consumer shm_consumer/main.cpp)
target_include_directories(shm_consumer PRIVATE common)
target_link_libraries(shm_consumer PRIVATE fmt::fmt pthread)

add_executable(tcp_consumer tcp_consumer/main.cpp)
target_include_directories(tcp_consumer PRIVATE ${Boost_INCLUDE_DIRS} common)
target_link_libraries(tcp_consumer PRIVATE fmt::fmt pthread)

if(NOT APPLE)
    target_link_libraries(publisher PRIVATE rt)
    target_link_libraries(shm_consumer PRIVATE rt)
    target_link_libraries(tcp_consumer PRIVATE rt)
endif()
