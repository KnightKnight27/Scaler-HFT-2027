#pragma once

#include <cstdint>
#include <array>
#include <string_view>

// Market Data Message Structure
// Must be POD for shared memory usage
struct MarketDataMessage {
    char instrument[16]; // Fixed size for simplicity and alignment
    double bid;
    double ask;
    int64_t timestamp_ns;
};

// Queue Capacity - Power of 2 for bitwise wrapping
constexpr size_t RING_BUFFER_SIZE = 1024;
constexpr const char* SHM_NAME = "/market_data_shm";
constexpr uint16_t TCP_PORT = 12345;
