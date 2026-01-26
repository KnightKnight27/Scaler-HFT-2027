cmake_minimum_required(VERSION 3.14)
project(market_data_system CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

# Fetch fmt library
include(FetchContent)
FetchContent_Declare(fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG 10.1.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(fmt)

# Include headers
include_directories(include)

# Find threads
find_package(Threads REQUIRED)

# Build executables
add_executable(publisher src/publisher.cpp)
add_executable(consumer_shm src/consumer_shm.cpp)
add_executable(consumer_tcp src/consumer_tcp.cpp)

# Link libraries
target_link_libraries(publisher fmt::fmt Threads::Threads)
target_link_libraries(consumer_shm fmt::fmt Threads::Threads)
target_link_libraries(consumer_tcp fmt::fmt Threads::Threads)
