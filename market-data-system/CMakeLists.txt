cmake_minimum_required(VERSION 3.14)
project(MarketDataSystem)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# fmt
message(STATUS "Fetching fmt...")
FetchContent_Declare(
  fmt
  GIT_REPOSITORY https://github.com/fmtlib/fmt.git
  GIT_TAG        e69e5f977d458f2650bb346dadf2ad30c5320281 # v10.2.1
)
FetchContent_MakeAvailable(fmt)

# nlohmann_json
message(STATUS "Fetching nlohmann_json...")
FetchContent_Declare(
  json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG        9cca280a4d0ccf0c08f47a99aa17d1968e6539ae # v3.11.3
)
FetchContent_MakeAvailable(json)

# asio (standalone)
message(STATUS "Fetching asio...")
FetchContent_Declare(
  asio
  GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
  GIT_TAG        51239aa8a6669c5c9941324739668bd6b4a53ae6 # asio-1-29-0
)
FetchContent_MakeAvailable(asio)

include_directories(${asio_SOURCE_DIR}/asio/include)

if(WIN32)
    add_definitions(-D_WIN32_WINNT=0x0601)
    link_libraries(ws2_32)
endif()

# Common headers
include_directories(src)

# Publisher
add_executable(publisher src/publisher.cpp)
target_link_libraries(publisher PRIVATE fmt::fmt nlohmann_json::nlohmann_json)
if(UNIX)
    target_link_libraries(publisher PRIVATE pthread rt)
endif()

# Consumer SHM
add_executable(consumer_shm src/consumer_shm.cpp)
target_link_libraries(consumer_shm PRIVATE fmt::fmt nlohmann_json::nlohmann_json)
if(UNIX)
    target_link_libraries(consumer_shm PRIVATE pthread rt)
endif()

# Consumer TCP
add_executable(consumer_tcp src/consumer_tcp.cpp)
target_link_libraries(consumer_tcp PRIVATE fmt::fmt nlohmann_json::nlohmann_json)
if(UNIX)
    target_link_libraries(consumer_tcp PRIVATE pthread)
endif()
