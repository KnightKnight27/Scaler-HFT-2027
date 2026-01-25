#pragma once
#include <iostream>
#include <map>
#include <unordered_map>
#include <vector>
#include <tuple>
#include <cstdint> // Fix for uint64_t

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
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_qty);
    void print_book(size_t top_n) const;
    void get_snapshot(size_t top_n, std::vector<PriceLevel>& bids,
                      std::vector<PriceLevel>& asks) const;

private:
    struct Node {
        Order order;
        Node(const Order& o) : order(o) {}
    };

    using List = std::vector<Node*>;

    std::map<double, List, std::greater<>> bid_levels;
    std::map<double, List, std::less<>> ask_levels;
    std::unordered_map<uint64_t, std::tuple<bool, double, size_t>> order_map;

    void execute_match(std::map<double, List, std::greater<>>& levels, bool is_buy);
    void execute_match(std::map<double, List, std::less<>>& levels, bool is_buy);
};
