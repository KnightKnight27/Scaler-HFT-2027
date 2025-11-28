#ifndef ORDERBOOK_H
#define ORDERBOOK_H

#include <unordered_map>
#include <vector>
#include <memory>
#include <iostream>
#include "order.h"
#include "level.h"

class OrderBook {
public:
    OrderBook();
    
    void addOrder(const Order& order);
    void cancelOrder(int order_id);
    void amendOrder(int order_id, double new_price, int new_quantity);
    
    std::vector<Order> getSnapshot() const;
    void printOrderBook() const;

private:
    std::unordered_map<int, Order> orders; // Maps order_id to Order
    std::unordered_map<double, PriceLevel> buy_levels; // Maps price to PriceLevel for buy orders
    std::unordered_map<double, PriceLevel> sell_levels; // Maps price to PriceLevel for sell orders

    void updatePriceLevel(const Order& order);
    void removeFromPriceLevel(int order_id, double price, bool is_buy);
};

#endif // ORDERBOOK_H