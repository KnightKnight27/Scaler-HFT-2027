#pragma once
#include <cstdint>
#include <ctime>
#include <string>

namespace market_data {

inline int64_t get_timestamp_ns() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

inline std::string format_timestamp(int64_t ts_ns) {
    auto sec = ts_ns / 1'000'000'000LL;
    auto ns = ts_ns % 1'000'000'000LL;
    std::time_t t = static_cast<std::time_t>(sec);
    std::tm tm; localtime_r(&t, &tm);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "[%02d:%02d:%02d.%09lld]", tm.tm_hour, tm.tm_min, tm.tm_sec, (long long)ns);
    return buf;
}

} // namespace market_data
