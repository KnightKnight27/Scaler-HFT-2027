#include <cstdint>
#include <vector>
#include <string>
#include <unordered_map>    
#include <iostream>
#include <map>
#include <deque>
#include <algorithm>
using namespace std;

struct Order {
    uint64_t order_id;     // Unique order identifier
    bool is_buy;           // true = buy, false = sell
    double price;          // Limit price
    uint64_t quantity;     // Remaining quantity
    uint64_t timestamp_ns; // Order entry timestamp in nanoseconds
};

struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

class OrderBook {
    unordered_map<uint64_t, Order*> order_lookup;
    map<double, std::deque<Order>, greater<double>> m_Bids;
    map<double, std::deque<Order>, less<double>> m_Asks;
public:
    // Insert a new order into the book
    void add_order(const Order& order){
        if (order_lookup.count(order.order_id)) return;
        if(order.is_buy){
            auto& book = m_Bids[order.price];
            book.push_back(order);
            order_lookup[order.order_id] = &book.back();
        } else {
            auto& book = m_Asks[order.price];
            book.push_back(order);
            order_lookup[order.order_id] = &book.back();
        }
        // match();
    }

    // Cancel an existing order by its ID
    bool cancel_order(uint64_t order_id){
        
        auto it = order_lookup.find(order_id);
        if (it == order_lookup.end()) return false;

        Order* order = it->second;

        if (order->is_buy) {
            auto level_it = m_Bids.find(order->price);
            if (level_it == m_Bids.end()) return false;
            auto& dq = level_it->second;
            dq.erase(remove_if(dq.begin(), dq.end(),
            [order_id](const Order& o) { return o.order_id == order_id; }), dq.end());

            if (dq.empty()) m_Bids.erase(level_it);
        } else {
            auto level_it = m_Asks.find(order->price);
            if (level_it == m_Asks.end()) return false;
            auto& dq = level_it->second;
            dq.erase(remove_if(dq.begin(), dq.end(),
            [order_id](const Order& o) { return o.order_id == order_id; }), dq.end());

            if (dq.empty()) m_Asks.erase(level_it);
        }

        order_lookup.erase(it);
        return true;
    }

    // Amend an existing order's price or quantity
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity){
        auto it = order_lookup.find(order_id);
        if (it == order_lookup.end()) return false;

        Order* old_order = it->second;
        bool is_buy = old_order->is_buy;
        uint64_t ts = old_order->timestamp_ns;

        if (old_order->price != new_price) {
            cancel_order(order_id);
            add_order({order_id, is_buy, new_price, new_quantity, ts});
        } else {
            old_order->quantity = new_quantity;
        }

        return true;
    }

    // Get a snapshot of top N bid and ask levels (aggregated quantities)
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const{
        bids.clear();
        asks.clear();

        size_t count = 0;
        for (const auto& entry : m_Bids) {
            if (count++ >= depth) break;
            double price = entry.first;
            const auto& dq = entry.second;

            uint64_t total_qty = 0;
            for (const auto& o : dq)
                total_qty += o.quantity;

            bids.push_back({price, total_qty});
        }


        count = 0;
        for (const auto& entry : m_Asks) {
            if (count++ >= depth) break;
            double price = entry.first;
            const auto& dq = entry.second;

            uint64_t total_qty = 0;
            for (const auto& o : dq)
                total_qty += o.quantity;

            asks.push_back({price, total_qty});
        }
    }

    // Print current state of the order book
    void print_book(size_t depth = 10) const {
        std::cout << "\n=== ORDER BOOK ===\n";

        std::cout << "Bids:\n";
        size_t count = 0;
        for (const auto& entry : m_Bids) {
            if (count++ >= depth) break;
            double price = entry.first;
            const auto& dq = entry.second;
            uint64_t total_qty = 0;
            for (const auto& o : dq) total_qty += o.quantity;
            std::cout << "Price: " << price << " , Total Qty: " << total_qty << "\n";
        }

        std::cout << "Asks:\n";
        count = 0;
        for (const auto& entry : m_Asks) {
            if (count++ >= depth) break;
            double price = entry.first;
            const auto& dq = entry.second;
            uint64_t total_qty = 0;
            for (const auto& o : dq) total_qty += o.quantity;
            std::cout << "Price: " << price << " , Total Qty: " << total_qty << "\n";
        }

        std::cout << "===================\n\n";
    }


    void match() {
        while (!m_Bids.empty() && !m_Asks.empty()) {
            auto& best_bid_level = m_Bids.begin()->second; 
            auto& best_ask_level = m_Asks.begin()->second; 

            Order& buy_order = best_bid_level.front();
            Order& sell_order = best_ask_level.front();

            
            if (buy_order.price < sell_order.price)
                break; 

            // print_book();
            uint64_t trade_qty = min(buy_order.quantity, sell_order.quantity);

            std::cout << "\nTrade executed: \n"
            << "Bid Order id : " << buy_order.order_id << endl
            << "Bid Price : " << buy_order.price << endl
            << "Ask Order id : " << sell_order.order_id << endl
            << "Ask Price : " << sell_order.price << endl
            << "Trade Price : " << sell_order.price << endl
            << "Quantity : " << trade_qty << "\n\n";

            buy_order.quantity -= trade_qty;
            sell_order.quantity -= trade_qty;

            if (buy_order.quantity == 0) {
                order_lookup.erase(buy_order.order_id);
                best_bid_level.pop_front();
            }

            if (sell_order.quantity == 0) {
                order_lookup.erase(sell_order.order_id);
                best_ask_level.pop_front();
            }

            if (best_bid_level.empty()) m_Bids.erase(m_Bids.begin());
            if (best_ask_level.empty()) m_Asks.erase(m_Asks.begin());
        }
    }

};

int main() {
    OrderBook order_book;

    cout << "=== Testing Order Book  ===\n";

    cout << "\nAdding buy orders...\n";
    order_book.add_order({1, true, 10, 50, 1000000100});
    order_book.add_order({2, true, 11, 25, 1000000105});
    order_book.add_order({3, true, 12, 80, 1000000110});
    order_book.add_order({4, true, 10, 60, 1000000120});

    cout << "\nAdding sell orders...\n";
    order_book.add_order({5, false, 12, 55, 1000000130});
    order_book.add_order({6, false, 15, 70, 1000000140});
    order_book.add_order({7, false, 8, 10, 1000000150});
    order_book.add_order({8, false, 20, 50, 1000000160});

    order_book.print_book(10);

    cout << "\nMatching orders...\n";
    order_book.match();
    order_book.print_book(10);

    bool amended = order_book.amend_order(2 , 11, 70);
    cout << (amended ? "Amend successful.\n" : "Amend failed.\n");
    // cout << "\n=== Book After Amend ===\n";
    // order_book.print_book(10);

    cout << "\nCanceling sell order 7...\n";
    bool canceled = order_book.cancel_order(7);
    cout << (canceled ? "Cancel successful.\n" : "Cancel failed.\n");
    // cout << "\n=== Book After Cancel ===\n";
    // order_book.print_book(10);

    cout << "\nAdding aggressive sell order (price 10, qty 60)...";
    order_book.add_order({10, false, 10, 110, 1000000170});

    order_book.match();

    order_book.print_book(10);

    cout << "\n=== Test Complete ===\n";

    return 0;
}

