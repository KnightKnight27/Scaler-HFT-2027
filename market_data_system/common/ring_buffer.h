#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>

/// Cache line size for alignment (64 bytes on most x86-64 processors)
static constexpr size_t CACHE_LINE_SIZE = 64;

/// Lock-free Single Producer Single Consumer (SPSC) ring buffer
/// Optimized for HFT with cache-line alignment and asymmetric memory ordering
template<typename T, size_t CAPACITY>
class alignas(CACHE_LINE_SIZE) SPSCRingBuffer {
    static_assert((CAPACITY & (CAPACITY - 1)) == 0, "Capacity must be power of 2");
    static_assert(CAPACITY > 0, "Capacity must be greater than 0");

public:
    SPSCRingBuffer() : write_idx_(0), read_idx_(0) {
        static_assert(std::atomic<uint32_t>::is_always_lock_free,
                      "uint32_t atomics must be lock-free for HFT");
    }

    /// Producer: Push data into ring buffer
    /// Returns true if successful, false if buffer is full
    [[nodiscard]] bool push(const T& item) {
        // Load own cursor with relaxed ordering (no synchronization needed)
        const uint32_t current_write = write_idx_.load(std::memory_order_relaxed);

        // Calculate next position using bitwise AND (fast modulo for power-of-2)
        const uint32_t next_write = (current_write + 1) & (CAPACITY - 1);

        // Load consumer's cursor with acquire ordering
        // This synchronizes-with the consumer's release store
        // Ensures we see all consumer's previous operations
        const uint32_t current_read = read_idx_.load(std::memory_order_acquire);

        // Check if queue is full
        if (next_write == current_read) {
            return false;  // Queue full
        }

        // Write data (happens-before the release store below)
        buffer_[current_write] = item;

        // Publish write with release ordering
        // This synchronizes-with consumer's acquire load
        // Ensures data write is visible before cursor update
        write_idx_.store(next_write, std::memory_order_release);

        return true;
    }

    /// Consumer: Pop data from ring buffer
    /// Returns true if successful, false if buffer is empty
    [[nodiscard]] bool pop(T& item) {
        // Load own cursor with relaxed ordering
        const uint32_t current_read = read_idx_.load(std::memory_order_relaxed);

        // Load producer's cursor with acquire ordering
        // This synchronizes-with producer's release store
        // Ensures we see the data write before cursor update
        const uint32_t current_write = write_idx_.load(std::memory_order_acquire);

        // Check if queue is empty
        if (current_read == current_write) {
            return false;  // Queue empty
        }

        // Read data (happens-after the acquire load above)
        item = buffer_[current_read];

        // Update read cursor with release ordering
        // This synchronizes-with producer's acquire load
        const uint32_t next_read = (current_read + 1) & (CAPACITY - 1);
        read_idx_.store(next_read, std::memory_order_release);

        return true;
    }

    /// Fast approximate size check (may be stale but avoids synchronization)
    [[nodiscard]] size_t approximate_size() const noexcept {
        // Both loads are relaxed - no synchronization overhead
        const uint32_t write = write_idx_.load(std::memory_order_relaxed);
        const uint32_t read = read_idx_.load(std::memory_order_relaxed);
        return (write - read) & (CAPACITY - 1);
    }

    /// Check if buffer is approximately empty
    [[nodiscard]] bool approximate_empty() const noexcept {
        return approximate_size() == 0;
    }

private:
    // Storage for ring buffer elements
    T buffer_[CAPACITY];

    // Producer-owned cursor (written by producer, read by consumer)
    // Cache-line aligned to prevent false sharing with read_idx_
    alignas(CACHE_LINE_SIZE) std::atomic<uint32_t> write_idx_;

    // Consumer-owned cursor (written by consumer, read by producer)
    // Cache-line aligned to prevent false sharing with write_idx_
    alignas(CACHE_LINE_SIZE) std::atomic<uint32_t> read_idx_;

    // Padding to prevent false sharing with adjacent objects in memory
    char padding_[CACHE_LINE_SIZE - sizeof(uint32_t)];
};
