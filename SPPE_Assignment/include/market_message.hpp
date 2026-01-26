#pragma once

#include <string>
#include <chrono>
#include <nlohmann/json.hpp>

// Simple market data message with JSON serialization
struct MarketMessage {
    std::string instrument;
    double bid;
    double ask;
    uint64_t timestamp_ns;

    // Default constructor
    MarketMessage() = default;

    // Parameterized constructor
    MarketMessage(std::string inst, double b, double a, uint64_t ts)
        : instrument(std::move(inst)), bid(b), ask(a), timestamp_ns(ts) {}

    // Serialize to JSON string
    std::string to_json() const {
        nlohmann::json j;
        j["instrument"] = instrument;
        j["bid"] = bid;
        j["ask"] = ask;
        j["timestamp_ns"] = timestamp_ns;
        return j.dump();
    }

    // Deserialize from JSON string
    static MarketMessage from_json(const std::string& json_str) {
        auto j = nlohmann::json::parse(json_str);
        MarketMessage msg;
        msg.instrument = j["instrument"].get<std::string>();
        msg.bid = j["bid"].get<double>();
        msg.ask = j["ask"].get<double>();
        msg.timestamp_ns = j["timestamp_ns"].get<uint64_t>();
        return msg;
    }
};

// Helper function to get current time in nanoseconds
inline uint64_t get_timestamp_ns() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

// Helper function to format timestamp for display
inline std::string format_timestamp(uint64_t ns) {
    time_t sec = ns / 1'000'000'000ULL;
    uint32_t nsec = ns % 1'000'000'000ULL;
    struct tm tm_val;
    localtime_r(&sec, &tm_val);

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d.%09u",
        tm_val.tm_hour, tm_val.tm_min, tm_val.tm_sec, nsec);
    return std::string(buffer);
}
