#ifndef RING_BUFFER_HPP
#define RING_BUFFER_HPP

#include <atomic>
#include <cstddef>
#include "market_data.hpp"

template<size_t Size>
struct RingBuffer {
    static constexpr size_t BufferSize = Size;
    
    // Use alignas(64) to prevent false sharing
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};
    
    MarketData buffer[Size];

    bool push(const MarketData& data) {
        size_t w = write_idx.load(std::memory_order_relaxed);
        size_t next_w = (w + 1) % Size;
        
        if (next_w == read_idx.load(std::memory_order_acquire)) {
            return false; // Buffer full
        }
        
        buffer[w] = data;
        write_idx.store(next_w, std::memory_order_release);
        return true;
    }

    bool pop(MarketData& data) {
        size_t r = read_idx.load(std::memory_order_relaxed);
        
        if (r == write_idx.load(std::memory_order_acquire)) {
            return false; // Buffer empty
        }
        
        data = buffer[r];
        read_idx.store((r + 1) % Size, std::memory_order_release);
        return true;
    }
};

#endif // RING_BUFFER_HPP
