#pragma once
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <map>
#include <list>
#include <memory>
#include "order.h"

class MemoryPool;

class OrderBook {
private:
    struct Level {
        double price;
        uint64_t total_quantity;
        std::list<OrderNode*> orders;

        Level(double p) : price(p), total_quantity(0) {}
    };

    using BidLevels = std::map<double, Level, std::greater<double>>;
    using AskLevels = std::map<double, Level, std::less<double>>;

    BidLevels bid_levels;
    AskLevels ask_levels;
    std::unordered_map<uint64_t, OrderNode*> order_lookup;
    std::unique_ptr<MemoryPool> memory_pool;

    template<typename LevelMap>
    void add_order_to_side(const Order& order, LevelMap& levels);

    template<typename LevelMap>
    bool remove_order_from_side(OrderNode* node, LevelMap& levels);

    template<typename LevelMap>
    void get_top_levels(const LevelMap& levels, size_t depth, std::vector<PriceLevel>& result) const;

public:
    OrderBook();
    ~OrderBook();

    void add_order(const Order& order);
    bool cancel_order(uint64_t order_id);
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;
    void print_book(size_t depth = 10) const;

    size_t get_total_orders() const { return order_lookup.size(); }
    size_t get_bid_levels() const { return bid_levels.size(); }
    size_t get_ask_levels() const { return ask_levels.size(); }
};