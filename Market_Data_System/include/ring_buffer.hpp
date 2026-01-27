#pragma once

#include <atomic>
#include <cstddef>
#include "market_data.hpp"

namespace mds {

// Cache line size for alignment
constexpr size_t CACHE_LINE_SIZE = 64;
constexpr size_t BUFFER_SIZE = 1024;  // Must be power of 2

// Lock-free SPSC Ring Buffer
// Single Producer, Single Consumer - no locks needed
struct RingBuffer {
    // Separate cache lines for write and read indices to avoid false sharing
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> write_idx{0};
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> read_idx{0};
    
    // Padding to ensure buffer starts on new cache line
    alignas(CACHE_LINE_SIZE) MarketData buffer[BUFFER_SIZE];

    // Try to push data (producer side)
    // Returns true if successful, false if buffer is full
    bool try_push(const MarketData& data) {
        const size_t current_write = write_idx.load(std::memory_order_relaxed);
        const size_t next_write = (current_write + 1) & (BUFFER_SIZE - 1);
        
        // Check if buffer is full
        if (next_write == read_idx.load(std::memory_order_acquire)) {
            return false;  // Buffer full
        }
        
        // Write data
        buffer[current_write] = data;
        
        // Publish the write (release ensures data is visible before index update)
        write_idx.store(next_write, std::memory_order_release);
        return true;
    }

    // Try to pop data (consumer side)
    // Returns true if successful, false if buffer is empty
    bool try_pop(MarketData& data) {
        const size_t current_read = read_idx.load(std::memory_order_relaxed);
        
        // Check if buffer is empty
        if (current_read == write_idx.load(std::memory_order_acquire)) {
            return false;  // Buffer empty
        }
        
        // Read data
        data = buffer[current_read];
        
        // Acknowledge the read (release ensures read is complete before index update)
        const size_t next_read = (current_read + 1) & (BUFFER_SIZE - 1);
        read_idx.store(next_read, std::memory_order_release);
        return true;
    }

    // Check if buffer is empty
    bool empty() const {
        return read_idx.load(std::memory_order_acquire) == 
               write_idx.load(std::memory_order_acquire);
    }

    // Get number of items in buffer
    size_t size() const {
        const size_t w = write_idx.load(std::memory_order_acquire);
        const size_t r = read_idx.load(std::memory_order_acquire);
        return (w >= r) ? (w - r) : (BUFFER_SIZE - r + w);
    }
};

} // namespace mds
