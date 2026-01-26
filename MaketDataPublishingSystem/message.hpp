#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>

struct Message {
    char instrument[16];
    double bid;
    double ask;
    uint64_t timestamp_ns;
};

inline Message make_message(const char* instr, double bid, double ask, uint64_t ts) {
    Message m{};
    std::snprintf(m.instrument, sizeof(m.instrument), "%s", instr);
    m.bid = bid;
    m.ask = ask;
    m.timestamp_ns = ts;
    return m;
}

inline int message_to_json(const Message& m, char* out, size_t maxlen) {
    return std::snprintf(
        out, maxlen,
        R"({"Instrument":"%s","BID":%.2f,"ASK":%.2f,"timestamp_ns":%lu})",
        m.instrument, m.bid, m.ask, m.timestamp_ns
    );
}
