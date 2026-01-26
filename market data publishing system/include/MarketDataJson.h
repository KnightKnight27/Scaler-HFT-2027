#pragma once
#include <cstdint>
#include <fmt/core.h>
#include <chrono>

static constexpr size_t JSON_BUF_SIZE = 256;

struct MarketDataJson {
    char buf[JSON_BUF_SIZE];
    size_t len;

    void generate(uint64_t seq) {
        auto now_ns = std::chrono::high_resolution_clock::now()
                      .time_since_epoch().count();

        len = fmt::format_to_n(
            buf,
            JSON_BUF_SIZE,
            "{{\"instrument\":\"RELIANCE\",\"bid\":{:.2f},\"ask\":{:.2f},\"timestamp_ns\":{}}}",
            2850.0 + (seq % 10) * 0.01,
            2850.5 + (seq % 10) * 0.01,
            now_ns
        ).size;
    }
};
