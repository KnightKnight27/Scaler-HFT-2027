// Lock-free SPSC Ring Buffer using std::atomic
#pragma once
#include "market_data.h"
#include <atomic>

constexpr size_t CACHE_LINE = 64;
constexpr size_t RING_MASK = RING_SIZE - 1;

struct RingBuffer {
    // Aligned to separate cache lines to avoid false sharing
    alignas(CACHE_LINE) std::atomic<size_t> write_idx{0};
    alignas(CACHE_LINE) std::atomic<size_t> read_idx{0};
    alignas(CACHE_LINE) MarketData buffer[RING_SIZE];

    // Producer calls this to add message
    bool push(const MarketData& msg) noexcept {
        size_t w = write_idx.load(std::memory_order_relaxed);
        size_t r = read_idx.load(std::memory_order_acquire);

        if (w - r >= RING_SIZE) return false;  // Buffer full

        buffer[w & RING_MASK] = msg;
        write_idx.store(w + 1, std::memory_order_release);
        return true;
    }

    // Consumer calls this to read message
    bool pop(MarketData& msg) noexcept {
        size_t r = read_idx.load(std::memory_order_relaxed);
        size_t w = write_idx.load(std::memory_order_acquire);

        if (r == w) return false;  // Buffer empty

        msg = buffer[r & RING_MASK];
        read_idx.store(r + 1, std::memory_order_release);
        return true;
    }
};
