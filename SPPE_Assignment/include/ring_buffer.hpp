#pragma once

#include <atomic>
#include <cstddef>
#include <optional>

// Simple lock-free Single-Producer Single-Consumer (SPSC) ring buffer.
// This implementation prioritizes readability over maximum performance.
template <typename T, size_t Capacity>
class RingBuffer {
    static_assert(Capacity > 0, "Capacity must be greater than 0");
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    RingBuffer() = default;

    // Disable copying (shared memory usage requires careful handling)
    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    // Try to push an item into the buffer
    // Returns true if successful, false if buffer is full
    bool push(const T& item) {
        size_t current_write = write_index_.load(std::memory_order_relaxed);
        size_t next_write = (current_write + 1) % Capacity;

        // Check if buffer is full
        if (next_write == read_index_.load(std::memory_order_acquire)) {
            return false;
        }

        buffer_[current_write] = item;
        write_index_.store(next_write, std::memory_order_release);
        return true;
    }

    // Try to pop an item from the buffer
    // Returns the item if successful, std::nullopt if buffer is empty
    std::optional<T> pop() {
        size_t current_read = read_index_.load(std::memory_order_relaxed);

        // Check if buffer is empty
        if (current_read == write_index_.load(std::memory_order_acquire)) {
            return std::nullopt;
        }

        T item = buffer_[current_read];
        read_index_.store((current_read + 1) % Capacity, std::memory_order_release);
        return item;
    }

    // Check if buffer is empty
    bool empty() const {
        return read_index_.load(std::memory_order_acquire) ==
               write_index_.load(std::memory_order_acquire);
    }

    // Check if buffer is full
    bool full() const {
        size_t next_write = (write_index_.load(std::memory_order_acquire) + 1) % Capacity;
        return next_write == read_index_.load(std::memory_order_acquire);
    }

    // Get current number of items in buffer
    size_t size() const {
        size_t write = write_index_.load(std::memory_order_acquire);
        size_t read = read_index_.load(std::memory_order_acquire);
        return (write + Capacity - read) % Capacity;
    }

    // Get buffer capacity (actual usable capacity is Capacity - 1)
    static constexpr size_t capacity() {
        return Capacity - 1;
    }

private:
    std::atomic<size_t> write_index_{0};
    std::atomic<size_t> read_index_{0};
    T buffer_[Capacity];
};
