#include "order_book.h"
#include <algorithm>

// Helper to match buy or sell orders against levels
void OrderBook::execute_match(std::map<double, List, std::greater<>>& levels, bool is_buy) {
    // For aggressive sell orders (not fully implemented here for simplicity)
    (void)levels;
    (void)is_buy;
}

void OrderBook::execute_match(std::map<double, List, std::less<>>& levels, bool is_buy) {
    // For aggressive buy orders (not fully implemented here for simplicity)
    (void)levels;
    (void)is_buy;
}

void OrderBook::add_order(const Order& o) {
    if (o.is_buy) {
        auto& level = bid_levels[o.price];
        Node* node = new Node(o);
        level.push_back(node);
        order_map[o.order_id] = std::make_tuple(true, o.price, level.size() - 1);
        execute_match(ask_levels, true); // aggressive buy matches asks
    } else {
        auto& level = ask_levels[o.price];
        Node* node = new Node(o);
        level.push_back(node);
        order_map[o.order_id] = std::make_tuple(false, o.price, level.size() - 1);
        execute_match(bid_levels, false); // aggressive sell matches bids
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_map.find(order_id);
    if (it == order_map.end()) return false;

    bool is_buy = std::get<0>(it->second);
    double px = std::get<1>(it->second);
    size_t idx = std::get<2>(it->second);

    List* level = is_buy ? &bid_levels[px] : &ask_levels[px];
    delete (*level)[idx]; // free memory
    level->erase(level->begin() + idx);

    order_map.erase(it);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_qty) {
    auto it = order_map.find(order_id);
    if (it == order_map.end()) return false;

    bool is_buy = std::get<0>(it->second);
    double old_price = std::get<1>(it->second);
    size_t idx = std::get<2>(it->second);

    List* level = is_buy ? &bid_levels[old_price] : &ask_levels[old_price];
    Node* node = (*level)[idx];
    node->order.price = new_price;
    node->order.quantity = new_qty;

    if (new_price != old_price) {
        level->erase(level->begin() + idx);
        if (is_buy) bid_levels[new_price].push_back(node);
        else ask_levels[new_price].push_back(node);
        order_map[order_id] = std::make_tuple(is_buy, new_price, (is_buy ? bid_levels[new_price].size() : ask_levels[new_price].size()) - 1);
    }

    return true;
}

void OrderBook::get_snapshot(size_t top_n, std::vector<PriceLevel>& bids,
                             std::vector<PriceLevel>& asks) const {
    size_t count = 0;
    for (auto it = bid_levels.begin(); it != bid_levels.end() && count < top_n; ++it, ++count) {
        uint64_t total = 0;
        for (auto node : it->second) total += node->order.quantity;
        bids.push_back(PriceLevel{it->first, total});
    }

    count = 0;
    for (auto it = ask_levels.begin(); it != ask_levels.end() && count < top_n; ++it, ++count) {
        uint64_t total = 0;
        for (auto node : it->second) total += node->order.quantity;
        asks.push_back(PriceLevel{it->first, total});
    }
}

void OrderBook::print_book(size_t top_n) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(top_n, bids, asks);

    std::cout << "\nBids:\n";
    for (auto& b : bids) std::cout << "  " << b.price << " : " << b.total_quantity << "\n";

    std::cout << "Asks:\n";
    for (auto& a : asks) std::cout << "  " << a.price << " : " << a.total_quantity << "\n";
}
