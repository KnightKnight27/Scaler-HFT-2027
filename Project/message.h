#pragma once
#include <cstdint>
#include <string>
#include <fmt/core.h>
// Using struct for SHM, and string for TCP
struct Message {
    char instrument[16];
    double bid;
    double ask;
    uint64_t timestamp_ns;
};

// To JSON
inline std::string to_json(const Message& msg) {
    return fmt::format(R"({{"instrument":"{}","bid":{},"ask":{},"timestamp_ns":{}}})",
                       std::string(msg.instrument), msg.bid, msg.ask, msg.timestamp_ns);
}