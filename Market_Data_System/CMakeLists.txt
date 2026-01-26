cmake_minimum_required(VERSION 3.16)
project(MarketDataSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Find packages
find_package(Boost REQUIRED COMPONENTS system)
find_package(fmt CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Publisher executable
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher PRIVATE 
    Boost::system
    fmt::fmt
    nlohmann_json::nlohmann_json
)

# SHM Consumer executable
add_executable(shm_consumer src/shm_consumer.cpp)
target_link_libraries(shm_consumer PRIVATE 
    fmt::fmt
    nlohmann_json::nlohmann_json
)

# TCP Consumer executable
add_executable(tcp_consumer src/tcp_consumer.cpp)
target_link_libraries(tcp_consumer PRIVATE 
    Boost::system
    fmt::fmt
    nlohmann_json::nlohmann_json
)

# Windows-specific settings
if(WIN32)
    target_compile_definitions(publisher PRIVATE _WIN32_WINNT=0x0A00)
    target_compile_definitions(tcp_consumer PRIVATE _WIN32_WINNT=0x0A00)
endif()
