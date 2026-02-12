#include "order_book.h"
#include <iostream>
#include <iomanip>

void OrderBook::add_order(const Order& order) {
    if (order_lookup_.count(order.order_id)) {
        return;
    }

    if (order.is_buy) {
        auto& level = bids_[order.price];
        level.fifo.push_back(order);
        level.total_quantity += order.quantity;
        auto it = std::prev(level.fifo.end());
        order_lookup_[order.order_id] = OrderRef{true, order.price, it};
    } else {
        auto& level = asks_[order.price];
        level.fifo.push_back(order);
        level.total_quantity += order.quantity;
        auto it = std::prev(level.fifo.end());
        order_lookup_[order.order_id] = OrderRef{false, order.price, it};
    }
    match();
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_lookup_.find(order_id);
    if (it == order_lookup_.end()) return false;

    const bool is_buy = it->second.is_buy;
    const double price = it->second.price;
    auto list_it = it->second.it;

    if (is_buy) {
        auto level_it = bids_.find(price);
        if (level_it == bids_.end()) { order_lookup_.erase(it); return false; }
        level_it->second.total_quantity -= list_it->quantity;
        level_it->second.fifo.erase(list_it);
        if (level_it->second.fifo.empty()) bids_.erase(level_it);
    } else {
        auto level_it = asks_.find(price);
        if (level_it == asks_.end()) { order_lookup_.erase(it); return false; }
        level_it->second.total_quantity -= list_it->quantity;
        level_it->second.fifo.erase(list_it);
        if (level_it->second.fifo.empty()) asks_.erase(level_it);
    }

    order_lookup_.erase(it);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto it = order_lookup_.find(order_id);
    if (it == order_lookup_.end()) return false;

    OrderRef ref = it->second;
    Order& existing = *ref.it;

    if (existing.price != new_price) {
        Order amended = existing;
        amended.price = new_price;
        amended.quantity = new_quantity;
        cancel_order(order_id);
        add_order(amended);
        return true;
    }

    if (existing.quantity != new_quantity) {
        int64_t delta = static_cast<int64_t>(new_quantity) - static_cast<int64_t>(existing.quantity);
        existing.quantity = new_quantity;
        if (ref.is_buy) {
            auto level_it = bids_.find(ref.price);
            if (level_it != bids_.end()) {
                level_it->second.total_quantity = static_cast<uint64_t>(static_cast<int64_t>(level_it->second.total_quantity) + delta);
            }
        } else {
            auto level_it = asks_.find(ref.price);
            if (level_it != asks_.end()) {
                level_it->second.total_quantity = static_cast<uint64_t>(static_cast<int64_t>(level_it->second.total_quantity) + delta);
            }
        }
    }
    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();

    size_t count = 0;
    for (const auto& kv : bids_) {
        if (count++ >= depth) break;
        bids.push_back(PriceLevel{kv.first, kv.second.total_quantity});
    }

    count = 0;
    for (const auto& kv : asks_) {
        if (count++ >= depth) break;
        asks.push_back(PriceLevel{kv.first, kv.second.total_quantity});
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << std::string(50, '-') << "\n";
    std::cout << "ORDER BOOK" << "\n";
    std::cout << std::string(50, '-') << "\n";

    std::cout << std::setw(24) << std::left << "BIDS" << "|" << std::setw(24) << std::right << "ASKS\n";
    std::cout << std::setw(12) << std::left << "Price" << std::setw(12) << std::right << "Quantity" << "|";
    std::cout << std::setw(12) << std::left << " Price" << std::setw(12) << std::right << "Quantity\n";
    std::cout << std::string(50, '-') << "\n";

    const size_t rows = std::max(bids.size(), asks.size());
    std::cout << std::fixed << std::setprecision(2);
    for (size_t i = 0; i < rows; ++i) {
        if (i < bids.size()) {
            std::cout << std::setw(12) << std::left << bids[i].price
                      << std::setw(12) << std::right << bids[i].total_quantity;
        } else {
            std::cout << std::setw(24) << " ";
        }
        std::cout << "|";
        if (i < asks.size()) {
            std::cout << std::setw(13) << std::left << asks[i].price
                      << std::setw(11) << std::right << asks[i].total_quantity;
        } else {
            std::cout << std::setw(24) << " ";
        }
        std::cout << "\n";
    }
    std::cout << std::string(50, '-') << std::endl;
}

void OrderBook::match() {
    for (;;) {
        if (bids_.empty() || asks_.empty()) break;
        auto best_bid_it = bids_.begin();
        auto best_ask_it = asks_.begin();
        if (best_bid_it->first < best_ask_it->first) break;

        auto& bid_level = best_bid_it->second;
        auto& ask_level = best_ask_it->second;
        if (bid_level.fifo.empty() || ask_level.fifo.empty()) break;

        Order& bid = bid_level.fifo.front();
        Order& ask = ask_level.fifo.front();

        uint64_t traded = bid.quantity < ask.quantity ? bid.quantity : ask.quantity;

        bid.quantity -= traded;
        ask.quantity -= traded;
        bid_level.total_quantity -= traded;
        ask_level.total_quantity -= traded;

        if (bid.quantity == 0) {
            order_lookup_.erase(bid.order_id);
            bid_level.fifo.pop_front();
            if (bid_level.fifo.empty()) bids_.erase(best_bid_it);
        }

        if (ask.quantity == 0) {
            order_lookup_.erase(ask.order_id);
            ask_level.fifo.pop_front();
            if (ask_level.fifo.empty()) asks_.erase(best_ask_it);
        }
    }
}


