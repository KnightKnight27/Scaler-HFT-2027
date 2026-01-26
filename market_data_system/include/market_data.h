// Market data message structure and constants
#pragma once
#include <cstddef>
#include <cstdint>

// Message structure for market data
struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

// Configuration
constexpr const char* SHM_NAME = "/market_data_shm";
constexpr int TCP_PORT = 9000;
constexpr size_t RING_SIZE = 1024;  // Must be power of 2
