#pragma once

#include <cstdint>
#include <ctime>

#ifdef __x86_64__
#include <x86intrin.h>
#endif

/// High-frequency trading optimized clock utilities
class HFTClock {
public:
    /// Get current timestamp in nanoseconds using CLOCK_MONOTONIC_RAW
    /// This is vDSO-optimized on modern Linux kernels (no syscall overhead)
    static inline uint64_t get_timestamp_ns() {
        struct timespec ts;
        #ifdef __linux__
        clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
        #else
        clock_gettime(CLOCK_MONOTONIC, &ts);
        #endif
        return static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000ULL +
               static_cast<uint64_t>(ts.tv_nsec);
    }

    /// Get CPU timestamp counter using RDTSC
    /// Ultra-fast (~10ns) but requires calibration
    /// Best for latency measurements in hot paths
    static inline uint64_t get_rdtsc() {
        #ifdef __x86_64__
        unsigned int aux;
        return __rdtscp(&aux);  // Serializing RDTSC
        #else
        return get_timestamp_ns();  // Fallback for non-x86
        #endif
    }

    /// Calibrate RDTSC to nanoseconds conversion
    /// Call once at startup
    static double calibrate_rdtsc() {
        #ifdef __x86_64__
        uint64_t start_tsc = __rdtsc();
        uint64_t start_ns = get_timestamp_ns();

        // Busy wait for ~100ms
        while (get_timestamp_ns() - start_ns < 100'000'000) {
            // Spin
        }

        uint64_t end_tsc = __rdtsc();
        uint64_t end_ns = get_timestamp_ns();

        double tsc_per_ns = static_cast<double>(end_tsc - start_tsc) /
                           static_cast<double>(end_ns - start_ns);
        return tsc_per_ns;
        #else
        return 1.0;  // No conversion needed on non-x86
        #endif
    }

    /// Convert RDTSC cycles to nanoseconds
    static inline uint64_t rdtsc_to_ns(uint64_t tsc, double tsc_per_ns) {
        return static_cast<uint64_t>(tsc / tsc_per_ns);
    }
};
