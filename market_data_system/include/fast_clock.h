// Timestamp utilities
#pragma once
#include <cstdint>
#include <ctime>

// Get current time in nanoseconds using CLOCK_MONOTONIC
// This works correctly across processes for latency measurement
inline int64_t get_timestamp_ns() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

// FastClock wrapper for compatibility
struct FastClock {
    void calibrate() {
        // No calibration needed for clock_gettime
    }

    inline int64_t now_ns() const {
        return get_timestamp_ns();
    }
};
