#pragma once
#include <cstdint>
#include <list>

struct Order {
    uint64_t order_id;
    bool is_buy;
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;

    Order(uint64_t id, bool buy, double p, uint64_t qty, uint64_t ts)
        : order_id(id), is_buy(buy), price(p), quantity(qty), timestamp_ns(ts) {}
};

struct PriceLevel {
    double price;
    uint64_t total_quantity;

    PriceLevel(double p = 0.0, uint64_t qty = 0)
        : price(p), total_quantity(qty) {}
};

struct OrderNode {
    Order order;
    std::list<OrderNode*>::iterator level_it;

    OrderNode(const Order& o) : order(o) {}
    OrderNode(Order&& o) : order(std::move(o)) {}
};