cmake_minimum_required(VERSION 3.16)
project(hft_md_system CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

find_package(fmt REQUIRED)
find_package(Boost REQUIRED)

add_executable(publisher publisher.cpp)
target_link_libraries(publisher PRIVATE fmt::fmt pthread Boost::boost)

add_executable(tcp_consumer tcp_consumer.cpp)
target_link_libraries(tcp_consumer PRIVATE fmt::fmt pthread Boost::boost)

add_executable(shm_consumer shm_consumer.cpp)
target_link_libraries(shm_consumer PRIVATE fmt::fmt pthread Boost::boost)
