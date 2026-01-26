#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>

struct Message {
    char instrument[16];
    double bid;
    double ask;
    uint64_t timestamp_ns;
};

static constexpr uint32_t CAPACITY = 100000;

struct RingBuffer {
    alignas(64) std::atomic<uint32_t> head{0};  
    alignas(64) std::atomic<uint32_t> tail{0};  
    Message data[CAPACITY];

    bool push(const Message& m) {
        uint32_t h = head.load();
        uint32_t t = tail.load();
        uint32_t next = (h + 1) % CAPACITY;
        if (next == t) return false;

        data[h] = m; 
        head.store(next);
        return true;
    }

    bool pop(Message& m) {
        uint32_t t = tail.load();
        uint32_t h = head.load();
        if (t == h) return false;

        m = data[t];  
        tail.store((t + 1) % CAPACITY);
        return true;
    }
};
