#pragma once

#include <atomic>
#include <cstddef>
#include "market_data.hpp"

namespace mds {

constexpr size_t BUFFER_SIZE = 1024;
constexpr size_t CACHE_LINE_SIZE = 64;

struct RingBuffer {
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> write_idx;
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> read_idx;
    alignas(CACHE_LINE_SIZE) MarketData buffer[BUFFER_SIZE];

    void init() {
        write_idx.store(0, std::memory_order_relaxed);
        read_idx.store(0, std::memory_order_relaxed);
    }

    bool push(const MarketData& data) {
        size_t current_write = write_idx.load(std::memory_order_relaxed);
        size_t next_write = (current_write + 1) % BUFFER_SIZE;

        if (next_write == read_idx.load(std::memory_order_acquire)) {
            return false;
        }

        buffer[current_write] = data;
        write_idx.store(next_write, std::memory_order_release);
        return true;
    }

    bool pop(MarketData& data) {
        size_t current_read = read_idx.load(std::memory_order_relaxed);

        if (current_read == write_idx.load(std::memory_order_acquire)) {
            return false;
        }

        data = buffer[current_read];
        read_idx.store((current_read + 1) % BUFFER_SIZE, std::memory_order_release);
        return true;
    }
};

}
