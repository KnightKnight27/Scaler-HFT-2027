#pragma once

#include <cstdint>
#include <cstring>

namespace mds {

constexpr size_t INSTRUMENT_SIZE = 32;

struct MarketData {
    char instrument[INSTRUMENT_SIZE];
    double bid;
    double ask;
    int64_t timestamp_ns;

    void set_instrument(const char* name) {
        std::strncpy(instrument, name, INSTRUMENT_SIZE - 1);
        instrument[INSTRUMENT_SIZE - 1] = '\0';
    }
};

}
