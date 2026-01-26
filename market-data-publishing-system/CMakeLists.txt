cmake_minimum_required(VERSION 3.16)
project(MarketDataSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release)

add_compile_options(
    -O3
    -march=native
    -Wall
    -Wextra
)

find_package(Boost REQUIRED COMPONENTS system)
find_package(fmt REQUIRED)
find_package(nlohmann_json REQUIRED)

include_directories(include)

add_executable(publisher
    src/publisher.cpp
)
target_link_libraries(publisher
    Boost::system
    fmt::fmt
    nlohmann_json::nlohmann_json
    pthread
)

add_executable(shm_consumer
    src/shm_consumer.cpp
)
target_link_libraries(shm_consumer
    fmt::fmt
    pthread
)

add_executable(tcp_consumer
    src/tcp_consumer.cpp
)
target_link_libraries(tcp_consumer
    Boost::system
    fmt::fmt
    nlohmann_json::nlohmann_json
    pthread
)
