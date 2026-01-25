#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include "message.hpp"
#include "fast_timestamp.hpp"

namespace market_data {

// Cache line size for padding to avoid false sharing
static constexpr size_t CACHE_LINE_SIZE = 64;

// Ring buffer capacity - MUST be power of 2 for efficient modulo via bitmask
static constexpr size_t RING_BUFFER_CAPACITY = 1024;
static constexpr size_t RING_BUFFER_MASK = RING_BUFFER_CAPACITY - 1;

// Compile-time check that capacity is power of 2
static_assert((RING_BUFFER_CAPACITY & RING_BUFFER_MASK) == 0,
              "RING_BUFFER_CAPACITY must be a power of 2");

// Lock-free Single Producer Single Consumer Ring Buffer
// Designed for shared memory usage with mmap
//
// Memory Ordering Strategy:
// - Producer: relaxed load of write_idx (own), acquire load of read_idx (other's)
// - Producer: release store of write_idx after writing data
// - Consumer: relaxed load of read_idx (own), acquire load of write_idx (other's)
// - Consumer: release store of read_idx after reading data
//
// This ensures:
// 1. Data is fully written before write_idx is updated (release-acquire pair)
// 2. Data is fully read before read_idx is updated (release-acquire pair)
// 3. No torn reads/writes on the indices (atomic operations)
//
struct RingBuffer {
    // Write index - only modified by producer, read by consumer
    // Aligned to cache line to prevent false sharing with read_idx
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> write_idx{0};

    // Padding to ensure read_idx is on a separate cache line
    char padding1[CACHE_LINE_SIZE - sizeof(std::atomic<size_t>)];

    // Read index - only modified by consumer, read by producer
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> read_idx{0};

    // Padding after read_idx to prevent false sharing with buffer
    char padding2[CACHE_LINE_SIZE - sizeof(std::atomic<size_t>)];

    // The actual message buffer - each Message is 64-byte aligned
    Message buffer[RING_BUFFER_CAPACITY];

    // Initialize the ring buffer (call once from producer before any operations)
    void init() {
        write_idx.store(0, std::memory_order_relaxed);
        read_idx.store(0, std::memory_order_relaxed);
        // Full fence to ensure initialization is visible to all threads
        std::atomic_thread_fence(std::memory_order_seq_cst);
    }

    // Producer: Try to push a message
    // Returns true if successful, false if buffer is full
    // Hot path - optimized for minimal latency
    bool push(const Message& msg) {
        // Load our own index with relaxed ordering (we're the only writer)
        const size_t write = write_idx.load(std::memory_order_relaxed);

        // Calculate next position using bitmask (faster than modulo)
        const size_t next_write = (write + 1) & RING_BUFFER_MASK;

        // Load consumer's index with acquire to see their latest progress
        // This synchronizes with consumer's release store of read_idx
        const size_t read = read_idx.load(std::memory_order_acquire);

        // Check if buffer is full (we'd overwrite unread data)
        if (UNLIKELY(next_write == read)) {
            return false;
        }

        // Prefetch the next slot we'll write to (cache optimization)
        prefetch_write(&buffer[(write + 1) & RING_BUFFER_MASK]);

        // Write the message to current slot
        buffer[write] = msg;

        // Publish the write with release ordering
        // This ensures the message write above is visible before the index update
        // Consumer's acquire load will synchronize with this
        write_idx.store(next_write, std::memory_order_release);

        return true;
    }

    // Consumer: Try to pop a message
    // Returns true if successful, false if buffer is empty
    // Hot path - optimized for minimal latency
    bool pop(Message& msg) {
        // Load our own index with relaxed ordering (we're the only writer)
        const size_t read = read_idx.load(std::memory_order_relaxed);

        // Load producer's index with acquire to see their latest data
        // This synchronizes with producer's release store of write_idx
        const size_t write = write_idx.load(std::memory_order_acquire);

        // Check if buffer is empty
        if (UNLIKELY(read == write)) {
            return false;
        }

        // Prefetch the next slot we'll read from (cache optimization)
        prefetch_read(&buffer[(read + 1) & RING_BUFFER_MASK]);

        // Read the message from current slot
        msg = buffer[read];

        // Calculate next position using bitmask
        const size_t next_read = (read + 1) & RING_BUFFER_MASK;

        // Advance read index with release ordering
        // This ensures we've fully read the message before advancing
        // Also prevents the producer from overwriting before we're done
        read_idx.store(next_read, std::memory_order_release);

        return true;
    }

    // Blocking pop with spin-wait
    // Uses CPU pause instruction to be friendly to hyper-threading
    void pop_wait(Message& msg) {
        while (!pop(msg)) {
            cpu_pause();  // Yield to hyper-thread sibling
        }
    }

    // Check if empty (approximate, for diagnostics only)
    // Not suitable for synchronization decisions
    bool empty() const {
        return read_idx.load(std::memory_order_acquire) ==
               write_idx.load(std::memory_order_acquire);
    }

    // Get current size (approximate, for diagnostics only)
    size_t size() const {
        const size_t write = write_idx.load(std::memory_order_acquire);
        const size_t read = read_idx.load(std::memory_order_acquire);
        return (write + RING_BUFFER_CAPACITY - read) & RING_BUFFER_MASK;
    }

    // Get capacity
    static constexpr size_t capacity() {
        return RING_BUFFER_CAPACITY;
    }
};

// Verify atomics are lock-free (critical for low-latency)
static_assert(std::atomic<size_t>::is_always_lock_free,
              "size_t atomic must be lock-free for SPSC queue");

// Verify no unexpected padding
static_assert(offsetof(RingBuffer, read_idx) >= CACHE_LINE_SIZE,
              "read_idx must be on separate cache line from write_idx");

} // namespace market_data
