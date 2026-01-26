#pragma once

#include <cstdint>
#include <string>
#include <chrono>
#include <nlohmann/json.hpp>

namespace mds {

struct MarketData {
    char instrument[32];
    double bid;
    double ask;
    int64_t timestamp_ns;

    // Set instrument name safely
    void set_instrument(const std::string& name) {
        std::strncpy(instrument, name.c_str(), sizeof(instrument) - 1);
        instrument[sizeof(instrument) - 1] = '\0';
    }

    // Get current timestamp in nanoseconds
    static int64_t now_ns() {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            now.time_since_epoch()
        ).count();
    }

    // JSON serialization
    nlohmann::json to_json() const {
        return nlohmann::json{
            {"instrument", std::string(instrument)},
            {"bid", bid},
            {"ask", ask},
            {"timestamp_ns", timestamp_ns}
        };
    }

    // JSON deserialization
    static MarketData from_json(const nlohmann::json& j) {
        MarketData md{};
        md.set_instrument(j.at("instrument").get<std::string>());
        md.bid = j.at("bid").get<double>();
        md.ask = j.at("ask").get<double>();
        md.timestamp_ns = j.at("timestamp_ns").get<int64_t>();
        return md;
    }
};

} // namespace mds
