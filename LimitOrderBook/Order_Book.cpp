#include "order_book.h"
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <iterator>

OrderBook::OrderBook() {}

OrderBook::~OrderBook() {
    for (Limit* limit : bids_) {
        limit_pool_.destroy(limit);
    }
    for (Limit* limit : asks_) {
        limit_pool_.destroy(limit);
    }
}

void OrderBook::register_trade_handler(std::function<void(const Trade&)> handler) {
    trade_handler_ = std::move(handler);
}

/*
Ultra-optimized: Minimal branches, direct operations
inline void OrderBook::add_order_to_limit(OrderNode* node, Limit* limit) {
Here we are using iterating from back because most orders will be added at the best price levels
Optimization: Branch hint - most orders added at best price levels
Also we keep bids sorted low to high and asks high to low to minimize insertion time
Also we are using linear search because the number of price levels is usually small (<100) and linear search is faster due to better cache locality
*/
void OrderBook::add_order(const Order& order) {
    OrderNode* node = order_pool_.construct();
    node->order_data = order;
    node->prev = nullptr;
    node->next = nullptr;
    node->parent_limit = nullptr;

    bool needs_match = false;

    if (order.is_buy) {
        // Check if this could match
        if (!asks_.empty() && order.price >= asks_.back()->price) [[unlikely]] {
            needs_match = true;
        }
        
        for (auto rit = bids_.rbegin(); rit != bids_.rend(); ++rit) {
            Limit* limit = *rit;
            if (limit->price == order.price) [[likely]] {
                add_order_to_limit(node, limit);
                order_lookup_.insert(order.order_id, node);
                if (needs_match) match_orders();
                return;
            }
            if (limit->price < order.price) [[unlikely]] {
                Limit* new_limit = limit_pool_.construct(order.price, true);
                bids_.insert(rit.base(), new_limit);
                add_order_to_limit(node, new_limit);
                order_lookup_.insert(order.order_id, node);
                if (needs_match) match_orders();
                return;
            }
        }
        Limit* new_limit = limit_pool_.construct(order.price, true);
        // Maintain bids_ sorted LOW -> HIGH
        if (bids_.empty() || order.price > bids_.back()->price) {
            bids_.push_back(new_limit); // new highest bid
        } else {
            // new lowest bid
            bids_.insert(bids_.begin(), new_limit);
        }
        add_order_to_limit(node, new_limit);

    } else {
        // Check if this could match
        if (!bids_.empty() && order.price <= bids_.back()->price) [[unlikely]] {
            needs_match = true;
        }
        
        for (auto rit = asks_.rbegin(); rit != asks_.rend(); ++rit) {
            Limit* limit = *rit;
            if (limit->price == order.price) [[likely]] {
                add_order_to_limit(node, limit);
                order_lookup_.insert(order.order_id, node);
                if (needs_match) match_orders();
                return;
            }
            if (limit->price > order.price) [[unlikely]] {
                Limit* new_limit = limit_pool_.construct(order.price, false);
                asks_.insert(rit.base(), new_limit);
                add_order_to_limit(node, new_limit);
                order_lookup_.insert(order.order_id, node);
                if (needs_match) match_orders();
                return;
            }
        }
        Limit* new_limit = limit_pool_.construct(order.price, false);
        // Maintain asks_ sorted HIGH -> LOW
        if (asks_.empty() || order.price > asks_.front()->price) {
            asks_.insert(asks_.begin(), new_limit); // new highest ask
        } else {
            asks_.push_back(new_limit); // new lowest ask
        }
        add_order_to_limit(node, new_limit);
    }

    order_lookup_.insert(order.order_id, node);
    if (needs_match) match_orders();
}

/*
Ultra-optimized: Core matching loop with minimal branches
*/
void OrderBook::match_orders() {
    for (;;) {
        // Optimization: Branch hint - spread crossing is relatively rare in normal operation
        if (bids_.empty() || asks_.empty() || bids_.back()->price < asks_.back()->price) [[unlikely]] {
            break;
        }

        Limit* best_bid_limit = bids_.back();
        Limit* best_ask_limit = asks_.back();
        OrderNode* bid_order = best_bid_limit->head;
        OrderNode* ask_order = best_ask_limit->head;

        uint64_t trade_quantity = std::min(bid_order->order_data.quantity, ask_order->order_data.quantity);
        Price trade_price = best_ask_limit->price;  // Fixed-point price

        // This is extremely fast if the handler is a no-op lambda.
        if (trade_handler_) [[likely]] {
            trade_handler_({
                bid_order->order_data.order_id,
                ask_order->order_data.order_id,
                trade_price,
                trade_quantity
            });
        }

        bid_order->order_data.quantity -= trade_quantity;
        ask_order->order_data.quantity -= trade_quantity;
        best_bid_limit->total_quantity -= trade_quantity;
        best_ask_limit->total_quantity -= trade_quantity;

        // Optimization: Branch hints - orders frequently get fully filled
        if (bid_order->order_data.quantity == 0) [[likely]] {
            uint64_t id = bid_order->order_data.order_id;
            remove_order_from_limit(bid_order);
            order_lookup_.erase(id);
            order_pool_.destroy(bid_order);
        }
        
        if (ask_order->order_data.quantity == 0) [[likely]] {
            uint64_t id = ask_order->order_data.order_id;
            remove_order_from_limit(ask_order);
            order_lookup_.erase(id);
            order_pool_.destroy(ask_order);
        }

        // Optimization: Branch hints - limits often deplete completely during matching
        if (best_bid_limit->total_quantity == 0) [[likely]] {
            bids_.pop_back();
            limit_pool_.destroy(best_bid_limit);
        }
        if (best_ask_limit->total_quantity == 0) [[likely]] {
            asks_.pop_back();
            limit_pool_.destroy(best_ask_limit);
        }
    }
}

