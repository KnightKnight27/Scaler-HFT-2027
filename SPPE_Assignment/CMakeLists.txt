
cmake_minimum_required(VERSION 3.17)
project(HFT_Market_Data LANGUAGES CXX)

# Ensure vcpkg toolchain is used if available
if(DEFINED ENV{VCPKG_ROOT})
	set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)



# Find vcpkg-managed packages
find_package(Boost REQUIRED COMPONENTS asio)
find_package(fmt REQUIRED)
find_package(Flatbuffers REQUIRED)


# Add FlatBuffers generated files to include path
include_directories(src/common)





# Common library (with logger implementation)
add_library(common STATIC
	src/common/logger.cpp
)
target_include_directories(common PUBLIC src/common)
target_link_libraries(common PUBLIC Boost::asio fmt flatbuffers::flatbuffers)


# Networking library (header-only)
add_library(networking INTERFACE)
target_include_directories(networking INTERFACE src/networking)
target_link_libraries(networking INTERFACE Boost::asio)



# Production executables: publisher, consumer_uds, consumer_shm

add_executable(publisher src/publisher/main.cpp src/publisher/data_generator.hpp)
target_link_libraries(publisher PRIVATE common networking fmt::fmt numa)


add_executable(consumer_tcp src/consumer_tcp/main.cpp)
target_link_libraries(consumer_tcp PRIVATE common networking fmt::fmt numa)


add_executable(consumer_shm src/consumer_shm/main.cpp)
target_link_libraries(consumer_shm PRIVATE common networking fmt::fmt numa)





# Global optimization flags
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto")
