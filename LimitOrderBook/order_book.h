#pragma once

#include "types.h"
#include "memory_pool.h"
#include "fast_hash_map.h"
#include <vector>
#include <string>
#include <functional>

// Internal node for the intrusive doubly-linked list.
// Optimization: Struct size aligned to 64 bytes (perfect cache line)
struct OrderNode {
    Order order_data;           // 40 bytes (with natural padding)
    Limit* parent_limit;        // 8 bytes - pointer to parent limit
    OrderNode* prev;            // 8 bytes - previous order in limit queue
    OrderNode* next;            // 8 bytes - next order in limit queue
};


// The main OrderBook class managing bids and asks.
// Optimization: Uses intrusive linked lists and memory pools for performance
class OrderBook {
public:
    OrderBook();
    ~OrderBook();

    // Register a callback function to be executed on every trade.
    void register_trade_handler(std::function<void(const Trade&)> handler);

    void add_order(const Order& order);
    bool cancel_order(uint64_t order_id);
    bool amend_order(uint64_t order_id, Price new_price, uint64_t new_quantity);
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;
    void print_book(size_t depth = 10) const;

private:
    // Optimized: Using sorted vectors for price levels to improve cache locality and iteration speed 
    // Optimization: Bids sorted LOW to HIGH, Asks sorted HIGH to LOW because most of the order will be at the top levels and we want to minimize the insertion time in the middle.
    std::vector<Limit*> bids_; // LOW to HIGH
    std::vector<Limit*> asks_; // HIGH to LOW

    // Optimized: Using a fast hash map for order ID lookups which is more efficient than std::unordered_map and cache friendly
    FastHashMap<uint64_t, OrderNode*> order_lookup_;
    
    // Optimization: Using memory pools for order and limit objects to reduce fragmentation and improve allocation speed
    MemoryPool<OrderNode, 2048> order_pool_;  // 128KB
    MemoryPool<Limit, 1024> limit_pool_;       // 40KB

    // The callback function for trade reporting.
    std::function<void(const Trade&)> trade_handler_;

    // Optimization: Inline hot-path helper functions to eliminate call overhead
    inline void add_order_to_limit(OrderNode* node, Limit* limit);
    inline void remove_order_from_limit(OrderNode* node);
    void match_orders();
};

