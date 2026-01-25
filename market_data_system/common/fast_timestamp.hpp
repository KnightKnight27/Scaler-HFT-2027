#pragma once

#include <cstdint>
#include <ctime>
#include <string>

// Compiler hints for branch prediction
#define LIKELY(x)   __builtin_expect(!!(x), 1)
#define UNLIKELY(x) __builtin_expect(!!(x), 0)

namespace market_data {

// High-performance timestamp using clock_gettime with CLOCK_MONOTONIC_RAW
// This avoids NTP adjustments and is more stable for latency measurements
inline int64_t get_fast_timestamp_ns() {
    struct timespec ts;
#ifdef __APPLE__
    // macOS: CLOCK_MONOTONIC_RAW not available, use CLOCK_MONOTONIC
    clock_gettime(CLOCK_MONOTONIC, &ts);
#else
    // Linux: Use CLOCK_MONOTONIC_RAW to avoid NTP adjustments
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
#endif
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

// Wall-clock timestamp for logging (uses CLOCK_REALTIME)
inline int64_t get_realtime_timestamp_ns() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

// TSC (Time Stamp Counter) reading for x86
// Ultra-low overhead but not portable
#if defined(__x86_64__) || defined(_M_X64)
inline uint64_t rdtsc() {
    uint32_t lo, hi;
    __asm__ __volatile__(
        "rdtsc"
        : "=a"(lo), "=d"(hi)
    );
    return (static_cast<uint64_t>(hi) << 32) | lo;
}

// RDTSCP - serializing version, more accurate but slightly slower
inline uint64_t rdtscp() {
    uint32_t lo, hi, aux;
    __asm__ __volatile__(
        "rdtscp"
        : "=a"(lo), "=d"(hi), "=c"(aux)
    );
    return (static_cast<uint64_t>(hi) << 32) | lo;
}
#elif defined(__aarch64__)
// ARM64: Use CNTVCT_EL0 (virtual counter)
inline uint64_t rdtsc() {
    uint64_t val;
    __asm__ __volatile__("mrs %0, cntvct_el0" : "=r"(val));
    return val;
}
inline uint64_t rdtscp() {
    return rdtsc();  // ARM doesn't have serializing version
}
#else
// Fallback for other architectures
inline uint64_t rdtsc() {
    return static_cast<uint64_t>(get_fast_timestamp_ns());
}
inline uint64_t rdtscp() {
    return rdtsc();
}
#endif

// Format timestamp for logging: [HH:MM:SS.nnnnnnnnn]
inline std::string format_timestamp_fast(int64_t timestamp_ns) {
    auto seconds = timestamp_ns / 1'000'000'000LL;
    auto nanos = timestamp_ns % 1'000'000'000LL;

    std::time_t time_sec = static_cast<std::time_t>(seconds);
    std::tm tm_info;
    localtime_r(&time_sec, &tm_info);

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "[%02d:%02d:%02d.%09lld]",
                  tm_info.tm_hour,
                  tm_info.tm_min,
                  tm_info.tm_sec,
                  static_cast<long long>(nanos));

    return std::string(buffer);
}

// Memory fence operations for explicit ordering
inline void memory_fence_acquire() {
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
}

inline void memory_fence_release() {
    __atomic_thread_fence(__ATOMIC_RELEASE);
}

inline void memory_fence_full() {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

// Prefetch hints for cache optimization
inline void prefetch_read(const void* ptr) {
    __builtin_prefetch(ptr, 0, 3);  // Read, high temporal locality
}

inline void prefetch_write(void* ptr) {
    __builtin_prefetch(ptr, 1, 3);  // Write, high temporal locality
}

// Pause instruction for spin-wait loops (reduces power, helps hyper-threading)
inline void cpu_pause() {
#if defined(__x86_64__) || defined(_M_X64)
    __asm__ __volatile__("pause");
#elif defined(__aarch64__)
    __asm__ __volatile__("yield");
#endif
}

} // namespace market_data