/*
Ultra-optimized: Simplest possible cancel logic with minimal branches
*/
bool OrderBook::cancel_order(uint64_t order_id) {
    OrderNode* node_to_cancel = order_lookup_.find(order_id);
    if (node_to_cancel == nullptr) [[unlikely]] {
        return false;
    }
    Limit* limit = node_to_cancel->parent_limit;

    remove_order_from_limit(node_to_cancel); // O(1) operation
    order_lookup_.erase(order_id);
    order_pool_.destroy(node_to_cancel);

    // Remove empty limit - optimized: check from back (most likely position)
    if (limit->total_quantity == 0) [[unlikely]] {
        auto& book = limit->is_bid ? bids_ : asks_;
        
        // Search from back - empty limits often at best price
        for (auto it = book.rbegin(); it != book.rend(); ++it) {
            if (*it == limit) {
                book.erase(it.base() - 1);
                limit_pool_.destroy(limit);
                return true;
            }
        }
    }
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, Price new_price, uint64_t new_quantity) {
    OrderNode* node = order_lookup_.find(order_id);
    // Optimization: Branch hint - order usually exists
    if (node == nullptr) [[unlikely]] {
        return false;
    }

    const Order& old_order = node->order_data;

    // Early exit for no-op amends (optimization)
    // Optimization: Branch hint - most amends actually change price or quantity
    if (old_order.price == new_price && old_order.quantity == new_quantity) [[unlikely]] {
        return true;
    }

    // Optimization: Branch hint - quantity-only changes are more common than price changes
    if (old_order.price != new_price) [[unlikely]] {
        Order new_order = old_order;
        new_order.price = new_price;
        new_order.quantity = new_quantity;
        
        cancel_order(order_id);
        add_order(new_order);
    } else if (old_order.quantity != new_quantity) [[likely]] {
        Limit* limit = node->parent_limit;
        limit->total_quantity -= old_order.quantity;
        limit->total_quantity += new_quantity;
        node->order_data.quantity = new_quantity;
    }
    return true;
}

// Ultra-optimized: Minimal branches, direct operations
inline void OrderBook::add_order_to_limit(OrderNode* node, Limit* limit) {
    node->parent_limit = limit;
    OrderNode* tail = limit->tail;
    if (tail) {
        tail->next = node;
        node->prev = tail;
        limit->tail = node;
    } else {
        limit->head = limit->tail = node;
    }
    limit->total_quantity += node->order_data.quantity;
}

// Ultra-optimized: Minimal branches
inline void OrderBook::remove_order_from_limit(OrderNode* node) {
    Limit* limit = node->parent_limit;
    limit->total_quantity -= node->order_data.quantity;

    OrderNode* prev = node->prev;
    OrderNode* next = node->next;
    
    if (prev) prev->next = next;
    else limit->head = next;
    
    if (next) next->prev = prev;
    else limit->tail = prev;
}


void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    bids.reserve(depth);
    asks.clear();
    asks.reserve(depth);

    size_t count = 0;
    for (auto it = bids_.rbegin(); it != bids_.rend() && count < depth; ++it, ++count) {
        bids.push_back({(*it)->price, (*it)->total_quantity});
    }

    count = 0;
    for (auto it = asks_.rbegin(); it != asks_.rend() && count < depth; ++it, ++count) {
        asks.push_back({(*it)->price, (*it)->total_quantity});
    }
}

/*
Ultra-optimized: Minimal branches, direct operations
use \n instead of std::endl for new line to avoid flushing
*/
void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bid_levels, ask_levels;
    get_snapshot(depth, bid_levels, ask_levels);

    std::cout << std::string(50, '-') << "\n";
    std::cout << "ORDER BOOK\n";
    std::cout << std::string(50, '-') << "\n";

    // BIDS on LEFT, ASKS on RIGHT
    std::cout << std::setw(24) << std::left << "BIDS" << "|" << std::setw(24) << std::right << "ASKS\n";
    std::cout << std::setw(12) << std::left << "Price" << std::setw(12) << std::right << "Quantity" << "|";
    std::cout << std::setw(12) << std::left << " Price" << std::setw(12) << std::right << "Quantity\n";
    std::cout << std::string(50, '-') << "\n";

    size_t num_levels = std::max(bid_levels.size(), ask_levels.size());
    // After get_snapshot with reverse iteration:
    // - bid_levels: sorted descending (highest first) - display as-is
    // - ask_levels: sorted ascending (lowest first) - display as-is

    for (size_t i = 0; i < num_levels; ++i) {
        // Display BIDS on the LEFT (highest to lowest)
        if (i < bid_levels.size()) {
            std::cout << std::fixed << std::setprecision(2) 
                      << std::setw(12) << std::left << to_double_price(bid_levels[i].price)
                      << std::setw(12) << std::right << bid_levels[i].total_quantity;
        } else {
            std::cout << std::setw(24) << " ";
        }
        
        std::cout << "|";
        
        // Display ASKS on the RIGHT (lowest to highest)
        if (i < ask_levels.size()) {
            std::cout << std::fixed << std::setprecision(2) 
                      << std::setw(13) << std::left << to_double_price(ask_levels[i].price)
                      << std::setw(11) << std::right << ask_levels[i].total_quantity;
        } else {
            std::cout << std::setw(24) << " ";
        }
        std::cout << "\n";
    }
    std::cout << std::string(50, '-') << std::endl;
}

