#pragma once
#include <chrono>
#include <fmt/core.h>
#include <fmt/chrono.h>

inline int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

inline std::string get_time_str() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    return fmt::format("{:%H:%M:%S}", fmt::localtime(time));
}