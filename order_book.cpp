#include "order_book.h"
#include "memory_pool.h"
#include <iostream>
#include <iomanip>
#include <algorithm>

OrderBook::OrderBook() : memory_pool(std::make_unique<MemoryPool>()) {}

OrderBook::~OrderBook() {
    for (auto& [id, node] : order_lookup) {
        memory_pool->deallocate(node);
    }
}

template<typename LevelMap>
void OrderBook::add_order_to_side(const Order& order, LevelMap& levels) {
    auto it = levels.find(order.price);

    if (it == levels.end()) {
        auto [new_it, inserted] = levels.emplace(order.price, Level(order.price));
        it = new_it;
    }

    OrderNode* node = memory_pool->allocate(order);
    it->second.orders.push_back(node);
    node->level_it = std::prev(it->second.orders.end());

    it->second.total_quantity += order.quantity;
    order_lookup[order.order_id] = node;
}

void OrderBook::add_order(const Order& order) {
    if (order_lookup.find(order.order_id) != order_lookup.end()) {
        return;
    }

    if (order.is_buy) {
        add_order_to_side(order, bid_levels);
    } else {
        add_order_to_side(order, ask_levels);
    }
}

template<typename LevelMap>
bool OrderBook::remove_order_from_side(OrderNode* node, LevelMap& levels) {
    auto it = levels.find(node->order.price);
    if (it == levels.end()) {
        return false;
    }

    it->second.orders.erase(node->level_it);
    it->second.total_quantity -= node->order.quantity;

    if (it->second.orders.empty()) {
        levels.erase(it);
    }

    return true;
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_lookup.find(order_id);
    if (it == order_lookup.end()) {
        return false;
    }

    OrderNode* node = it->second;
    bool success = false;

    if (node->order.is_buy) {
        success = remove_order_from_side(node, bid_levels);
    } else {
        success = remove_order_from_side(node, ask_levels);
    }

    if (success) {
        order_lookup.erase(it);
        memory_pool->deallocate(node);
    }

    return success;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto it = order_lookup.find(order_id);
    if (it == order_lookup.end()) {
        return false;
    }

    OrderNode* node = it->second;
    Order old_order = node->order;

    if (old_order.price != new_price) {
        cancel_order(order_id);

        Order new_order(order_id, old_order.is_buy, new_price, new_quantity, old_order.timestamp_ns);
        add_order(new_order);
    } else if (old_order.quantity != new_quantity) {
        if (old_order.is_buy) {
            auto level_it = bid_levels.find(old_order.price);
            if (level_it != bid_levels.end()) {
                level_it->second.total_quantity -= old_order.quantity;
                level_it->second.total_quantity += new_quantity;
                node->order.quantity = new_quantity;
            }
        } else {
            auto level_it = ask_levels.find(old_order.price);
            if (level_it != ask_levels.end()) {
                level_it->second.total_quantity -= old_order.quantity;
                level_it->second.total_quantity += new_quantity;
                node->order.quantity = new_quantity;
            }
        }
    }

    return true;
}

template<typename LevelMap>
void OrderBook::get_top_levels(const LevelMap& levels, size_t depth, std::vector<PriceLevel>& result) const {
    result.clear();
    result.reserve(depth);

    size_t count = 0;
    for (const auto& [price, level] : levels) {
        if (count >= depth) break;
        result.emplace_back(price, level.total_quantity);
        count++;
    }
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    get_top_levels(bid_levels, depth, bids);
    get_top_levels(ask_levels, depth, asks);
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << "\n=============== ORDER BOOK ===============\n";
    std::cout << std::setw(15) << "BIDS" << " | " << std::setw(15) << "ASKS\n";
    std::cout << std::setw(10) << "Price" << std::setw(10) << "Qty" << " | ";
    std::cout << std::setw(10) << "Price" << std::setw(10) << "Qty" << "\n";
    std::cout << "------------------------------------------\n";

    size_t max_rows = std::max(bids.size(), asks.size());

    for (size_t i = 0; i < max_rows; ++i) {
        if (i < bids.size()) {
            std::cout << std::fixed << std::setprecision(2);
            std::cout << std::setw(10) << bids[i].price;
            std::cout << std::setw(10) << bids[i].total_quantity;
        } else {
            std::cout << std::setw(20) << "";
        }

        std::cout << " | ";

        if (i < asks.size()) {
            std::cout << std::fixed << std::setprecision(2);
            std::cout << std::setw(10) << asks[i].price;
            std::cout << std::setw(10) << asks[i].total_quantity;
        }

        std::cout << "\n";
    }

    std::cout << "------------------------------------------\n";
    std::cout << "Total Orders: " << get_total_orders() << " | ";
    std::cout << "Bid Levels: " << get_bid_levels() << " | ";
    std::cout << "Ask Levels: " << get_ask_levels() << "\n";
    std::cout << "==========================================\n";
}