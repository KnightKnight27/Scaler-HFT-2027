#pragma once
#include <atomic>
#include <cstddef>

namespace mds {

template<typename T, size_t N>
class RingBuffer {
    static_assert((N & (N - 1)) == 0);

public:
    bool push(const T& v) {
        size_t w = write_.load(std::memory_order_relaxed);
        size_t n = (w + 1) & (N - 1);

        if (n == read_.load(std::memory_order_acquire))
            return false;

        buffer_[w] = v;
        write_.store(n, std::memory_order_release);
        return true;
    }

    bool pop(T& out) {
        size_t r = read_.load(std::memory_order_relaxed);

        if (r == write_.load(std::memory_order_acquire))
            return false;

        out = buffer_[r];
        read_.store((r + 1) & (N - 1), std::memory_order_release);
        return true;
    }

private:
    alignas(64) std::atomic<size_t> write_{0};
    alignas(64) std::atomic<size_t> read_{0};
    alignas(64) T buffer_[N];
};

}
