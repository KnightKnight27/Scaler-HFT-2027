#include "orderBook.h"
#include <iostream>
#include <iomanip>
#include <algorithm>

OrderBook::OrderBook() {}

// --- Helper Implementations ---

void OrderBook::add_to_side(std::map<double, PriceLevelData, std::greater<double>>& levels, const Order& order) {
    auto& level = levels[order.price];
    level.orders.push_back(order);
    level.total_quantity += order.quantity;

    // Store the O(1) lookup reference (iterator points to the order just added).
    auto list_iter = std::prev(level.orders.end());
    order_lookup_[order.order_id] = {order.is_buy, order.price, list_iter};
}

void OrderBook::add_to_side(std::map<double, PriceLevelData, std::less<double>>& levels, const Order& order) {
    auto& level = levels[order.price];
    level.orders.push_back(order);
    level.total_quantity += order.quantity;

    // Store the O(1) lookup reference (iterator points to the order just added).
    auto list_iter = std::prev(level.orders.end());
    order_lookup_[order.order_id] = {order.is_buy, order.price, list_iter};
}

template<typename Comparator>
bool OrderBook::cancel_from_side(std::map<double, PriceLevelData, Comparator>& levels, const OrderRef& ref) {
    auto level_iter = levels.find(ref.price);
    if (level_iter == levels.end()) {
        return false;
    }

    auto& level = level_iter->second;
    level.total_quantity -= ref.list_position->quantity;
    
    // O(1) removal using the stored iterator.
    level.orders.erase(ref.list_position);

    // Remove the price level if it becomes empty (O(logN)).
    if (level.orders.empty()) {
        levels.erase(level_iter);
    }

    return true;
}

template<typename Comparator>
void OrderBook::get_top_levels(const std::map<double, PriceLevelData, Comparator>& levels, 
                               size_t depth, std::vector<PriceLevel>& result) const {
    size_t count = 0;
    // Iterating over the map provides the required price order.
    for (const auto& pair : levels) {
        if (count >= depth) break;
        
        result.push_back({pair.first, pair.second.total_quantity});
        ++count;
    }
}

// --- Core Public Interface Implementation ---

void OrderBook::add_order(const Order& order) {
    if (order.is_buy) {
        add_to_side(bids_, order);
    } else {
        add_to_side(asks_, order);
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto lookup_iter = order_lookup_.find(order_id);
    if (lookup_iter == order_lookup_.end()) {
        return false;
    }

    const OrderRef& ref = lookup_iter->second;
    bool success;

    if (ref.is_buy) {
        success = cancel_from_side(bids_, ref);
    } else {
        success = cancel_from_side(asks_, ref);
    }

    if (success) {
        order_lookup_.erase(lookup_iter);
    }

    return success;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto lookup_iter = order_lookup_.find(order_id);
    if (lookup_iter == order_lookup_.end()) {
        return false;
    }

    OrderRef& ref = lookup_iter->second;
    // Get a mutable reference to the order data inside the list.
    Order& order_data = *ref.list_position; 
    
    double old_price = ref.price;
    uint64_t old_quantity = order_data.quantity;

    if (new_price != old_price) {
        // Price change -> Cancel + Add (lose time priority).
        Order amended_order = order_data;
        amended_order.price = new_price;
        amended_order.quantity = new_quantity;
        
        cancel_order(order_id);
        add_order(amended_order);
    } 
    else if (new_quantity != old_quantity) {
        // Quantity change only -> Update in place (keep time priority).
        
        order_data.quantity = new_quantity;
        
        // Update the aggregated quantity at the price level.
        if (ref.is_buy) {
            auto level_iter = bids_.find(old_price);
            if (level_iter != bids_.end()) {
                level_iter->second.total_quantity = level_iter->second.total_quantity - old_quantity + new_quantity;
            }
        } else {
            auto level_iter = asks_.find(old_price);
            if (level_iter != asks_.end()) {
                level_iter->second.total_quantity = level_iter->second.total_quantity - old_quantity + new_quantity;
            }
        }
    }
    
    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();
    
    get_top_levels(bids_, depth, bids);
    get_top_levels(asks_, depth, asks);
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << "\nOrder Book Snapshot (Top " << depth << " levels)\n";
    std::cout << "------------------------------------------------\n";
    std::cout << std::fixed << std::setprecision(2);

    // Print asks (reverse to show them highest price down to the best ask)
    std::cout << "             ASKS\n";
    std::cout << "  Price      |   Quantity  \n";
    std::cout << "------------------------------------------------\n";
    for (auto it = asks.rbegin(); it != asks.rend(); ++it) {
        std::cout << std::setw(11) << it->price << " | "
                  << std::setw(11) << it->total_quantity << "\n";
    }

    std::cout << "================================================\n";

    // Print bids (highest price down to the lowest bid)
    std::cout << "             BIDS\n";
    std::cout << "  Price      |   Quantity  \n";
    std::cout << "------------------------------------------------\n";
    for (const auto& bid : bids) {
        std::cout << std::setw(11) << bid.price << " | "
                  << std::setw(11) << bid.total_quantity << "\n";
    }
    std::cout << "------------------------------------------------\n";
}