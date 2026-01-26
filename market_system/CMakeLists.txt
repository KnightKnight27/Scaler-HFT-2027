
cmake_minimum_required(VERSION 3.10)
project(market_system LANGUAGES CXX)


set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Performance build flags for GCC/Clang
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-O3 -march=native -fno-omit-frame-pointer -pipe)
endif()

find_package(Threads REQUIRED)
find_package(fmt REQUIRED)
find_package(Boost REQUIRED COMPONENTS system)

include_directories(${Boost_INCLUDE_DIRS})
# project headers
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

add_library(cycle_clock STATIC src/cycle_clock.cpp)
target_link_libraries(cycle_clock PRIVATE Threads::Threads fmt::fmt)

add_executable(publisher src/publisher.cpp src/shm_ring.cpp)
target_include_directories(publisher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(publisher PRIVATE fmt::fmt ${Boost_LIBRARIES} Threads::Threads cycle_clock)

add_executable(benchmark src/benchmark.cpp src/shm_ring.cpp)
target_include_directories(benchmark PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(benchmark PRIVATE fmt::fmt ${Boost_LIBRARIES} Threads::Threads cycle_clock)
target_compile_definitions(publisher PRIVATE NDEBUG)

add_executable(tcp_consumer src/tcp_consumer.cpp src/shm_ring.cpp)
target_include_directories(tcp_consumer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(tcp_consumer PRIVATE fmt::fmt ${Boost_LIBRARIES} Threads::Threads cycle_clock)
target_compile_definitions(tcp_consumer PRIVATE NDEBUG)

add_executable(shm_consumer src/shm_consumer.cpp src/shm_ring.cpp)
target_include_directories(shm_consumer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(shm_consumer PRIVATE fmt::fmt Threads::Threads cycle_clock)
target_compile_definitions(shm_consumer PRIVATE NDEBUG)

install(TARGETS publisher tcp_consumer shm_consumer DESTINATION bin)
