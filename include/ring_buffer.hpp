#pragma once

#include "common.hpp"
#include <atomic>
#include <cstddef>
#include <new>

// Cache line size for padding (typical 64 bytes)
constexpr size_t CACHE_LINE_SIZE = 64;

struct SPSC_RingBuffer {
    // Shared write index (Producer writes, Consumer reads)
    // alignas to prevent false sharing with read_idx
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> write_idx{0};

    // Shared read index (Consumer writes, Producer reads)
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> read_idx{0};

    // Data buffer
    // alignas to keep separate from indices if possible
    alignas(CACHE_LINE_SIZE) MarketDataMessage buffer[RING_BUFFER_SIZE];

    // Helper to check if full
    // Capacity is RING_BUFFER_SIZE - 1 to distinguish empty/full
    // But since we use masking/atomic wrapping, we can use full size if we are careful.
    // However, simplest SPSC is often (write - read) < capacity
    // We'll use infinite incrementing indices and mask them for access.
    
    bool push(const MarketDataMessage& msg) {
        size_t const current_write = write_idx.load(std::memory_order_relaxed);
        size_t const current_read = read_idx.load(std::memory_order_acquire);

        // Check availability
        if (current_write - current_read >= RING_BUFFER_SIZE) {
            return false; // Full
        }

        buffer[current_write % RING_BUFFER_SIZE] = msg;
        
        // Release ensures the data write completes before the index update is seen
        write_idx.store(current_write + 1, std::memory_order_release);
        return true;
    }

    bool pop(MarketDataMessage& msg) {
        size_t const current_read = read_idx.load(std::memory_order_relaxed);
        size_t const current_write = write_idx.load(std::memory_order_acquire);

        if (current_read == current_write) {
            return false; // Empty
        }

        msg = buffer[current_read % RING_BUFFER_SIZE];

        // Release ensures we finished reading before updating read_idx
        read_idx.store(current_read + 1, std::memory_order_release);
        return true;
    }
};
