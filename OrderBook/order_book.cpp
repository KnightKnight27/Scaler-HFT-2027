#include "order_book.hpp"
#include <iterator>

void OrderBook::add_order(const Order& order) {
    if (order_lookup_.count(order.order_id)) return; // duplicate order_id

    if (order.is_buy) {
        auto &level = bids_[order.price];
        level.push_back(order);
        auto it = std::prev(level.end());
        order_lookup_[order.order_id] = {&level, it};
    } else {
        auto &level = asks_[order.price];
        level.push_back(order);
        auto it = std::prev(level.end());
        order_lookup_[order.order_id] = {&level, it};
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_lookup_.find(order_id);
    if (it == order_lookup_.end()) return false;
    auto locator = it->second;
    OrderList* list_ptr = locator.first;
    auto ord_it = locator.second;
    bool is_buy = ord_it->is_buy;
    double price = ord_it->price;

    // erase from the list using iterator
    list_ptr->erase(ord_it);
    // cleanup the level in the map (may need to find by price)
    cleanup_level(is_buy, price);

    order_lookup_.erase(it);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto it = order_lookup_.find(order_id);
    if (it == order_lookup_.end()) return false;
    auto locator = it->second;
    OrderList* list_ptr = locator.first;
    auto ord_it = locator.second;
    if (ord_it->price != new_price) {
        // Treat as cancel + add preserving timestamp and side
        bool is_buy = ord_it->is_buy;
        uint64_t ts = ord_it->timestamp_ns;
        // erase existing
        list_ptr->erase(ord_it);
        cleanup_level(is_buy, ord_it->price);
        order_lookup_.erase(it);
        add_order({order_id, is_buy, new_price, new_quantity, ts});
    } else {
        ord_it->quantity = new_quantity;
    }
    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();

    // top bids
    size_t count = 0;
    for (const auto& [price, orders] : bids_) {
        if (count++ >= depth) break;
        uint64_t total = 0;
        for (const auto& o : orders) total += o.quantity;
        bids.push_back({price, total});
    }

    // top asks
    count = 0;
    for (const auto& [price, orders] : asks_) {
        if (count++ >= depth) break;
        uint64_t total = 0;
        for (const auto& o : orders) total += o.quantity;
        asks.push_back({price, total});
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << "\n------ ORDER BOOK (Top " << depth << ") ------\n";
    std::cout << std::setw(12) << "ASK_QTY" << " | "
              << std::setw(12) << "ASK_PRICE" << " || "
              << std::setw(12) << "BID_PRICE" << " | "
              << std::setw(12) << "BID_QTY" << "\n";
    std::cout << "---------------------------------------------------------\n";

    for (size_t i = 0; i < depth; ++i) {
        std::string ask_qty = (i < asks.size()) ? std::to_string(asks[i].total_quantity) : "";
        std::string ask_price = (i < asks.size()) ? std::to_string(asks[i].price) : "";
        std::string bid_price = (i < bids.size()) ? std::to_string(bids[i].price) : "";
        std::string bid_qty = (i < bids.size()) ? std::to_string(bids[i].total_quantity) : "";

        std::cout << std::setw(12) << ask_qty << " | "
                  << std::setw(12) << ask_price << " || "
                  << std::setw(12) << bid_price << " | "
                  << std::setw(12) << bid_qty << "\n";
    }
}

void OrderBook::cleanup_level(bool is_buy, double price) {
    if (is_buy) {
        auto it = bids_.find(price);
        if (it != bids_.end() && it->second.empty()) bids_.erase(it);
    } else {
        auto it = asks_.find(price);
        if (it != asks_.end() && it->second.empty()) asks_.erase(it);
    }
}
