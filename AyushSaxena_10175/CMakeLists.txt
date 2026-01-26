cmake_minimum_required(VERSION 3.15)
project(HFT_MarketData VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find fmt library
find_package(fmt REQUIRED)

# Compiler flags for optimization
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native")
set(CMAKE_BUILD_TYPE Release)

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Common sources
set(COMMON_SOURCES
    src/common/message.cpp
)

# Publisher executable
add_executable(publisher
    src/publisher/main.cpp
    ${COMMON_SOURCES}
)
target_link_libraries(publisher fmt::fmt)

# Shared Memory Consumer executable
add_executable(shm_consumer
    src/shm_consumer/main.cpp
    ${COMMON_SOURCES}
)
target_link_libraries(shm_consumer fmt::fmt)

# TCP Consumer executable
add_executable(tcp_consumer
    src/tcp_consumer/main.cpp
    ${COMMON_SOURCES}
)
target_link_libraries(tcp_consumer fmt::fmt)
