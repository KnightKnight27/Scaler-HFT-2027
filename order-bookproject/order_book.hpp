#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <map>
#include <list>
#include <unordered_map>

// Order structure
struct Order {
    uint64_t order_id;
    bool is_buy;           // true = buy/bid, false = sell/ask
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;
};

// Price level for snapshot
struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

class OrderBook {
public:
    OrderBook();

    void add_order(const Order& order);
    bool cancel_order(uint64_t order_id);
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;
    void print_book(size_t depth = 10) const;

private:
    // Price level containing list of orders at that price
    using OrderList = std::list<Order>;
    
    // Bids: higher price first (descending)
    std::map<double, OrderList, std::greater<double>> bids;
    
    // Asks: lower price first (ascending)
    std::map<double, OrderList> asks;
    
    // Fast lookup for orders
    struct OrderLocation {
        bool is_buy;
        double price;
        OrderList::iterator iter;
    };
    std::unordered_map<uint64_t, OrderLocation> order_lookup;
    
    // Helper functions
    void remove_order_from_book(uint64_t order_id, const OrderLocation& loc);
};

