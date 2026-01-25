#pragma once
#include <cstdint>
#include <cstddef>

struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

constexpr size_t RING_SIZE = 1024;
constexpr const char* SHM_NAME = "/hft_mkt";
constexpr uint16_t TCP_PORT = 9000;
