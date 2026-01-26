
#pragma once
#include <atomic>
#include <cstddef>
#include <type_traits>


constexpr size_t kCacheLineSize = 64;
template <typename T, size_t Capacity>
struct alignas(kCacheLineSize) RingBuffer {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

    alignas(kCacheLineSize) std::atomic<size_t> writeIndex{0};
    alignas(kCacheLineSize) std::atomic<size_t> readIndex{0};
    alignas(kCacheLineSize) T dataBuffer[Capacity];

    bool push(const T& item) {
        size_t currentWriteIndex = writeIndex.load();
        size_t nextWriteIndex = (currentWriteIndex + 1) & (Capacity - 1);
        if (nextWriteIndex == readIndex.load(std::memory_order_acquire)) return false;
        dataBuffer[currentWriteIndex] = item;
        writeIndex.store(nextWriteIndex, std::memory_order_release);
        return true;
    }

    bool pop(T& item) {
        size_t currentReadIndex = readIndex.load();
        if (currentReadIndex == writeIndex.load(std::memory_order_acquire)) return false;
        item = dataBuffer[currentReadIndex];
        readIndex.store((currentReadIndex + 1) & (Capacity - 1), std::memory_order_release);
        return true;
    }

    size_t size() const {
        size_t currentWriteIndex = writeIndex.load(std::memory_order_acquire);
        size_t currentReadIndex = readIndex.load(std::memory_order_acquire);
        return (currentWriteIndex + Capacity - currentReadIndex) & (Capacity - 1);
    }

    constexpr size_t capacity() const { return Capacity - 1; }

    bool empty() const { return writeIndex.load(std::memory_order_acquire) == readIndex.load(std::memory_order_acquire); }
    bool full() const { return ((writeIndex.load(std::memory_order_acquire) + 1) & (Capacity - 1)) == readIndex.load(std::memory_order_acquire); }
};
