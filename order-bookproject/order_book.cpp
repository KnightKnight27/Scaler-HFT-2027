#include "order_book.hpp"
#include <iostream>
#include <iomanip>

OrderBook::OrderBook() {}

void OrderBook::add_order(const Order& order) {
    if (order.is_buy) {
        // Add to bids
        auto& order_list = bids[order.price];
        order_list.push_back(order);
        auto iter = std::prev(order_list.end());
        order_lookup[order.order_id] = {true, order.price, iter};
    } else {
        // Add to asks
        auto& order_list = asks[order.price];
        order_list.push_back(order);
        auto iter = std::prev(order_list.end());
        order_lookup[order.order_id] = {false, order.price, iter};
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_lookup.find(order_id);
    if (it == order_lookup.end()) {
        return false;  // Order not found
    }
    
    remove_order_from_book(order_id, it->second);
    order_lookup.erase(it);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto it = order_lookup.find(order_id);
    if (it == order_lookup.end()) {
        return false;  // Order not found
    }
    
    OrderLocation& loc = it->second;
    Order& order = *(loc.iter);
    
    // If price changes, remove and re-add
    if (order.price != new_price) {
        Order new_order = order;
        new_order.price = new_price;
        new_order.quantity = new_quantity;
        
        remove_order_from_book(order_id, loc);
        order_lookup.erase(it);
        add_order(new_order);
    } else {
        // Only quantity changed, update in place
        order.quantity = new_quantity;
    }
    
    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids_out, std::vector<PriceLevel>& asks_out) const {
    bids_out.clear();
    asks_out.clear();
    
    // Get bid levels (already sorted highest to lowest)
    size_t count = 0;
    for (const auto& [price, order_list] : bids) {
        if (count >= depth) break;
        
        uint64_t total_qty = 0;
        for (const auto& order : order_list) {
            total_qty += order.quantity;
        }
        
        bids_out.push_back({price, total_qty});
        count++;
    }
    
    // Get ask levels (already sorted lowest to highest)
    count = 0;
    for (const auto& [price, order_list] : asks) {
        if (count >= depth) break;
        
        uint64_t total_qty = 0;
        for (const auto& order : order_list) {
            total_qty += order.quantity;
        }
        
        asks_out.push_back({price, total_qty});
        count++;
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids_levels, asks_levels;
    get_snapshot(depth, bids_levels, asks_levels);
    
    std::cout << "\n========== ORDER BOOK ==========\n";
    std::cout << std::fixed << std::setprecision(2);
    
    std::cout << "\nASKS (Sell Orders):\n";
    std::cout << "Price\t\tQuantity\n";
    std::cout << "------\t\t--------\n";
    
    // Print asks in reverse (highest to lowest)
    for (auto it = asks_levels.rbegin(); it != asks_levels.rend(); ++it) {
        std::cout << it->price << "\t\t" << it->total_quantity << "\n";
    }
    
    std::cout << "\n--- SPREAD ---\n\n";
    
    std::cout << "BIDS (Buy Orders):\n";
    std::cout << "Price\t\tQuantity\n";
    std::cout << "------\t\t--------\n";
    
    // Print bids (highest to lowest)
    for (const auto& level : bids_levels) {
        std::cout << level.price << "\t\t" << level.total_quantity << "\n";
    }
    
    std::cout << "================================\n\n";
}

void OrderBook::remove_order_from_book(uint64_t order_id, const OrderLocation& loc) {
    if (loc.is_buy) {
        auto price_it = bids.find(loc.price);
        if (price_it != bids.end()) {
            price_it->second.erase(loc.iter);
            // Remove price level if empty
            if (price_it->second.empty()) {
                bids.erase(price_it);
            }
        }
    } else {
        auto price_it = asks.find(loc.price);
        if (price_it != asks.end()) {
            price_it->second.erase(loc.iter);
            // Remove price level if empty
            if (price_it->second.empty()) {
                asks.erase(price_it);
            }
        }
    }
}

