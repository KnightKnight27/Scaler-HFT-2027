#pragma once

#include <cstdint>
#include <string>
#include <chrono>
#include <cctype>
#include <fmt/format.h>

struct Message {
    char instrument[16];      // Fixed-size string for instrument name
    double bid;
    double ask;
    int64_t timestamp_ns;     // Nanosecond timestamp
    
    Message() = default;
    
    Message(const std::string& inst, double b, double a, int64_t ts)
        : bid(b), ask(a), timestamp_ns(ts) {
        std::strncpy(instrument, inst.c_str(), sizeof(instrument) - 1);
        instrument[sizeof(instrument) - 1] = '\0';
    }
    
    // Convert to JSON string using fmt
    std::string to_json() const {
        return fmt::format(
            R"({{"instrument":"{}","bid":{},"ask":{},"timestamp_ns":{}}})",
            instrument, bid, ask, timestamp_ns
        );
    }
    
    // Parse from JSON (simple parser for known format)
    static Message from_json(const std::string& json_str) {
        Message msg;
        // Simple JSON parsing - find key-value pairs
        size_t pos;
        
        // Find instrument
        pos = json_str.find("\"instrument\":\"");
        if (pos != std::string::npos) {
            pos += 14; // length of "\"instrument\":\""
            size_t end = json_str.find("\"", pos);
            if (end != std::string::npos) {
                std::string inst = json_str.substr(pos, end - pos);
                std::strncpy(msg.instrument, inst.c_str(), sizeof(msg.instrument) - 1);
                msg.instrument[sizeof(msg.instrument) - 1] = '\0';
            }
        }
        
        // Find bid
        pos = json_str.find("\"bid\":");
        if (pos != std::string::npos) {
            pos += 6; // length of "\"bid\":"
            // Skip whitespace
            while (pos < json_str.length() && std::isspace(json_str[pos])) pos++;
            size_t end = json_str.find_first_of(",}", pos);
            if (end != std::string::npos) {
                msg.bid = std::stod(json_str.substr(pos, end - pos));
            }
        }
        
        // Find ask
        pos = json_str.find("\"ask\":");
        if (pos != std::string::npos) {
            pos += 6; // length of "\"ask\":"
            // Skip whitespace
            while (pos < json_str.length() && std::isspace(json_str[pos])) pos++;
            size_t end = json_str.find_first_of(",}", pos);
            if (end != std::string::npos) {
                msg.ask = std::stod(json_str.substr(pos, end - pos));
            }
        }
        
        // Find timestamp_ns
        pos = json_str.find("\"timestamp_ns\":");
        if (pos != std::string::npos) {
            pos += 15; // length of "\"timestamp_ns\":"
            // Skip whitespace
            while (pos < json_str.length() && std::isspace(json_str[pos])) pos++;
            size_t end = json_str.find_first_of(",}", pos);
            if (end != std::string::npos) {
                msg.timestamp_ns = std::stoll(json_str.substr(pos, end - pos));
            }
        }
        
        return msg;
    }
};

// Optimized clock helper for nanosecond timestamps
inline int64_t get_timestamp_ns() {
    auto now = std::chrono::steady_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

// Format timestamp for logging: [HH:MM:SS.ns]
inline std::string format_timestamp(int64_t timestamp_ns) {
    // Convert nanoseconds to seconds and nanoseconds
    int64_t seconds = timestamp_ns / 1'000'000'000;
    int64_t nanos = timestamp_ns % 1'000'000'000;
    
    int64_t hours = seconds / 3600;
    int64_t minutes = (seconds % 3600) / 60;
    int64_t secs = seconds % 60;
    
    return fmt::format("[{:02d}:{:02d}:{:02d}.{:09d}]", hours, minutes, secs, nanos);
}
