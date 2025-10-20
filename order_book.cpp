#include "order_book.h"
#include <iostream>
#include <iomanip>

void OrderBook::add_order(const Order& order) {
    if (order.is_buy) {
        // add to bid side
        bids[order.price].push_back(order);
        // store pointer for lookup
        order_lookup[order.order_id] = &bids[order.price].back();
    } else {
        // add to ask side
        asks[order.price].push_back(order);
        order_lookup[order.order_id] = &asks[order.price].back();
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_lookup.find(order_id);
    if (it == order_lookup.end()) {
        return false;  // order not found
    }

    Order* order_ptr = it->second;
    double price = order_ptr->price;
    bool is_buy = order_ptr->is_buy;

    // remove from the appropriate side
    if (is_buy) {
        auto& price_level = bids[price];
        for (auto list_it = price_level.begin(); list_it != price_level.end(); ++list_it) {
            if (list_it->order_id == order_id) {
                price_level.erase(list_it);
                break;
            }
        }
        // if price level is empty, remove it
        if (price_level.empty()) {
            bids.erase(price);
        }
    } else {
        auto& price_level = asks[price];
        for (auto list_it = price_level.begin(); list_it != price_level.end(); ++list_it) {
            if (list_it->order_id == order_id) {
                price_level.erase(list_it);
                break;
            }
        }
        if (price_level.empty()) {
            asks.erase(price);
        }
    }

    order_lookup.erase(it);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto it = order_lookup.find(order_id);
    if (it == order_lookup.end()) {
        return false;
    }

    Order* order_ptr = it->second;
    double old_price = order_ptr->price;

    // if price changed, treat as cancel + add
    if (old_price != new_price) {
        Order new_order = *order_ptr;
        new_order.price = new_price;
        new_order.quantity = new_quantity;

        cancel_order(order_id);
        add_order(new_order);
    } else {
        // just update quantity
        order_ptr->quantity = new_quantity;
    }

    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bid_levels,
                              std::vector<PriceLevel>& ask_levels) const {
    bid_levels.clear();
    ask_levels.clear();

    // get top N bids
    size_t count = 0;
    for (const auto& [price, orders] : bids) {
        if (count >= depth) break;

        uint64_t total_qty = 0;
        for (const auto& order : orders) {
            total_qty += order.quantity;
        }

        bid_levels.push_back({price, total_qty});
        count++;
    }

    // get top N asks
    count = 0;
    for (const auto& [price, orders] : asks) {
        if (count >= depth) break;

        uint64_t total_qty = 0;
        for (const auto& order : orders) {
            total_qty += order.quantity;
        }

        ask_levels.push_back({price, total_qty});
        count++;
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bid_levels, ask_levels;
    get_snapshot(depth, bid_levels, ask_levels);

    std::cout << "\n========== ORDER BOOK ==========\n";
    std::cout << std::fixed << std::setprecision(2);

    std::cout << "\nASKS:\n";
    std::cout << "Price\t\tQuantity\n";
    std::cout << "-----\t\t--------\n";

    // print asks in reverse (highest first)
    for (auto it = ask_levels.rbegin(); it != ask_levels.rend(); ++it) {
        std::cout << it->price << "\t\t" << it->total_quantity << "\n";
    }

    std::cout << "\n--- SPREAD ---\n\n";

    std::cout << "BIDS:\n";
    std::cout << "Price\t\tQuantity\n";
    std::cout << "-----\t\t--------\n";

    for (const auto& level : bid_levels) {
        std::cout << level.price << "\t\t" << level.total_quantity << "\n";
    }

    std::cout << "================================\n\n";
}
