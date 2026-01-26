#pragma once
#include <cstdint>
#include <ctime>
#include <cstdio>

inline uint64_t now_ns() {
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return uint64_t(ts.tv_sec) * 1000000000ull + ts.tv_nsec;
}

inline void format_time(char* out, size_t max, uint64_t ns) {
    time_t sec = ns / 1000000000ull;
    uint64_t nsec = ns % 1000000000ull;

    tm tm{};
    localtime_r(&sec, &tm);

    std::snprintf(out, max, "%02d:%02d:%02d.%09lu",
                  tm.tm_hour, tm.tm_min, tm.tm_sec, nsec);
}
