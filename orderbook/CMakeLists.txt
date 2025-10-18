cmake_minimum_required(VERSION 3.14)
project(OrderBook VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O3 -march=native")

add_executable(order_book_test
    main.cpp
    order_book.cpp
    order_book.hpp
)

target_compile_options(order_book_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -O3
    -march=native
)
