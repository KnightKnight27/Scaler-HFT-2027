#pragma once
#include <chrono>
#include <ctime>
#include <fmt/core.h>

namespace mds {

inline int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

inline std::string format_time(int64_t ns) {
    auto sec = ns / 1'000'000'000;
    auto nano = ns % 1'000'000'000;

    std::tm tm{};
    localtime_r(&sec, &tm);

    return fmt::format(
        "{:02}:{:02}:{:02}.{:09}",
        tm.tm_hour, tm.tm_min, tm.tm_sec, nano
    );
}

}
