#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>
#include <map>
#include <list>
#include <functional> // for std::greater, std::less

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

struct PriceLevelData {
    // std::list for O(1) order insertion and O(1) removal, maintaining FIFO.
    std::list<Order> orders;
    uint64_t total_quantity = 0;
};

struct OrderRef {
    bool is_buy;
    double price;
    // Iterator for O(1) removal from the std::list.
    std::list<Order>::iterator list_position;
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
    // Bids sorted highest to lowest price.
    std::map<double, PriceLevelData, std::greater<double>> bids_;

    // Asks sorted lowest to highest price.
    std::map<double, PriceLevelData, std::less<double>> asks_;

    // O(1) lookup: Maps order_id to the OrderRef (which holds the list iterator).
    std::unordered_map<uint64_t, OrderRef> order_lookup_;
    
    // Internal helper functions
    void add_to_side(std::map<double, PriceLevelData, std::greater<double>>& levels, const Order& order);
    void add_to_side(std::map<double, PriceLevelData, std::less<double>>& levels, const Order& order);
    
    template<typename Comparator>
    bool cancel_from_side(std::map<double, PriceLevelData, Comparator>& levels, const OrderRef& ref);
    
    template<typename Comparator>
    void get_top_levels(const std::map<double, PriceLevelData, Comparator>& levels, 
                        size_t depth, std::vector<PriceLevel>& result) const;
};