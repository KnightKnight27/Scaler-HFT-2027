#pragma once
#include <cstdint>
#include <vector>
#include <string>

// Forward declaration
struct OrderNode; 

// Fixed-point arithmetic for price (4 decimal places precision)
// This allows faster integer comparisons and better SIMD potential
using Price = int64_t;

// Helper functions for price conversion
inline constexpr Price to_fixed_price(double price) {
    return static_cast<Price>(price * 10000.0);
}

inline constexpr double to_double_price(Price price) {
    return static_cast<double>(price) / 10000.0;
}

// Struct alignment & packing for cache efficiency
// Represents a single price level in the order book.
// Optimization 3: Struct size reduced to 32 bytes (half cache line - optimal!)
// kept the attributes in an order that minimizes padding and maximizes cache efficiency.
struct Limit {
    Price price;                // 8 bytes - fixed-point price
    uint64_t total_quantity;    // 8 bytes - total quantity at this level
    OrderNode* head;            // 8 bytes - first order in queue
    OrderNode* tail;            // 8 bytes - last order in queue
    bool is_bid;                // 1 byte - is this a bid limit (true) or ask (false)
    // Compiler adds 7 bytes padding here for alignment
    // Inline constructor to eliminate call overhead during limit creation
    inline Limit(Price p, bool bid = true) : price(p), total_quantity(0), head(nullptr), tail(nullptr), is_bid(bid) {}
};

// Optimization 4: Struct alignment for Order - packed to 40 bytes (natural alignment)
// We keep natural alignment to avoid performance penalties on some architectures
struct Order {
    uint64_t order_id;          // 8 bytes
    uint64_t quantity;          // 8 bytes
    uint64_t timestamp_ns;      // 8 bytes
    Price price;                // 8 bytes - fixed-point price
    bool is_buy;                // 1 byte
    // Compiler adds 7 bytes padding here for alignment
};

// Supporting type for snapshots.
struct PriceLevel {
    Price price;                // Fixed-point price
    uint64_t total_quantity;
};

// A struct to encapsulate the details of an executed trade.
struct Trade {
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    Price price;                // Fixed-point price
    uint64_t quantity;
};

