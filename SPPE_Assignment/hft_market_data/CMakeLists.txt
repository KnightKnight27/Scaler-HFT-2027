cmake_minimum_required(VERSION 3.17)
project(HFT_Market_Data LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add subdirectories for modular build
add_subdirectory(src/common)
add_subdirectory(src/publisher)
add_subdirectory(src/consumer_shm)
add_subdirectory(src/consumer_tcp)

# Optionally add third_party and scripts as needed
