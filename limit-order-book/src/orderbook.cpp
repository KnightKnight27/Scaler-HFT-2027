#include "orderbook.h"
#include "order.h"
#include "level.h"
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <iostream>
#include <chrono>

OrderBook::OrderBook() {}

void OrderBook::addOrder(const Order& order) {
    auto& priceLevel = order.is_buy ? buyOrders[order.price] : sellOrders[order.price];
    priceLevel.total_quantity += order.quantity;
    priceLevel.orders.push_back(order);
}

void OrderBook::cancelOrder(int order_id) {
    for (auto& [price, level] : buyOrders) {
        auto it = std::remove_if(level.orders.begin(), level.orders.end(),
                                   [order_id](const Order& order) { return order.order_id == order_id; });
        if (it != level.orders.end()) {
            level.total_quantity -= (it->quantity);
            level.orders.erase(it, level.orders.end());
            return;
        }
    }
    for (auto& [price, level] : sellOrders) {
        auto it = std::remove_if(level.orders.begin(), level.orders.end(),
                                   [order_id](const Order& order) { return order.order_id == order_id; });
        if (it != level.orders.end()) {
            level.total_quantity -= (it->quantity);
            level.orders.erase(it, level.orders.end());
            return;
        }
    }
}

void OrderBook::amendOrder(int order_id, int new_quantity) {
    for (auto& [price, level] : buyOrders) {
        for (auto& order : level.orders) {
            if (order.order_id == order_id) {
                level.total_quantity += (new_quantity - order.quantity);
                order.quantity = new_quantity;
                return;
            }
        }
    }
    for (auto& [price, level] : sellOrders) {
        for (auto& order : level.orders) {
            if (order.order_id == order_id) {
                level.total_quantity += (new_quantity - order.quantity);
                order.quantity = new_quantity;
                return;
            }
        }
    }
}

std::vector<Order> OrderBook::getSnapshot() const {
    std::vector<Order> snapshot;
    for (const auto& [price, level] : buyOrders) {
        for (const auto& order : level.orders) {
            snapshot.push_back(order);
        }
    }
    for (const auto& [price, level] : sellOrders) {
        for (const auto& order : level.orders) {
            snapshot.push_back(order);
        }
    }
    return snapshot;
}

void OrderBook::printOrderBook() const {
    std::cout << "Buy Orders:\n";
    for (const auto& [price, level] : buyOrders) {
        std::cout << "Price: " << price << ", Total Quantity: " << level.total_quantity << "\n";
        for (const auto& order : level.orders) {
            std::cout << "  Order ID: " << order.order_id << ", Quantity: " << order.quantity << "\n";
        }
    }
    std::cout << "Sell Orders:\n";
    for (const auto& [price, level] : sellOrders) {
        std::cout << "Price: " << price << ", Total Quantity: " << level.total_quantity << "\n";
        for (const auto& order : level.orders) {
            std::cout << "  Order ID: " << order.order_id << ", Quantity: " << order.quantity << "\n";
        }
    }
}