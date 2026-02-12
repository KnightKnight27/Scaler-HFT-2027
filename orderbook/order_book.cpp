#include "order_book.hpp"
#include <iostream>
#include <iomanip>

void OrderBook::add_order(const Order& order) {
    if (order.is_buy) {
        auto bidLevel = bids_.find(order.price);
        if (bidLevel == bids_.end())
            bidLevel = bids_.emplace(order.price, std::list<Order>()).first;
        bidLevel->second.push_back(order);
        auto orderPos = --bidLevel->second.end();
        order_lookup_[order.order_id] = {order.price, orderPos};

    } else {
        auto askLevel = asks_.find(order.price);
        if (askLevel == asks_.end())
            askLevel = asks_.emplace(order.price, std::list<Order>()).first;
        askLevel->second.push_back(order);
        auto orderPos = --askLevel->second.end();
        order_lookup_[order.order_id] = {order.price, orderPos};
    }
}

bool OrderBook::cancel_order(uint64_t orderId) {
    auto lookupIt = order_lookup_.find(orderId);
    if (lookupIt == order_lookup_.end()) return false;

    bool isBuyOrder = lookupIt->second.second->is_buy;
    double price = lookupIt->second.first;
    auto orderPos = lookupIt->second.second;

    if (isBuyOrder) {
        auto priceLevel = bids_.find(price);
        if (priceLevel != bids_.end()) {
            priceLevel->second.erase(orderPos);
            if (priceLevel->second.empty())
                bids_.erase(priceLevel);
        }
    } else {
        auto priceLevel = asks_.find(price);
        if (priceLevel != asks_.end()) {
            priceLevel->second.erase(orderPos);
            if (priceLevel->second.empty())
                asks_.erase(priceLevel);
        }
    }

    order_lookup_.erase(lookupIt);
    return true;
}

bool OrderBook::amend_order(uint64_t orderId, double newPrice, uint64_t newQty) {
    auto lookupIt = order_lookup_.find(orderId);
    if (lookupIt == order_lookup_.end()) return false;

    Order oldOrder = *lookupIt->second.second;
    if (newPrice != oldOrder.price) {
        cancel_order(orderId);

        Order updatedOrder = oldOrder;
        updatedOrder.price = newPrice;
        updatedOrder.quantity = newQty;

        add_order(updatedOrder);
    } else {
        lookupIt->second.second->quantity = newQty;
    }
    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bidLevels, std::vector<PriceLevel>& askLevels) const {
    bidLevels.clear();
    askLevels.clear();

    // Bids
    size_t count = 0;
    for (auto it = bids_.cbegin(); it != bids_.cend() && count < depth; ++it) {
        double price = it->first;
        const auto& ordersAtPrice = it->second;

        uint64_t totalQty = 0;
        for (const auto& order : ordersAtPrice)
            totalQty += order.quantity;

        bidLevels.push_back({price, totalQty});
        ++count;
    }

    
    count = 0;
    for (auto it = asks_.cbegin(); it != asks_.cend() && count < depth; ++it) {
        double price = it->first;
        const auto& ordersAtPrice = it->second;

        uint64_t totalQty = 0;
        for (const auto& order : ordersAtPrice)
            totalQty += order.quantity;

        askLevels.push_back({price, totalQty});
        ++count;
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bidLevels, askLevels;
    get_snapshot(depth, bidLevels, askLevels);

    std::cout << "\n=== ORDER BOOK ===\n";

    // Asks: print lowest price first
    std::cout << "Asks:\n";
    for (size_t i = 0; i < askLevels.size(); ++i) {
        std::cout << "  " << askLevels[i].total_quantity << " @ " << askLevels[i].price << "\n";
    }

    std::cout << "----------------------\nBids:\n";
    for (size_t i = 0; i < bidLevels.size(); ++i) {
        std::cout << "  " << bidLevels[i].total_quantity << " @ " << bidLevels[i].price << "\n";
    }

    std::cout << std::endl;
}
