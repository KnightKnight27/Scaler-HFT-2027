#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <list>
#include <map>
#include <unordered_map>
#include <iostream>
#include <algorithm>
#include <cmath>

using namespace std;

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

struct InternalPriceLevel {
    uint64_t total_quantity = 0;
    std::list<Order> orders;

    InternalPriceLevel() = default;
};

using OrderIterator = std::list<Order>::iterator;

struct OrderLookupEntry {
    double price;
    OrderIterator list_it;
};

class OrderBook {
private:
    std::map<double, InternalPriceLevel, std::greater<double>> bids_;
    std::map<double, InternalPriceLevel, std::less<double>> asks_;
    std::unordered_map<uint64_t, OrderLookupEntry> order_lookup_;

public:
    void add_order(const Order& order);
    bool cancel_order(uint64_t order_id);
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;
    void print_book(size_t depth = 10) const;

private:
    void process_matching(Order& incoming_order);
    bool execute_cancel(uint64_t order_id);
    bool price_equal(double p1, double p2) const {
        return std::fabs(p1 - p2) < 1e-9;
    }
};