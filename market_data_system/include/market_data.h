#pragma once

#include <cstdint>
#include <cstring>
#include <chrono>

// Constants
constexpr size_t BUFFER_SIZE = 1024;
constexpr const char* SHM_NAME = "/market_data_shm";
constexpr int TCP_PORT = 9999;
constexpr const char* TCP_HOST = "127.0.0.1";

// Market data structure
struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;

    void set_instrument(const char* inst) {
        strncpy(instrument, inst, sizeof(instrument) - 1);
        instrument[sizeof(instrument) - 1] = '\0';
    }
};

// Get current time in nanoseconds
inline int64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count();
}
