#include "common/message.hpp"
#include <fmt/format.h>
#include <algorithm>

namespace hft {

std::string MarketDataMessage::to_json() const {
    return fmt::format(
        R"({{"instrument": "{}", "bid": {:.2f}, "ask": {:.2f}, "timestamp_ns": {}}})",
        instrument, bid, ask, timestamp_ns
    );
}

} // namespace hft
