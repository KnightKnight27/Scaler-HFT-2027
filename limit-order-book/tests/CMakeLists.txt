set(CMAKE_CXX_STANDARD 17)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Add test executable
add_executable(orderbook_test orderbook_test.cpp)

# Link with the main library
target_link_libraries(orderbook_test PRIVATE orderbook)

# Add test executable for Order structure
add_executable(order_test order_test.cpp)

# Link with the main library
target_link_libraries(order_test PRIVATE orderbook)