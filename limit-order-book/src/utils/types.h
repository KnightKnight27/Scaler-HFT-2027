#ifndef TYPES_H
#define TYPES_H

#include <cstdint>
#include <string>
#include <chrono>

struct Order {
    uint64_t order_id;
    bool is_buy; // true for buy orders, false for sell orders
    double price;
    uint64_t quantity;
    std::chrono::nanoseconds timestamp_ns;

    Order(uint64_t id, bool buy, double p, uint64_t qty, std::chrono::nanoseconds ts)
        : order_id(id), is_buy(buy), price(p), quantity(qty), timestamp_ns(ts) {}
};

struct PriceLevel {
    double price;
    uint64_t total_quantity;

    PriceLevel(double p, uint64_t qty)
        : price(p), total_quantity(qty) {}
};

#endif // TYPES_H