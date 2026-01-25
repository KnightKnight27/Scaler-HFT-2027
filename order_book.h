#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <map>
#include <unordered_map>
#include <list>

// Order structure
struct Order {
    uint64_t order_id;
    bool is_buy;
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;
};

// PriceLevel for snapshots
struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

// Main OrderBook class
class OrderBook {
private:
    // bid side: higher price = better, so use reverse order
    std::map<double, std::list<Order>, std::greater<double>> bids;

    // ask side: lower price = better, so use normal order
    std::map<double, std::list<Order>> asks;

    // O(1) lookup for cancel/amend operations
    std::unordered_map<uint64_t, Order*> order_lookup;

public:
    // Insert a new order
    void add_order(const Order& order);

    // Cancel order by ID
    bool cancel_order(uint64_t order_id);

    // Amend existing order
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);

    // Get snapshot of top N levels
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids,
                      std::vector<PriceLevel>& asks) const;

    // Print the book
    void print_book(size_t depth = 10) const;
};
