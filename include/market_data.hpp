#ifndef MARKET_DATA_HPP
#define MARKET_DATA_HPP

#include <cstdint>
#include <string>

#pragma pack(push, 1)
struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    uint64_t timestamp_ns;
};
#pragma pack(pop)

#endif // MARKET_DATA_HPP
