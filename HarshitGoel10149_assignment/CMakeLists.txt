cmake_minimum_required(VERSION 3.15)
project(hft_md CXX)

# Set aggressive optimization flags
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Performance flags
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto -fno-exceptions -fno-rtti")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fomit-frame-pointer -mno-red-zone")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mpush-args -mhard-float -falign-functions=32")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -falign-loops=32 -fno-stack-protector")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fvisibility=hidden -funroll-loops")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -ffast-math -ftree-vectorize")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Werror")

# Linker flags
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--strip-all")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static-libgcc -static-libstdc++")

# Check for NUMA
find_library(NUMA_LIB numa)
if(NUMA_LIB)
    message(STATUS "Found NUMA library")
    set(EXTRA_LIBS ${EXTRA_LIBS} ${NUMA_LIB})
endif()

# Add executable targets
add_executable(publisher src/publisher.cpp)
add_executable(shm_consumer src/shm_consumer.cpp)
add_executable(tcp_consumer src/tcp_consumer.cpp)

# Link libraries
target_link_libraries(publisher pthread rt ${EXTRA_LIBS})
target_link_libraries(shm_consumer pthread rt ${EXTRA_LIBS})
target_link_libraries(tcp_consumer pthread)

# Set include directories
target_include_directories(publisher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(shm_consumer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(tcp_consumer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Enable huge pages if available
option(USE_HUGE_PAGES "Use huge pages for shared memory" ON)
if(USE_HUGE_PAGES)
    target_compile_definitions(publisher PRIVATE USE_HUGE_PAGES)
    target_compile_definitions(shm_consumer PRIVATE USE_HUGE_PAGES)
endif()

# Profile Guided Optimization support
option(USE_PGO_GENERATE "Generate PGO profile data" OFF)
option(USE_PGO_USE "Use PGO profile data for optimization" OFF)

if(USE_PGO_GENERATE AND USE_PGO_USE)
    message(FATAL_ERROR "Cannot use USE_PGO_GENERATE and USE_PGO_USE at the same time")
endif()

if(USE_PGO_GENERATE)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fprofile-generate=${CMAKE_BINARY_DIR}/pgo_data")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fprofile-generate=${CMAKE_BINARY_DIR}/pgo_data")
    message(STATUS "PGO: Generating profile data to ${CMAKE_BINARY_DIR}/pgo_data")
endif()

if(USE_PGO_USE)
    # Use -Wno-error=missing-profile to allow build even if some profile data is missing
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fprofile-use=${CMAKE_BINARY_DIR}/pgo_data -fprofile-correction -Wno-error=missing-profile")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fprofile-use=${CMAKE_BINARY_DIR}/pgo_data")
    message(STATUS "PGO: Using profile data from ${CMAKE_BINARY_DIR}/pgo_data")
endif()

# Install targets
install(TARGETS publisher shm_consumer tcp_consumer
        RUNTIME DESTINATION bin
        PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ)