cmake_minimum_required(VERSION 3.14)
project(MarketDataPublisher CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -march=native -DNDEBUG")

include(FetchContent)

# Fetch Asio
FetchContent_Declare(
  asio
  GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
  GIT_TAG        asio-1-30-2
)
FetchContent_MakeAvailable(asio)

# Fetch fmt
FetchContent_Declare(
  fmt
  GIT_REPOSITORY https://github.com/fmtlib/fmt.git
  GIT_TAG        10.1.1
)
FetchContent_MakeAvailable(fmt)

# Fetch nlohmann_json
FetchContent_Declare(
  json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG        v3.11.2
)
FetchContent_MakeAvailable(json)

# Ensure properties are populated (MakeAvailable does this, but explicit check for variables)
FetchContent_GetProperties(asio)
if(NOT asio_POPULATED)
  FetchContent_Populate(asio)
endif()

# Includes
include_directories(common)
include_directories(${asio_SOURCE_DIR}/asio/include)
# Fallback if variable is empty (shouldn't be)
include_directories(${CMAKE_BINARY_DIR}/_deps/asio-src/asio/include)

# Targets
add_executable(publisher publisher/main.cpp)
target_link_libraries(publisher PRIVATE fmt::fmt nlohmann_json::nlohmann_json pthread rt) 

add_executable(consumer_shm consumer_shm/main.cpp)
target_link_libraries(consumer_shm PRIVATE fmt::fmt nlohmann_json::nlohmann_json pthread rt)

add_executable(consumer_tcp consumer_tcp/main.cpp)
target_link_libraries(consumer_tcp PRIVATE fmt::fmt nlohmann_json::nlohmann_json pthread)
