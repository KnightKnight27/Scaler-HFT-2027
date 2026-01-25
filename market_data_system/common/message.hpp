#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace market_data {

struct alignas(64) Message {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;

    Message() : bid(0.0), ask(0.0), timestamp_ns(0) { instrument[0] = '\0'; }

    Message(const char* inst, double b, double a, int64_t ts) : bid(b), ask(a), timestamp_ns(ts) {
        std::strncpy(instrument, inst, sizeof(instrument) - 1);
        instrument[sizeof(instrument) - 1] = '\0';
    }

    std::string to_json() const {
        char buf[256];
        std::snprintf(buf, sizeof(buf), R"({"instrument":"%s","bid":%.2f,"ask":%.2f,"timestamp_ns":%lld})",
            instrument, bid, ask, static_cast<long long>(timestamp_ns));
        return std::string(buf);
    }
};

static_assert(sizeof(Message) <= 64, "Message should fit in a cache line");

} // namespace market_data
