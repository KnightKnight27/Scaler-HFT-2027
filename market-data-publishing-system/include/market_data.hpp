#pragma once
#include <cstdint>
#include <cstring>
#include <string_view>

namespace mds {

struct alignas(64) MarketData {
    char instrument[16];
    double bid;
    double ask;
    uint64_t timestamp_ns;

    MarketData() = default;

    MarketData(const char* sym, double b, double a, uint64_t ts)
        : bid(b), ask(a), timestamp_ns(ts) {
        std::strncpy(instrument, sym, 15);
        instrument[15] = '\0';
    }

    std::string_view symbol() const {
        return instrument;
    }
};

static_assert(std::is_trivially_copyable_v<MarketData>);

}
