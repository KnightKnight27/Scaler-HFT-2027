#pragma once

#include <cstdint>
#include <cstring>
#include <chrono>

namespace mds {

// Configuration constants
constexpr const char* SHM_NAME = "/mds_ringbuffer";
constexpr const char* TCP_HOST = "127.0.0.1";
constexpr uint16_t TCP_PORT = 9876;
constexpr size_t BUFFER_SIZE = 4096;  // Power of 2 for efficient modulo
constexpr size_t MAX_INSTRUMENT_LEN = 32;
constexpr size_t MAX_JSON_SIZE = 256;

// Cache line size for padding (typically 64 bytes on modern CPUs)
constexpr size_t CACHE_LINE_SIZE = 64;

// Market data message structure - POD type for shared memory
struct alignas(CACHE_LINE_SIZE) MarketData {
    char instrument[MAX_INSTRUMENT_LEN];
    double bid;
    double ask;
    int64_t timestamp_ns;
    uint64_t sequence_num;  // For detecting missed messages

    // Padding to ensure the struct is cache-line aligned
    char padding[CACHE_LINE_SIZE - (MAX_INSTRUMENT_LEN + sizeof(double)*2 + sizeof(int64_t) + sizeof(uint64_t)) % CACHE_LINE_SIZE];

    void set_instrument(const char* name) {
        std::strncpy(instrument, name, MAX_INSTRUMENT_LEN - 1);
        instrument[MAX_INSTRUMENT_LEN - 1] = '\0';
    }
};

// High-resolution timestamp utilities
class Clock {
public:
    // Get current time in nanoseconds since epoch
    // Uses CLOCK_REALTIME for wall-clock time
    static inline int64_t now_ns() {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            now.time_since_epoch()).count();
    }

    // Get monotonic time (better for latency measurements)
    static inline int64_t monotonic_ns() {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            now.time_since_epoch()).count();
    }

    // Format nanosecond timestamp to HH:MM:SS.nnnnnnnnn
    static std::string format_timestamp(int64_t ns) {
        auto seconds = ns / 1'000'000'000;
        auto nanos = ns % 1'000'000'000;

        // Convert to time_t for localtime
        std::time_t time_sec = static_cast<std::time_t>(seconds);
        std::tm* tm = std::localtime(&time_sec);

        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d.%09lld",
                     tm->tm_hour, tm->tm_min, tm->tm_sec, static_cast<long long>(nanos));
        return std::string(buffer);
    }
};

// CPU affinity utilities (Linux-specific, no-op on macOS)
class CpuAffinity {
public:
    static bool set_affinity(int cpu_id) {
#ifdef PLATFORM_LINUX
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(cpu_id, &cpuset);
        return pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) == 0;
#else
        (void)cpu_id;
        return false;  // Not supported on macOS
#endif
    }

    static bool set_thread_priority_high() {
#ifdef PLATFORM_LINUX
        struct sched_param param;
        param.sched_priority = sched_get_priority_max(SCHED_FIFO);
        return pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) == 0;
#else
        return false;
#endif
    }
};

} // namespace mds
