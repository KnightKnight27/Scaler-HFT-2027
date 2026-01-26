#pragma once
// RDTSC-based low-latency clock with NTP calibration
#include <atomic>
#include <cstdint>
#include <thread>

namespace market_system {

// Fast timestamp using CPU cycle counter (~20 cycles vs ~200 for syscall)
class CycleClock {
public:
    CycleClock() = default;
    ~CycleClock();

    // Read CPU timestamp counter
    static inline uint64_t rdtsc() {
#if defined(__x86_64__)
        unsigned int lo, hi;
        __asm__ __volatile__("rdtscp" : "=a"(lo), "=d"(hi) : : "%rcx");
        return (static_cast<uint64_t>(hi) << 32) | lo;
#else
        return 0;
#endif
    }

    // Convert cycles to nanoseconds
    inline uint64_t cycles_to_ns(uint64_t cycles) const {
        return static_cast<uint64_t>(cycles * ns_per_cycle_.load(std::memory_order_relaxed));
    }

    // Get wall-clock time in nanoseconds (cross-process safe)
    inline uint64_t now_ns() const {
        uint64_t tsc = rdtsc();
        uint64_t tsc_base = tsc_epoch_.load(std::memory_order_relaxed);
        uint64_t time_base = time_epoch_.load(std::memory_order_relaxed);
        double ns_per = ns_per_cycle_.load(std::memory_order_relaxed);
        return time_base + static_cast<uint64_t>((tsc - tsc_base) * ns_per);
    }

    void start();  // Start calibration thread
    void stop();   // Stop calibration thread
    double get_ns_per_cycle() const { return ns_per_cycle_.load(std::memory_order_relaxed); }

private:
    std::atomic<double> ns_per_cycle_{0.0};
    std::atomic<uint64_t> tsc_epoch_{0};
    std::atomic<uint64_t> time_epoch_{0};
    std::atomic<bool> running_{false};
    std::thread calibration_thread_;

    void calibrate();
    void calibration_loop();
};

CycleClock& global_cycle_clock();

}
