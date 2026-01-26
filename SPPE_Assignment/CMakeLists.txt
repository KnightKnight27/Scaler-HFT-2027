cmake_minimum_required(VERSION 3.17)
project(MarketDataSystem LANGUAGES CXX)

# Use vcpkg toolchain if available
if(DEFINED ENV{VCPKG_ROOT})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
        CACHE STRING "Vcpkg toolchain file")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Find dependencies
# Boost.Asio is header-only, we just need Boost headers
find_package(Boost REQUIRED)
find_package(fmt REQUIRED)
find_package(nlohmann_json REQUIRED)

# Include directories
include_directories(${PROJECT_SOURCE_DIR}/include)

# Publisher executable
add_executable(publisher
    src/publisher/main.cpp
)
target_link_libraries(publisher PRIVATE
    Boost::boost
    fmt::fmt
    nlohmann_json::nlohmann_json
)

# Shared memory consumer executable
add_executable(consumer_shm
    src/consumer_shm/main.cpp
)
target_link_libraries(consumer_shm PRIVATE
    fmt::fmt
    nlohmann_json::nlohmann_json
)

# TCP consumer executable
add_executable(consumer_tcp
    src/consumer_tcp/main.cpp
)
target_link_libraries(consumer_tcp PRIVATE
    Boost::boost
    fmt::fmt
    nlohmann_json::nlohmann_json
)

# Standard optimization flags for Release builds
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
