cmake_minimum_required(VERSION 3.10)
project(market_data_system)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find packages (same approach as boost_TCP/CMakeLists.txt)
find_package(Boost REQUIRED COMPONENTS system)
find_package(spdlog REQUIRED)

# Publisher (Process A)
add_executable(publisher publisher.cpp)
target_link_libraries(publisher 
    Boost::system 
    spdlog::spdlog 
    pthread 
    rt
)

# SHM Consumer (Process B)
add_executable(shm_consumer shm_consumer.cpp)
target_link_libraries(shm_consumer 
    spdlog::spdlog 
    pthread 
    rt
)

# TCP Consumer (Process C)
add_executable(tcp_consumer tcp_consumer.cpp)
target_link_libraries(tcp_consumer 
    Boost::system 
    spdlog::spdlog 
    pthread
)