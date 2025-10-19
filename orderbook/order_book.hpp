#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <map>
#include <list>
#include <unordered_map>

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
    std::map<double, std::list<Order>, std::greater<double>> bids_;
    std::map<double, std::list<Order>> asks_;
    std::unordered_map<uint64_t, std::pair<double, std::list<Order>::iterator>> order_lookup_;
};
