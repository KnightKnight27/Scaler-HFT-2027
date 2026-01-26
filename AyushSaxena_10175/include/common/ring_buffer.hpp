#pragma once

#include <atomic>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include "message.hpp"

namespace hft {

template<typename T, size_t Size>
class SPSCRingBuffer {
    static_assert((Size & (Size - 1)) == 0, "Size must be a power of two");
    
private:
    alignas(64) std::atomic<size_t> write_idx_{0};
    alignas(64) std::atomic<size_t> read_idx_{0};
    
    T buffer_[Size];
    
    static constexpr size_t mask() { return Size - 1; }
    
public:
    SPSCRingBuffer() = default;
    
    SPSCRingBuffer(const SPSCRingBuffer&) = delete;
    SPSCRingBuffer& operator=(const SPSCRingBuffer&) = delete;
    
    bool try_push(const T& msg) {
        const size_t current_write = write_idx_.load(std::memory_order_relaxed);
        const size_t next_write = (current_write + 1) & mask();
        const size_t current_read = read_idx_.load(std::memory_order_acquire);
        
        if (next_write == current_read) {
            return false;
        }
        
        buffer_[current_write] = msg;
        
        write_idx_.store(next_write, std::memory_order_release);
        return true;
    }
    
    bool try_pop(T& msg) {
        const size_t current_read = read_idx_.load(std::memory_order_relaxed);
        const size_t current_write = write_idx_.load(std::memory_order_acquire);
        
        if (current_read == current_write) {
            return false;
        }
        
        msg = buffer_[current_read];
        
        const size_t next_read = (current_read + 1) & mask();
        read_idx_.store(next_read, std::memory_order_release);
        return true;
    }
    
    bool empty() const {
        return read_idx_.load(std::memory_order_acquire) == 
               write_idx_.load(std::memory_order_acquire);
    }
    
    bool full() const {
        const size_t current_write = write_idx_.load(std::memory_order_relaxed);
        const size_t next_write = (current_write + 1) & mask();
        const size_t current_read = read_idx_.load(std::memory_order_acquire);
        return next_write == current_read;
    }
};

} // namespace hft
