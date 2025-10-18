#include "order_book.hpp"
#include <iostream>
#include <iomanip>

void OrderBook::add_order(const Order& order) {
    if (order.is_buy) {
        add_to_side(bid_levels, order);
    } else {
        add_to_side(ask_levels, order);
    }
}

void OrderBook::add_to_side(std::map<double, PriceLevelData, std::greater<double>>& levels, const Order& order) {
    auto& level = levels[order.price];
    level.orders.push_back(order);
    level.total_quantity += order.quantity;

    auto list_iter = std::prev(level.orders.end());
    order_lookup[order.order_id] = {order, list_iter};
}

void OrderBook::add_to_side(std::map<double, PriceLevelData, std::less<double>>& levels, const Order& order) {
    auto& level = levels[order.price];
    level.orders.push_back(order);
    level.total_quantity += order.quantity;

    auto list_iter = std::prev(level.orders.end());
    order_lookup[order.order_id] = {order, list_iter};
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto lookup_iter = order_lookup.find(order_id);
    if (lookup_iter == order_lookup.end()) {
        return false;
    }

    const OrderNode& node = lookup_iter->second;
    bool success = false;

    if (node.order.is_buy) {
        success = cancel_from_side(bid_levels, node);
    } else {
        success = cancel_from_side(ask_levels, node);
    }

    if (success) {
        order_lookup.erase(lookup_iter);
    }

    return success;
}

template<typename Comparator>
bool OrderBook::cancel_from_side(std::map<double, PriceLevelData, Comparator>& levels,
                                const OrderNode& node) {
    auto level_iter = levels.find(node.order.price);
    if (level_iter == levels.end()) {
        return false;
    }

    auto& level = level_iter->second;
    level.total_quantity -= node.order.quantity;
    level.orders.erase(node.list_position);

    if (level.orders.empty()) {
        levels.erase(level_iter);
    }

    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto lookup_iter = order_lookup.find(order_id);
    if (lookup_iter == order_lookup.end()) {
        return false;
    }

    Order original_order = lookup_iter->second.order;

    if (original_order.price != new_price) {
        cancel_order(order_id);

        Order new_order = original_order;
        new_order.price = new_price;
        new_order.quantity = new_quantity;

        add_order(new_order);
    } else {
        auto& node = lookup_iter->second;
        int64_t quantity_delta = static_cast<int64_t>(new_quantity) - static_cast<int64_t>(original_order.quantity);

        node.list_position->quantity = new_quantity;
        node.order.quantity = new_quantity;

        if (original_order.is_buy) {
            auto level_iter = bid_levels.find(original_order.price);
            if (level_iter != bid_levels.end()) {
                level_iter->second.total_quantity = static_cast<uint64_t>(
                    static_cast<int64_t>(level_iter->second.total_quantity) + quantity_delta
                );
            }
        } else {
            auto level_iter = ask_levels.find(original_order.price);
            if (level_iter != ask_levels.end()) {
                level_iter->second.total_quantity = static_cast<uint64_t>(
                    static_cast<int64_t>(level_iter->second.total_quantity) + quantity_delta
                );
            }
        }
    }

    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();

    get_top_levels(bid_levels, depth, bids);
    get_top_levels(ask_levels, depth, asks);
}

template<typename Comparator>
void OrderBook::get_top_levels(const std::map<double, PriceLevelData, Comparator>& levels,
                              size_t depth, std::vector<PriceLevel>& result) const {
    size_t count = 0;
    for (const auto& [price, level_data] : levels) {
        if (count >= depth) break;

        result.push_back({price, level_data.total_quantity});
        ++count;
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << "\n=== Order Book ===" << std::endl;
    std::cout << std::fixed << std::setprecision(2);

    std::cout << "\nAsks:" << std::endl;
    std::cout << std::setw(12) << "Price" << " | " << std::setw(12) << "Quantity" << std::endl;
    std::cout << std::string(28, '-') << std::endl;

    for (auto it = asks.rbegin(); it != asks.rend(); ++it) {
        std::cout << std::setw(12) << it->price << " | "
                  << std::setw(12) << it->total_quantity << std::endl;
    }

    std::cout << std::string(28, '=') << std::endl;

    std::cout << "\nBids:" << std::endl;
    std::cout << std::setw(12) << "Price" << " | " << std::setw(12) << "Quantity" << std::endl;
    std::cout << std::string(28, '-') << std::endl;

    for (const auto& bid : bids) {
        std::cout << std::setw(12) << bid.price << " | "
                  << std::setw(12) << bid.total_quantity << std::endl;
    }

    std::cout << "\n==================\n" << std::endl;
}
