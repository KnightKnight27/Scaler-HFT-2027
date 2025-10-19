#pragma once

#include "common.h"
#include "memory_pool.h"
#include <vector>
#include <string>
#include <map>
#include <unordered_map>
#include <functional> // for std::greater

// Forward declaration
class OrderBook;


struct PriceLevelQueue
{
    double price;
    uint64_t total_quantity;
    OrderNode *head;
    OrderNode *tail;

    PriceLevelQueue(double p) : price(p), total_quantity(0), head(nullptr), tail(nullptr) {}
};

// Internal node for the intrusive doubly-linked list.
// This is the object managed by the MemoryPool. It contains the order data.
struct OrderNode
{
    Order order_data;
    OrderNode *prev;
    OrderNode *next;
    PriceLevelQueue *parent_price_level_queue; // Pointer back to the parent price level queue
};

class OrderBook
{
public:
    OrderBook();
    ~OrderBook();

    // --- Core Public Interface (as per assignment) ---

    // Insert a new order into the book and run matching logic.
    void add_order(const Order &order);

    // Cancel an existing order by its ID.
    bool cancel_order(uint64_t order_id);

    // Amend an existing order's price or quantity.
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);

    // Get a snapshot of top N bid and ask levels.
    void get_snapshot(size_t depth, std::vector<PriceLevel> &bids, std::vector<PriceLevel> &asks) const;

    // Print current state of the order book to the console.
    void print_book(size_t depth = 10) const;

    // Enable/disable verbose logging (e.g., per-trade prints) for performance runs.
    void set_verbose(bool enabled) { verbose_ = enabled; }

private:
    // --- Internal Data Structures ---

    // Bids sorted from highest to lowest price
    using BidMap = std::map<double, PriceLevelQueue, std::greater<double>>;
    // Asks sorted from lowest to highest price
    using AskMap = std::map<double, PriceLevelQueue>;

    BidMap bids_;
    AskMap asks_;

    // O(1) lookup for active orders. Maps order_id to the node in the book.
    std::unordered_map<uint64_t, OrderNode *> order_lookup_;

    // Memory pool for efficient OrderNode allocation.
    MemoryPool<OrderNode> order_pool_;

    // Controls whether to print per-trade/log output.
    bool verbose_ = true;

    // --- Internal Helper Functions ---

    // Handles the logic of adding an order node to a price level queue.
    void add_order_to_price_level_queue(OrderNode *node, PriceLevelQueue &level);

    // Handles the logic of removing an order node from a price level queue.
    void remove_order_from_price_level_queue(OrderNode *node);

    // (Optional but implemented) Matching engine logic.
    void match_orders();
};
