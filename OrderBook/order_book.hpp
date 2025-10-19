#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <list>
#include <iostream>
#include <iomanip>

struct Order {
    uint64_t order_id;
    bool is_buy;
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;
};

struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

class OrderBook {
public:
    void add_order(const Order& order);
    bool cancel_order(uint64_t order_id);
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;
    void print_book(size_t depth = 10) const;

private:
    using OrderList = std::list<Order>;
    using PriceMap = std::map<double, OrderList, std::greater<double>>;  // for bids
    using AskPriceMap = std::map<double, OrderList>;                     // for asks

    PriceMap bids_;
    AskPriceMap asks_;
    // store pointer to the list container and the iterator to the order inside that list
    using OrderLocator = std::pair<OrderList*, OrderList::iterator>;
    std::unordered_map<uint64_t, OrderLocator> order_lookup_;

    void cleanup_level(bool is_buy, double price);
};
