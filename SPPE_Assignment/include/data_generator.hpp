#pragma once

#include "market_message.hpp"
#include <random>
#include <string>
#include <vector>

// Generates random market data for testing purposes
class DataGenerator {
public:
    DataGenerator()
        : rng_(std::random_device{}())
        , price_distribution_(1000.0, 3000.0)
        , spread_distribution_(0.01, 0.5)
        , instrument_distribution_(0, instruments_.size() - 1)
    {}

    // Generate a random market message
    MarketMessage generate() {
        const std::string& instrument = instruments_[instrument_distribution_(rng_)];

        double mid_price = price_distribution_(rng_);
        double spread = spread_distribution_(rng_);
        double bid = mid_price - spread / 2.0;
        double ask = mid_price + spread / 2.0;
        uint64_t timestamp = get_timestamp_ns();

        return MarketMessage(instrument, bid, ask, timestamp);
    }

private:
    std::vector<std::string> instruments_ = {
        "RELIANCE", "TCS", "INFY", "HDFCBANK", "ICICIBANK"
    };

    std::mt19937 rng_;
    std::uniform_real_distribution<double> price_distribution_;
    std::uniform_real_distribution<double> spread_distribution_;
    std::uniform_int_distribution<size_t> instrument_distribution_;
};
