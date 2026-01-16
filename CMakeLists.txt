cmake_minimum_required(VERSION 3.14)
project(market_data_system CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Optimization flags
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -Wall -Wextra")

# Fetch fmt library
include(FetchContent)
FetchContent_Declare(
  fmt
  GIT_REPOSITORY https://github.com/fmtlib/fmt.git
  GIT_TAG        10.1.1 
)
FetchContent_MakeAvailable(fmt)

# Include directories
include_directories(include)

# Threading support
find_package(Threads REQUIRED)

# Executables
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher fmt::fmt Threads::Threads)

add_executable(consumer_shm src/consumer_shm.cpp)
target_link_libraries(consumer_shm fmt::fmt Threads::Threads)

add_executable(consumer_tcp src/consumer_tcp.cpp)
target_link_libraries(consumer_tcp fmt::fmt Threads::Threads)
