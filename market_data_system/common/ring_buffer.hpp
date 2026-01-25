#pragma once
#include <atomic>
#include <cstddef>
#include "message.hpp"

#define LIKELY(x)   __builtin_expect(!!(x), 1)
#define UNLIKELY(x) __builtin_expect(!!(x), 0)

namespace market_data {

static constexpr size_t CACHE_LINE_SIZE = 64;
static constexpr size_t RING_BUFFER_CAPACITY = 1024;
static constexpr size_t RING_BUFFER_MASK = RING_BUFFER_CAPACITY - 1;
static_assert((RING_BUFFER_CAPACITY & RING_BUFFER_MASK) == 0, "Capacity must be power of 2");

inline void cpu_pause() {
#if defined(__x86_64__) || defined(_M_X64)
    __asm__ __volatile__("pause");
#elif defined(__aarch64__)
    __asm__ __volatile__("yield");
#endif
}

inline void prefetch_read(const void* ptr) { __builtin_prefetch(ptr, 0, 3); }
inline void prefetch_write(void* ptr) { __builtin_prefetch(ptr, 1, 3); }

struct RingBuffer {
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> write_idx{0};
    char padding1[CACHE_LINE_SIZE - sizeof(std::atomic<size_t>)];
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> read_idx{0};
    char padding2[CACHE_LINE_SIZE - sizeof(std::atomic<size_t>)];
    Message buffer[RING_BUFFER_CAPACITY];

    void init() {
        write_idx.store(0, std::memory_order_relaxed);
        read_idx.store(0, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_seq_cst);
    }

    bool push(const Message& msg) {
        const size_t write = write_idx.load(std::memory_order_relaxed);
        const size_t next_write = (write + 1) & RING_BUFFER_MASK;
        if (UNLIKELY(next_write == read_idx.load(std::memory_order_acquire))) return false;
        prefetch_write(&buffer[(write + 1) & RING_BUFFER_MASK]);
        buffer[write] = msg;
        write_idx.store(next_write, std::memory_order_release);
        return true;
    }

    bool pop(Message& msg) {
        const size_t read = read_idx.load(std::memory_order_relaxed);
        if (UNLIKELY(read == write_idx.load(std::memory_order_acquire))) return false;
        prefetch_read(&buffer[(read + 1) & RING_BUFFER_MASK]);
        msg = buffer[read];
        read_idx.store((read + 1) & RING_BUFFER_MASK, std::memory_order_release);
        return true;
    }

    void pop_wait(Message& msg) { while (!pop(msg)) cpu_pause(); }
    bool empty() const { return read_idx.load(std::memory_order_acquire) == write_idx.load(std::memory_order_acquire); }
    size_t size() const {
        return (write_idx.load(std::memory_order_acquire) + RING_BUFFER_CAPACITY -
                read_idx.load(std::memory_order_acquire)) & RING_BUFFER_MASK;
    }
    static constexpr size_t capacity() { return RING_BUFFER_CAPACITY; }
};

static_assert(std::atomic<size_t>::is_always_lock_free, "Atomics must be lock-free");

} // namespace market_data
