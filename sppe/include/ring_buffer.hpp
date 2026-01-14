#pragma once

#include <atomic>
#include <cstddef>
#include <new>
#include "common.hpp"

namespace mds {

/**
 * Lock-free Single Producer Single Consumer (SPSC) Ring Buffer
 *
 * Design considerations for low latency:
 * 1. Cache-line padding between write_idx and read_idx to avoid false sharing
 * 2. Uses std::memory_order_acquire/release for proper synchronization
 * 3. Power-of-2 buffer size for efficient modulo (bitwise AND)
 * 4. No syscalls in hot path
 * 5. Contiguous memory layout for cache efficiency
 */
template<typename T, size_t Size>
struct alignas(CACHE_LINE_SIZE) RingBuffer {
    static_assert((Size & (Size - 1)) == 0, "Size must be a power of 2");
    static_assert(Size > 0, "Size must be positive");

    // Write index - only modified by producer
    // Aligned to cache line to prevent false sharing with read_idx
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> write_idx{0};

    // Padding to ensure write_idx and read_idx are on different cache lines
    char pad1[CACHE_LINE_SIZE - sizeof(std::atomic<size_t>)];

    // Read index - only modified by consumer
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> read_idx{0};

    // Padding after read_idx
    char pad2[CACHE_LINE_SIZE - sizeof(std::atomic<size_t>)];

    // Sequence number for detecting buffer wraps and missed messages
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> sequence{0};

    char pad3[CACHE_LINE_SIZE - sizeof(std::atomic<uint64_t>)];

    // The actual data buffer - cache-line aligned for optimal access
    alignas(CACHE_LINE_SIZE) T buffer[Size];

    // Mask for efficient modulo operation (Size must be power of 2)
    static constexpr size_t MASK = Size - 1;

    /**
     * Try to push an element (producer side)
     *
     * @param item The item to push
     * @return true if successful, false if buffer is full
     *
     * Memory ordering:
     * - Use relaxed load for write_idx (we're the only writer)
     * - Use acquire load for read_idx (synchronize with consumer's release store)
     * - Use release store for write_idx (synchronize with consumer's acquire load)
     */
    bool try_push(const T& item) noexcept {
        const size_t current_write = write_idx.load(std::memory_order_relaxed);
        const size_t next_write = (current_write + 1) & MASK;

        // Check if buffer is full
        // Use acquire to synchronize with consumer's release store of read_idx
        if (next_write == read_idx.load(std::memory_order_acquire)) {
            return false;  // Buffer full
        }

        // Write the data
        buffer[current_write] = item;

        // Publish the write - use release to ensure the data write is visible
        // before the index update is visible to the consumer
        write_idx.store(next_write, std::memory_order_release);

        return true;
    }

    /**
     * Try to pop an element (consumer side)
     *
     * @param item Reference to store the popped item
     * @return true if successful, false if buffer is empty
     *
     * Memory ordering:
     * - Use relaxed load for read_idx (we're the only reader)
     * - Use acquire load for write_idx (synchronize with producer's release store)
     * - Use release store for read_idx (synchronize with producer's acquire load)
     */
    bool try_pop(T& item) noexcept {
        const size_t current_read = read_idx.load(std::memory_order_relaxed);

        // Check if buffer is empty
        // Use acquire to synchronize with producer's release store of write_idx
        if (current_read == write_idx.load(std::memory_order_acquire)) {
            return false;  // Buffer empty
        }

        // Read the data
        item = buffer[current_read];

        // Update read index - use release to ensure the read is complete
        // before we signal that the slot is available
        read_idx.store((current_read + 1) & MASK, std::memory_order_release);

        return true;
    }

    /**
     * Check if buffer is empty (can be called from either side)
     * Uses seq_cst for a consistent view
     */
    bool empty() const noexcept {
        return read_idx.load(std::memory_order_seq_cst) ==
               write_idx.load(std::memory_order_seq_cst);
    }

    /**
     * Get current size (approximate, may be stale)
     */
    size_t size() const noexcept {
        const size_t w = write_idx.load(std::memory_order_relaxed);
        const size_t r = read_idx.load(std::memory_order_relaxed);
        return (w - r) & MASK;
    }

    /**
     * Get capacity
     */
    static constexpr size_t capacity() noexcept {
        return Size - 1;  // One slot is always empty to distinguish full from empty
    }

    /**
     * Reset the buffer (only safe when no concurrent access)
     */
    void reset() noexcept {
        write_idx.store(0, std::memory_order_relaxed);
        read_idx.store(0, std::memory_order_relaxed);
        sequence.store(0, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
    }
};

// Type alias for our market data ring buffer
using MarketDataRingBuffer = RingBuffer<MarketData, BUFFER_SIZE>;

} // namespace mds
