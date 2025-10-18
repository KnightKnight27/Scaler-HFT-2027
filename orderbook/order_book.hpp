#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <list>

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
    struct OrderNode {
        Order order;
        std::list<Order>::iterator list_position;
    };

    using OrderList = std::list<Order>;

    struct PriceLevelData {
        OrderList orders;
        uint64_t total_quantity = 0;
    };

    std::map<double, PriceLevelData, std::greater<double>> bid_levels;
    std::map<double, PriceLevelData, std::less<double>> ask_levels;
    std::unordered_map<uint64_t, OrderNode> order_lookup;

    void add_to_side(std::map<double, PriceLevelData, std::greater<double>>& levels, const Order& order);
    void add_to_side(std::map<double, PriceLevelData, std::less<double>>& levels, const Order& order);

    template<typename Comparator>
    bool cancel_from_side(std::map<double, PriceLevelData, Comparator>& levels,
                         const OrderNode& node);

    template<typename Comparator>
    void get_top_levels(const std::map<double, PriceLevelData, Comparator>& levels,
                       size_t depth, std::vector<PriceLevel>& result) const;
};
