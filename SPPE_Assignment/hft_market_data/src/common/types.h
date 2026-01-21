// Market data message types placeholder
#pragma once

#include <string>
#include <cstdint>

namespace hft {
struct MarketMessage {
    std::string instrument;
    double bid;
    double ask;
    uint64_t timestamp_ns;
};
}
