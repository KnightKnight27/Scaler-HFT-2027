#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <fmt/format.h>
#include "hft_clock.h"

/// Fixed-size market data structure optimized for cache efficiency
struct alignas(32) MarketData {
    char instrument[16];      // Fixed-size instrument name (e.g., "RELIANCE")
    double bid;               // Bid price
    double ask;               // Ask price
    uint64_t timestamp_ns;    // Nanosecond timestamp

    /// Default constructor
    MarketData() : bid(0.0), ask(0.0), timestamp_ns(0) {
        instrument[0] = '\0';
    }

    /// Constructor with values
    MarketData(const char* inst, double b, double a, uint64_t ts = 0)
        : bid(b), ask(a), timestamp_ns(ts == 0 ? HFTClock::get_timestamp_ns() : ts) {
        strncpy(instrument, inst, 15);
        instrument[15] = '\0';
    }

    /// Convert to JSON string
    /// Using fmt::format for performance (no stringstream overhead)
    std::string to_json() const {
        return fmt::format(
            R"({{"instrument": "{}", "bid": {:.2f}, "ask": {:.2f}, "timestamp_ns": {}}})",
            instrument, bid, ask, timestamp_ns
        );
    }

    /// Parse from JSON string
    /// Simple manual parsing for performance (avoiding nlohmann::json overhead)
    static MarketData from_json(const std::string& json) {
        MarketData data;

        // Find instrument
        size_t inst_start = json.find("\"instrument\": \"");
        if (inst_start != std::string::npos) {
            inst_start += 15;  // Skip "instrument": "
            size_t inst_end = json.find("\"", inst_start);
            if (inst_end != std::string::npos) {
                size_t len = std::min(inst_end - inst_start, size_t(15));
                strncpy(data.instrument, json.c_str() + inst_start, len);
                data.instrument[len] = '\0';
            }
        }

        // Find bid
        size_t bid_start = json.find("\"bid\": ");
        if (bid_start != std::string::npos) {
            bid_start += 7;  // Skip "bid":
            data.bid = std::stod(json.substr(bid_start));
        }

        // Find ask
        size_t ask_start = json.find("\"ask\": ");
        if (ask_start != std::string::npos) {
            ask_start += 7;  // Skip "ask":
            data.ask = std::stod(json.substr(ask_start));
        }

        // Find timestamp_ns
        size_t ts_start = json.find("\"timestamp_ns\": ");
        if (ts_start != std::string::npos) {
            ts_start += 16;  // Skip "timestamp_ns":
            data.timestamp_ns = std::stoull(json.substr(ts_start));
        }

        return data;
    }
};
