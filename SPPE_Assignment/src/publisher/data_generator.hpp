#pragma once
#include "flatbuffers/flatbuffers.h"
#include "../common/MarketMessage_generated.h"
#include <string>
#include <vector>
#include <random>
#include "../common/tsc_clock.h"


class DataGenerator {
public:
    DataGenerator() : instruments_{"RELIANCE", "TCS", "INFY", "HDFCBANK", "ICICIBANK"}, rng_(std::random_device{}()), price_dist_(1000.0, 3000.0), spread_dist_(0.01, 0.5), instrument_dist_(0, instruments_.size() - 1) {}

    flatbuffers::Offset<MarketMessage> generate(flatbuffers::FlatBufferBuilder& builder, TscClock& clock) {
        const std::string& instrument = instruments_[instrument_dist_(rng_)];
        double mid = price_dist_(rng_);
        double spread = spread_dist_(rng_);
        double bid = mid - spread / 2.0;
        double ask = mid + spread / 2.0;
        uint64_t ts = clock.now_ns();
        auto instr_fb = builder.CreateString(instrument);
        return CreateMarketMessage(builder, instr_fb, bid, ask, ts);
    }

private:
    std::vector<std::string> instruments_;
    std::mt19937 rng_;
    std::uniform_real_distribution<double> price_dist_;
    std::uniform_real_distribution<double> spread_dist_;
    std::uniform_int_distribution<size_t> instrument_dist_;
};
