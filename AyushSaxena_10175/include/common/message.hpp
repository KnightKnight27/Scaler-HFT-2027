#pragma once

#include <cstdint>
#include <string>
#include <algorithm>
#include <fmt/format.h>

namespace hft {

struct MarketDataMessage {
    static constexpr size_t INSTRUMENT_NAME_SIZE = 32;
    
    char instrument[INSTRUMENT_NAME_SIZE];
    double bid;
    double ask;
    int64_t timestamp_ns;
    
    MarketDataMessage() = default;
    
    MarketDataMessage(const std::string& inst, double b, double a, int64_t ts)
        : bid(b), ask(a), timestamp_ns(ts) {
        std::fill_n(instrument, INSTRUMENT_NAME_SIZE, '\0');
        inst.copy(instrument, std::min(inst.size(), INSTRUMENT_NAME_SIZE - 1));
    }
    
    std::string to_json() const;
};

} // namespace hft
