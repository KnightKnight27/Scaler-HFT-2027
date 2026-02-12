#include "../include/order_book.hpp"
#include <iostream>
#include <iomanip>

OrderBook::OrderBook()
    : allocator_(&memory_pool_),
      bids_(allocator_),
      asks_(allocator_),
      order_lookup_(allocator_)
{}

void OrderBook::add_order(const Order& order) {
    if (order_lookup_.count(order.order_id)) {
        return;
    }
    internal_add(order);
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto lookup_it = order_lookup_.find(order_id);
    if (lookup_it == order_lookup_.end()) {
        return false;
    }
    internal_remove(lookup_it);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto lookup_it = order_lookup_.find(order_id);
    if (lookup_it == order_lookup_.end()) {
        return false;
    }

    OrderLocation& location = lookup_it->second;
    Limit* limit = location.parent_limit;
    auto order_it = location.it;
    const Order& old_order = *order_it;

    if (old_order.price != new_price) {
        Order new_order = old_order;
        new_order.price = new_price;
        new_order.quantity = new_quantity;
        internal_remove(lookup_it);
        internal_add(new_order);
    }
    else if (old_order.quantity != new_quantity) {
        limit->total_quantity = (limit->total_quantity - old_order.quantity) + new_quantity;
        order_it->quantity = new_quantity;
    }
    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();
    bids.reserve(depth);
    asks.reserve(depth);

    size_t count = 0;
    for (const auto& [price, limit] : bids_) {
        if (count >= depth) break;
        bids.push_back({price, limit.total_quantity});
        count++;
    }

    count = 0;
    for (const auto& [price, limit] : asks_) {
        if (count >= depth) break;
        asks.push_back({price, limit.total_quantity});
        count++;
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\n--- ORDER BOOK STATE ---" << std::endl;
    std::cout << "==========================" << std::endl;

    if (asks.empty()) {
        std::cout << "          NO ASKS         " << std::endl;
    } else {
        std::cout << "         ASKS         " << std::endl;
        std::cout << "--------------------------" << std::endl;
        std::cout << "  Price   |  Quantity" << std::endl;
        std::cout << "--------------------------" << std::endl;
        for (auto it = asks.rbegin(); it != asks.rend(); ++it) {
            std::cout << std::setw(9) << it->price << " | " << std::setw(9) << it->total_quantity << std::endl;
        }
    }

    std::cout << "==========================" << std::endl;

    if (bids.empty()) {
        std::cout << "          NO BIDS         " << std::endl;
    } else {
        for (const auto& level : bids) {
            std::cout << std::setw(9) << level.price << " | " << std::setw(9) << level.total_quantity << std::endl;
        }
        std::cout << "--------------------------" << std::endl;
        std::cout << "         BIDS         " << std::endl;
    }
    
    std::cout << "==========================\n" << std::endl;
}

void OrderBook::internal_add(const Order& order) {
    if (order.is_buy) {
        auto [limit_it, inserted] = bids_.try_emplace(order.price, allocator_);
        Limit& limit = limit_it->second;

        limit.orders.push_back(order); 
        limit.total_quantity += order.quantity;

        auto order_it = std::prev(limit.orders.end()); 
        order_lookup_[order.order_id] = {order_it, &limit};
    } else {
        auto [limit_it, inserted] = asks_.try_emplace(order.price, allocator_);
        Limit& limit = limit_it->second;

        limit.orders.push_back(order);
        limit.total_quantity += order.quantity;

        auto order_it = std::prev(limit.orders.end());
        order_lookup_[order.order_id] = {order_it, &limit};
    }
}

void OrderBook::internal_remove(OrderLookupMap::iterator lookup_it) {
    const OrderLocation& location = lookup_it->second;
    Limit* limit = location.parent_limit;
    auto order_it = location.it;
    const Order& order = *order_it;

    limit->total_quantity -= order.quantity;
    limit->orders.erase(order_it); 
    order_lookup_.erase(lookup_it); 

    if (limit->orders.empty()) {
        if (order.is_buy) {
            bids_.erase(order.price);
        } else {
            asks_.erase(order.price);
        }
    }
}
