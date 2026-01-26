#pragma once
#include <atomic>
#include <cstddef>
#include "message.h"

constexpr size_t RING_BUFFER_SIZE = 1024;

struct RingBuffer {
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};
    
    MarketMessage buffer[RING_BUFFER_SIZE];
};