#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>

static constexpr size_t SLOT_SIZE = 256;
static constexpr size_t RING_CAP  = 1024;

struct alignas(64) SpscRing {
    alignas(64) std::atomic<uint32_t> write_idx{0};
    alignas(64) std::atomic<uint32_t> read_idx{0};
    alignas(64) char slots[RING_CAP][SLOT_SIZE];

    bool push(const char* data, size_t len) {
        uint32_t w = write_idx.load(std::memory_order_relaxed);
        uint32_t r = read_idx.load(std::memory_order_acquire);

        uint32_t next = (w + 1) % RING_CAP;
        if (next == r) return false; // full

        std::memcpy(slots[w], data, len);
        write_idx.store(next, std::memory_order_release);
        return true;
    }

    bool pop(char* out, size_t& len) {
        uint32_t r = read_idx.load(std::memory_order_relaxed);
        uint32_t w = write_idx.load(std::memory_order_acquire);

        if (r == w) return false; // empty

        std::memcpy(out, slots[r], SLOT_SIZE);
        len = std::strlen(out);
        read_idx.store((r + 1) % RING_CAP, std::memory_order_release);
        return true;
    }
};
