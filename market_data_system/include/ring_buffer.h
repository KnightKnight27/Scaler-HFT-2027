#pragma once

#include <atomic>
#include <cstddef>
#include "market_data.h"

// Lock-free SPSC Ring Buffer for shared memory
struct RingBuffer {
    // Cache line aligned to avoid false sharing
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};

    MarketData buffer[BUFFER_SIZE];

    // Producer: try to push data
    bool push(const MarketData& data) {
        size_t curr_write = write_idx.load(std::memory_order_relaxed);
        size_t curr_read = read_idx.load(std::memory_order_acquire);

        // Check if buffer is full
        if (curr_write - curr_read >= BUFFER_SIZE) {
            return false;
        }

        // Write data
        buffer[curr_write % BUFFER_SIZE] = data;

        // Update write index (release ensures data is visible before index update)
        write_idx.store(curr_write + 1, std::memory_order_release);
        return true;
    }

    // Consumer: try to pop data
    bool pop(MarketData& data) {
        size_t curr_write = write_idx.load(std::memory_order_acquire);
        size_t curr_read = read_idx.load(std::memory_order_relaxed);

        // Check if buffer is empty
        if (curr_read >= curr_write) {
            return false;
        }

        // Read data
        data = buffer[curr_read % BUFFER_SIZE];

        // Update read index
        read_idx.store(curr_read + 1, std::memory_order_release);
        return true;
    }
};
