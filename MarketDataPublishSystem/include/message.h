#pragma once
#include <cstdint>

struct MarketMessage {
    char instrument[16]; 
    double bid;
    double ask;
    int64_t timestamp_ns;
};