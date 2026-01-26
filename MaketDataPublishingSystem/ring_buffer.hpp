#pragma once
#include <atomic>
#include <cstddef>

template<typename T, size_t SIZE>
struct RingBuffer {
    static_assert((SIZE & (SIZE - 1)) == 0, "SIZE must be power of 2");

    alignas(64) std::atomic<size_t> write_idx;
    alignas(64) std::atomic<size_t> read_idx;
    alignas(64) T buffer[SIZE];

    void init() {
        write_idx.store(0, std::memory_order_relaxed);
        read_idx.store(0, std::memory_order_relaxed);
    }

    // Producer only
    bool push(const T& item) {
        size_t w = write_idx.load(std::memory_order_relaxed);
        size_t r = read_idx.load(std::memory_order_acquire);

        if (w - r >= SIZE) return false; // full

        buffer[w & (SIZE - 1)] = item;
        write_idx.store(w + 1, std::memory_order_release);
        return true;
    }

    // Consumer only
    bool pop(T& out) {
        size_t r = read_idx.load(std::memory_order_relaxed);
        size_t w = write_idx.load(std::memory_order_acquire);

        if (r == w) return false; // empty

        out = buffer[r & (SIZE - 1)];
        read_idx.store(r + 1, std::memory_order_release);
        return true;
    }

    size_t size() const {
        size_t w = write_idx.load(std::memory_order_acquire);
        size_t r = read_idx.load(std::memory_order_acquire);
        return (w + SIZE - r) & (SIZE - 1);
    }

    constexpr size_t capacity() const { return SIZE - 1; }

    bool empty() const {
        size_t r = read_idx.load(std::memory_order_acquire);
        size_t w = write_idx.load(std::memory_order_acquire);
        return r == w;
    }
    
    bool full() const {
        size_t r = read_idx.load(std::memory_order_acquire);
        size_t w = write_idx.load(std::memory_order_acquire);
        return (w - r) >= SIZE;
    }

};
