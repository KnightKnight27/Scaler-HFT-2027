cmake_minimum_required(VERSION 3.10)
project(LimitOrderBook VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

set(SOURCES
    main.cpp
    order_book.cpp
    memory_pool.cpp
)

set(HEADERS
    order.h
    order_book.h
    memory_pool.h
)

add_executable(order_book ${SOURCES} ${HEADERS})

target_compile_options(order_book PRIVATE
    $<$<CONFIG:Debug>:-fsanitize=address -fno-omit-frame-pointer>
    $<$<CONFIG:Release>:-flto>
)

target_link_options(order_book PRIVATE
    $<$<CONFIG:Debug>:-fsanitize=address>
    $<$<CONFIG:Release>:-flto>
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(order_book PRIVATE -pthread)
    target_link_libraries(order_book PRIVATE pthread)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID}")