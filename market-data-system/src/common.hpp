#pragma once

#include <cstdint>
#include <atomic>
#include <cstring>

// Configuration
constexpr size_t RING_BUFFER_SIZE = 4096;
constexpr const char* SHM_NAME = "MarketDataShm";
// Size large enough to hold the struct. 
// RingBuffer size approx: 4096 * 32 bytes + overhead. ~130KB.
constexpr size_t SHM_SIZE = sizeof(size_t) * 2 + 128 + (sizeof(double) * 2 + 16 + 8) * RING_BUFFER_SIZE; 

struct Message {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

struct RingBuffer {
    // aligning to 64 bytes to prevent false sharing
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};
    Message buffer[RING_BUFFER_SIZE];
};
