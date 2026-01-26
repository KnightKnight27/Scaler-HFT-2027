#pragma once

#include <string>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <fmt/format.h>

struct MarketMessage {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

inline std::string to_json(const MarketMessage& msg) {
    nlohmann::json j;
    j["instrument"] = msg.instrument;
    j["bid"] = msg.bid;
    j["ask"] = msg.ask;
    j["timestamp_ns"] = msg.timestamp_ns;
    return j.dump();
}

inline std::string to_string(const MarketMessage& msg) {
    return fmt::format("Instrument: {}, Bid: {:.2f}, Ask: {:.2f}, TS: {}", 
                       msg.instrument, msg.bid, msg.ask, msg.timestamp_ns);
}
