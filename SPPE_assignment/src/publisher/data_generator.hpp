#pragma once
#include <string>
#include <vector>
#include <random>
#include <unordered_map>
#include "../common/tsc_clock.h"
#include <nlohmann/json.hpp>

struct MarketMessage {
    std::string instrumentSymbol;
    double bidPrice;
    double askPrice;
    uint64_t timestampNanoseconds;

    nlohmann::json toJson() const {
        return {
            {"instrument", instrumentSymbol},
            {"bid", bidPrice},
            {"ask", askPrice},
            {"timestamp_ns", timestampNanoseconds}
        };
    }

    static MarketMessage fromJson(const nlohmann::json& jsonData) {
        return {
            jsonData["instrument"].get<std::string>(),
            jsonData["bid"].get<double>(),
            jsonData["ask"].get<double>(),
            jsonData["timestamp_ns"].get<uint64_t>()
        };
    }
};

// Realistic price simulation using Geometric Brownian Motion
class DataGenerator {
public:
    DataGenerator()
        : randomGenerator_(std::random_device{}())
        , normalDistribution_(0.0, 1.0)
        , instrumentDistribution_(0, 4)
    {
        // Initialize instruments with realistic starting prices
        instrumentList_ = {"RELIANCE", "TCS", "INFY", "HDFCBANK", "ICICIBANK"};

        // Starting prices (realistic Indian stock prices)
        currentPrices_["RELIANCE"]  = 2450.0;
        currentPrices_["TCS"]       = 3800.0;
        currentPrices_["INFY"]      = 1620.0;
        currentPrices_["HDFCBANK"]  = 1680.0;
        currentPrices_["ICICIBANK"] = 1050.0;

        // Volatility (annualized, typical range 15-40%)
        annualVolatility_["RELIANCE"]  = 0.25;
        annualVolatility_["TCS"]       = 0.22;
        annualVolatility_["INFY"]      = 0.28;
        annualVolatility_["HDFCBANK"]  = 0.30;
        annualVolatility_["ICICIBANK"] = 0.32;

        // Spread as percentage of price (typical 0.01% - 0.05%)
        spreadPercentage_["RELIANCE"]  = 0.0002;
        spreadPercentage_["TCS"]       = 0.0001;
        spreadPercentage_["INFY"]      = 0.0003;
        spreadPercentage_["HDFCBANK"]  = 0.0002;
        spreadPercentage_["ICICIBANK"] = 0.0004;
    }

    MarketMessage generate(TscClock& tscClock) {
        // Pick a random instrument
        const std::string& selectedInstrument = instrumentList_[instrumentDistribution_(randomGenerator_)];

        // Get current price
        double& currentPrice = currentPrices_[selectedInstrument];
        double volatility = annualVolatility_[selectedInstrument];
        double spreadPercent = spreadPercentage_[selectedInstrument];

        // Geometric Brownian Motion step
        // deltaTime = 1 microsecond expressed as fraction of year
        // (252 trading days * 6.5 hours * 3600 seconds * 1e6 microseconds)
        constexpr double deltaTime = 1.0 / (252.0 * 6.5 * 3600.0 * 1e6);

        // dS = S * (mu*deltaTime + sigma*sqrt(deltaTime)*Z)
        // mu (drift) = 0 for simplicity (no directional bias)
        double brownianIncrement = normalDistribution_(randomGenerator_) * std::sqrt(deltaTime);
        double priceChange = currentPrice * volatility * brownianIncrement;

        // Update price (with bounds to prevent going negative)
        currentPrice = std::max(currentPrice + priceChange, currentPrice * 0.5);  // Floor at 50% of current
        currentPrice = std::min(currentPrice, currentPrice * 2.0);                  // Cap at 200% of current

        // Calculate bid/ask with realistic spread
        double absoluteSpread = currentPrice * spreadPercent;
        double bidPrice = currentPrice - absoluteSpread / 2.0;
        double askPrice = currentPrice + absoluteSpread / 2.0;

        return {
            selectedInstrument,
            std::round(bidPrice * 100) / 100,  // Round to 2 decimal places
            std::round(askPrice * 100) / 100,
            tscClock.nowNanoseconds()
        };
    }

private:
    std::vector<std::string> instrumentList_;
    std::unordered_map<std::string, double> currentPrices_;      // Current prices
    std::unordered_map<std::string, double> annualVolatility_;   // Annual volatility
    std::unordered_map<std::string, double> spreadPercentage_;   // Spread as % of price

    std::mt19937 randomGenerator_;
    std::normal_distribution<double> normalDistribution_;
    std::uniform_int_distribution<size_t> instrumentDistribution_;
};
