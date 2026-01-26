#pragma once
#include "defs.hpp"
#include "message.hpp"
#include <atomic>
#include <cstddef>
#include <cstring>

// Lock-free Single Producer Single Consumer Ring Buffer
// Uses cache line padding to prevent false sharing
template <typename T, size_t Capacity>
class SPSCRingBuffer
{
private:
    // Separate cache lines for producer and consumer indices
    alignas(CACHELINE_SIZE) std::atomic<size_t> write_idx_{0};
    char pad1_[CACHELINE_SIZE - sizeof(std::atomic<size_t>)];

    alignas(CACHELINE_SIZE) std::atomic<size_t> read_idx_{0};
    char pad2_[CACHELINE_SIZE - sizeof(std::atomic<size_t>)];

    // Data buffer with padding to prevent cache line sharing
    alignas(CACHELINE_SIZE) T buffer_[Capacity];

    // Static assertions for optimal performance
    STATIC_ASSERT((Capacity & (Capacity - 1)) == 0, "Capacity must be power of 2");
    STATIC_ASSERT(Capacity >= 8, "Capacity must be at least 8");
    STATIC_ASSERT(sizeof(T) % CACHELINE_SIZE == 0, "Type size should be cache line multiple");

public:
    SPSCRingBuffer() noexcept = default;
    ~SPSCRingBuffer() = default;

    // Non-copyable, non-movable
    SPSCRingBuffer(const SPSCRingBuffer &) = delete;
    SPSCRingBuffer &operator=(const SPSCRingBuffer &) = delete;
    SPSCRingBuffer(SPSCRingBuffer &&) = delete;
    SPSCRingBuffer &operator=(SPSCRingBuffer &&) = delete;

    // Producer: Check if space is available
    FORCE_INLINE HOT_CODE bool can_write(size_t count = 1) const noexcept
    {
        const size_t write_idx = write_idx_.load(std::memory_order_relaxed);
        const size_t read_idx = read_idx_.load(std::memory_order_acquire);
        return (write_idx - read_idx) < (Capacity - count);
    }

    // Producer: Get write pointer (no bounds check)
    FORCE_INLINE HOT_CODE T *acquire_write_slot() noexcept
    {
        const size_t write_idx = write_idx_.load(std::memory_order_relaxed);
        return &buffer_[write_idx & (Capacity - 1)];
    }

    // Producer: Commit write
    FORCE_INLINE HOT_CODE void commit_write() noexcept
    {
        const size_t write_idx = write_idx_.load(std::memory_order_relaxed);
        write_idx_.store(write_idx + 1, std::memory_order_release);
    }

    // Producer: Write single element with bounds check
    FORCE_INLINE HOT_CODE bool write(const T &element) noexcept
    {
        if (!can_write())
            return false;

        T *slot = acquire_write_slot();
        *slot = element;
        commit_write();
        return true;
    }

    // Producer: Write multiple elements
    FORCE_INLINE HOT_CODE size_t write_bulk(const T *elements, size_t count) noexcept
    {
        if (!can_write(count))
            return 0;

        const size_t write_idx = write_idx_.load(std::memory_order_relaxed);
        const size_t mask = Capacity - 1;
        const size_t idx = write_idx & mask;

        if (idx + count <= Capacity)
        {
            // Single contiguous write
            memcpy(&buffer_[idx], elements, count * sizeof(T));
        }
        else
        {
            // Wrap-around write
            const size_t first_part = Capacity - idx;
            memcpy(&buffer_[idx], elements, first_part * sizeof(T));
            memcpy(buffer_, elements + first_part, (count - first_part) * sizeof(T));
        }

        write_idx_.store(write_idx + count, std::memory_order_release);
        return count;
    }

    // Consumer: Check if data is available
    FORCE_INLINE HOT_CODE bool can_read(size_t count = 1) const noexcept
    {
        const size_t read_idx = read_idx_.load(std::memory_order_relaxed);
        const size_t write_idx = write_idx_.load(std::memory_order_acquire);
        return (write_idx - read_idx) >= count;
    }

    // Consumer: Get read pointer (no bounds check)
    FORCE_INLINE HOT_CODE const T *acquire_read_slot() const noexcept
    {
        const size_t read_idx = read_idx_.load(std::memory_order_relaxed);
        return &buffer_[read_idx & (Capacity - 1)];
    }

    // Consumer: Release read
    FORCE_INLINE HOT_CODE void release_read() noexcept
    {
        const size_t read_idx = read_idx_.load(std::memory_order_relaxed);
        read_idx_.store(read_idx + 1, std::memory_order_release);
    }

    // Consumer: Read single element with bounds check
    FORCE_INLINE HOT_CODE bool read(T &element) noexcept
    {
        if (!can_read())
            return false;

        const T *slot = acquire_read_slot();
        element = *slot;
        release_read();
        return true;
    }

    // Consumer: Read multiple elements
    FORCE_INLINE HOT_CODE size_t read_bulk(T *elements, size_t count) noexcept
    {
        if (!can_read(count))
            return 0;

        const size_t read_idx = read_idx_.load(std::memory_order_relaxed);
        const size_t mask = Capacity - 1;
        const size_t idx = read_idx & mask;

        if (idx + count <= Capacity)
        {
            // Single contiguous read
            memcpy(elements, &buffer_[idx], count * sizeof(T));
        }
        else
        {
            // Wrap-around read
            const size_t first_part = Capacity - idx;
            memcpy(elements, &buffer_[idx], first_part * sizeof(T));
            memcpy(elements + first_part, buffer_, (count - first_part) * sizeof(T));
        }

        read_idx_.store(read_idx + count, std::memory_order_release);
        return count;
    }

    // Consumer: Peek at next element without consuming
    FORCE_INLINE HOT_CODE const T *peek() const noexcept
    {
        if (!can_read())
            return nullptr;
        return acquire_read_slot();
    }

    // Get approximate size (for monitoring)
    FORCE_INLINE HOT_CODE size_t size() const noexcept
    {
        const size_t write_idx = write_idx_.load(std::memory_order_acquire);
        const size_t read_idx = read_idx_.load(std::memory_order_acquire);
        return write_idx - read_idx;
    }

    // Get capacity
    FORCE_INLINE HOT_CODE static constexpr size_t capacity() noexcept
    {
        return Capacity;
    }

    // Check if empty
    FORCE_INLINE HOT_CODE bool empty() const noexcept
    {
        return size() == 0;
    }

    // Check if full
    FORCE_INLINE HOT_CODE bool full() const noexcept
    {
        return size() >= Capacity;
    }

    // Clear the buffer (use with caution)
    FORCE_INLINE HOT_CODE void clear() noexcept
    {
        write_idx_.store(0, std::memory_order_relaxed);
        read_idx_.store(0, std::memory_order_relaxed);
    }

    // Get statistics
    struct Stats
    {
        size_t total_written;
        size_t total_read;
        size_t overflows;
        size_t underflows;
        double avg_latency_ns;
    };

    Stats get_stats() const
    {
        // Implementation for monitoring
        return Stats{};
    }
};

// Default ring buffer for messages (64K entries = 4MB for 64-byte messages)
using MessageRingBuffer = SPSCRingBuffer<Message, 65536>;