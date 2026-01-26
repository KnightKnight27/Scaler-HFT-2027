cmake_minimum_required(VERSION 3.16)
project(market_data_pubsub LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

# Find dependencies
find_package(Boost REQUIRED)

# Try to find fmt, fallback to FetchContent if not found
find_package(fmt QUIET)
if(NOT fmt_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        fmt
        GIT_REPOSITORY https://github.com/fmtlib/fmt.git
        GIT_TAG 10.2.1
    )
    FetchContent_MakeAvailable(fmt)
endif()

# Publisher executable
add_executable(md_publisher publisher.cpp)
target_include_directories(md_publisher PRIVATE ${Boost_INCLUDE_DIRS} include)
target_compile_definitions(md_publisher PRIVATE BOOST_ASIO_DISABLE_BOOST_SYSTEM BOOST_ASIO_USE_STD_SYSTEM_ERROR)
target_link_libraries(md_publisher PRIVATE fmt::fmt pthread)

# Shared Memory Consumer executable
add_executable(md_shm_consumer shm_consumer.cpp)
target_include_directories(md_shm_consumer PRIVATE include)
target_link_libraries(md_shm_consumer PRIVATE fmt::fmt pthread)

# TCP Consumer executable
add_executable(md_tcp_consumer tcp_consumer.cpp)
target_include_directories(md_tcp_consumer PRIVATE ${Boost_INCLUDE_DIRS} include)
target_compile_definitions(md_tcp_consumer PRIVATE BOOST_ASIO_DISABLE_BOOST_SYSTEM BOOST_ASIO_USE_STD_SYSTEM_ERROR)
target_link_libraries(md_tcp_consumer PRIVATE fmt::fmt pthread)

# Link rt library on Linux (not needed on macOS)
if(NOT APPLE)
    target_link_libraries(md_publisher PRIVATE rt)
    target_link_libraries(md_shm_consumer PRIVATE rt)
    target_link_libraries(md_tcp_consumer PRIVATE rt)
endif()
