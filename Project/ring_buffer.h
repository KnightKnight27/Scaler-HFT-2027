#pragma once
#include <atomic>
#include <cstddef>
#include "message.h"
const size_t BUFFER_SIZE = 1024;
struct RingBuffer {
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};
    Message buffer[BUFFER_SIZE];
    bool push(const Message& msg) {
        size_t write = write_idx.load(std::memory_order_relaxed);
        size_t read = read_idx.load(std::memory_order_acquire);
        size_t next = (write + 1) % BUFFER_SIZE;
        if (next == read) return false; // full
        buffer[write] = msg;
        write_idx.store(next, std::memory_order_release);
        return true;
    }

    bool pop(Message& msg) {
        size_t read = read_idx.load(std::memory_order_relaxed);
        size_t write = write_idx.load(std::memory_order_acquire);
        if (read == write) return false; // empty
        msg = buffer[read];
        size_t next = (read + 1) % BUFFER_SIZE;
        read_idx.store(next, std::memory_order_release);
        return true;
    }
};