#pragma once

#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>

namespace market_data {

// Get current timestamp in nanoseconds since epoch
inline int64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

// Format timestamp for logging: [HH:MM:SS.nnnnnnnnn]
inline std::string format_timestamp(int64_t timestamp_ns) {
    // Convert nanoseconds to seconds and remaining nanoseconds
    auto seconds = timestamp_ns / 1'000'000'000LL;
    auto nanos = timestamp_ns % 1'000'000'000LL;

    // Convert to time_t for formatting
    std::time_t time_sec = static_cast<std::time_t>(seconds);
    std::tm* tm_info = std::localtime(&time_sec);

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "[%02d:%02d:%02d.%09lld]",
                  tm_info->tm_hour,
                  tm_info->tm_min,
                  tm_info->tm_sec,
                  static_cast<long long>(nanos));

    return std::string(buffer);
}

// Get formatted current timestamp for logging
inline std::string get_formatted_timestamp() {
    return format_timestamp(get_timestamp_ns());
}

} // namespace market_data
