#pragma once
#include "common.h"
#include <atomic>

constexpr size_t CACHE_LINE = 64;
constexpr size_t RING_MASK = RING_SIZE - 1;  // For fast modulo (power of 2)

struct RingBuffer {
    alignas(CACHE_LINE) std::atomic<size_t> write_idx{0};
    alignas(CACHE_LINE) std::atomic<size_t> read_idx{0};
    alignas(CACHE_LINE) MarketData buffer[RING_SIZE];

    bool push(const MarketData& msg) noexcept {
        size_t w = write_idx.load(std::memory_order_relaxed);
        size_t r = read_idx.load(std::memory_order_acquire);
        if (w - r >= RING_SIZE) return false;
        buffer[w & RING_MASK] = msg;  // Bitmask faster than modulo
        write_idx.store(w + 1, std::memory_order_release);
        return true;
    }

    bool pop(MarketData& msg) noexcept {
        size_t r = read_idx.load(std::memory_order_relaxed);
        size_t w = write_idx.load(std::memory_order_acquire);
        if (r == w) return false;
        msg = buffer[r & RING_MASK];  // Bitmask faster than modulo
        read_idx.store(r + 1, std::memory_order_release);
        return true;
    }

    // Skip to latest (drain backlog)
    void skip_to_latest() noexcept {
        size_t w = write_idx.load(std::memory_order_acquire);
        read_idx.store(w, std::memory_order_release);
    }
};
