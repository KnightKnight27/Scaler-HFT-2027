cmake_minimum_required(VERSION 3.16)
project(MarketDataSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fetch fmt library
include(FetchContent)

FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG 10.2.1
)
FetchContent_MakeAvailable(fmt)

# Fetch nlohmann/json
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)
FetchContent_MakeAvailable(json)

# Find Boost (Asio is header-only but needs Boost.System)
find_package(Boost 1.70 REQUIRED COMPONENTS system)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Executables
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher PRIVATE fmt::fmt nlohmann_json::nlohmann_json Boost::system rt pthread)

add_executable(shm_consumer src/shm_consumer.cpp)
target_link_libraries(shm_consumer PRIVATE fmt::fmt nlohmann_json::nlohmann_json rt pthread)

add_executable(tcp_consumer src/tcp_consumer.cpp)
target_link_libraries(tcp_consumer PRIVATE fmt::fmt nlohmann_json::nlohmann_json Boost::system pthread)
