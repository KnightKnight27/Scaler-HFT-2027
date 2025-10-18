#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <iostream>

using namespace std;

string format_double(double value) {
    // Format with 2 decimal places
    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%6.2f", value);
    return string(buffer);
}
string format_int(uint64_t value) {
    string formatted_value = to_string(value);
    // Pad with spaces to align properly (4 digits)
    while(formatted_value.length() < 4) {
        formatted_value = " " + formatted_value;
    }
    return formatted_value;
}

struct Order {
    uint64_t order_id;     // Unique order identifier
    bool is_buy;           // true = buy, false = sell
    double price;          // Limit price
    uint64_t quantity;     // Remaining quantity
    uint64_t timestamp_ns; // Order entry timestamp in nanoseconds
    
    // Constructor
    Order(uint64_t id, bool buy, double p, uint64_t qty, uint64_t ts)
        : order_id(id), is_buy(buy), price(p), quantity(qty), timestamp_ns(ts) {}
};

struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

class OrderBook {
    private:
    map<uint64_t, const Order*> order_map;

    vector<const Order*> buy_orders;
    vector<const Order*> sell_orders;

    public:
    ~OrderBook() {
        for (auto& entry : order_map) {
            delete entry.second;
        }
        order_map.clear();
        buy_orders.clear();
        sell_orders.clear();
    }
    // Insert a new order into the book
    void add_order(const Order& order) {
        const Order* savedOrder = new Order(order);
        order_map[savedOrder->order_id] = savedOrder;
        vector<const Order*>* orders = (savedOrder->is_buy) ? &buy_orders : &sell_orders;

        orders->push_back(savedOrder);
        sort(orders->begin(), orders->end(), [](
            const Order* a,
            const Order* b
        ) {
        if (a->price == b->price)
            return a->timestamp_ns < b->timestamp_ns;

        return a->is_buy
            ? a->price > b->price
            : a->price < b->price;
        });
    }
    // Cancel an existing order by its ID
    bool cancel_order(uint64_t order_id) {
        const Order* savedOrder = order_map[order_id];
        if(savedOrder == nullptr) {
            return false;
        }
        vector<const Order*>* orders = (savedOrder->is_buy) ? &buy_orders : &sell_orders;
        orders->erase(find(orders->begin(), orders->end(), savedOrder));
        order_map.erase(order_id);
        delete savedOrder;
        return true;
    }

    // Amend an existing order's price or quantity
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
        // If price changes → treat it as cancel + add.
        // If only quantity changes → update in place.

        const Order* savedOrder = order_map[order_id];
        if(savedOrder == nullptr) {
            return false;
        }
        if(new_price != savedOrder->price) {
            cancel_order(order_id);
            add_order(Order(order_id, savedOrder->is_buy, new_price, new_quantity, savedOrder->timestamp_ns));
            return true;
        } else {
            const_cast<Order*>(savedOrder)->quantity = new_quantity;
            return true;
        }
    }

    // Get a snapshot of top N bid and ask levels (aggregated quantities)
    void get_snapshot(size_t depth, vector<PriceLevel>& bids, vector<PriceLevel>& asks) const {
        for(const auto& order : buy_orders) {
            bids.push_back({order->price, order->quantity});
        }
        for(const auto& order : sell_orders) {
            asks.push_back({order->price, order->quantity});
        }
        sort(bids.begin(), bids.end(), [](const PriceLevel& a, const PriceLevel& b) {
            return a.price > b.price;
        });
        sort(asks.begin(), asks.end(), [](const PriceLevel& a, const PriceLevel& b) {
            return a.price < b.price;
        });
    }

    // Print current state of the order book
    void print_book(size_t depth = 10) const {
        vector<PriceLevel> bids;
        vector<PriceLevel> asks;

        get_snapshot(depth, bids, asks);

        cout << "┌───────────────────";
        cout << "────────────────────┐" << endl;

        cout << "│              ";
        cout << "ORDER BOOK";
        cout << "               │";
        cout << endl;

        cout << "├───────────────────┬";
        cout << "───────────────────┤" << endl;

        cout << "│        BID        │ ";
        cout << "       ASK        │" << endl;

        cout << "├───────────────────┼";
        cout << "───────────────────┤" << endl;

        // Calculate actual depth based on available data
        size_t actual_depth = min({depth, bids.size(), asks.size()});

        for (size_t i = 0; i < actual_depth; ++i) {
            double bid_price = bids[i].price;
            uint64_t bid_qty = bids[i].total_quantity;

            double ask_price = asks[i].price;
            uint64_t ask_qty = asks[i].total_quantity;

            cout << "│ ";
            cout << format_double(bid_price) << "  -  ";
            cout << format_int(bid_qty) << "   │ ";
            cout << format_double(ask_price) << "  -  ";
            cout << format_int(ask_qty) << "   │";
            cout << endl;
        }

        cout << "└───────────────────┴";
        cout << "───────────────────┘" << endl;
    }
    
};
