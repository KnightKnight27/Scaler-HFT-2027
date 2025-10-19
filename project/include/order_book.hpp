#pragma once

#include "structs/order.hpp"
#include "structs/price_level.hpp"

#include <cstdint>
#include <vector>
#include <string>
#include <map>
#include <list>
#include <unordered_map>
#include <functional>

using OrderList = std::list<Order>;

struct Limit {
    uint64_t total_quantity;
    OrderList orders;

    Limit() : total_quantity(0) {}
};

using BidMap = std::map<double, Limit, std::greater<double>>;
using AskMap = std::map<double, Limit, std::less<double>>;

struct OrderLocation {
    OrderList::iterator it;
    Limit* parent_limit;
};

using OrderLookupMap = std::unordered_map<uint64_t, OrderLocation>;

class OrderBook {
public:
    OrderBook() = default;

    void add_order(const Order& order);
    bool cancel_order(uint64_t order_id);
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;
    void print_book(size_t depth = 10) const;

private:
    BidMap bids_;
    AskMap asks_;
    OrderLookupMap order_lookup_;

    void internal_add(const Order& order);
    void internal_remove(OrderLookupMap::iterator lookup_it);
};
