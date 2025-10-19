#include <cstdint>
#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <memory>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <set>

struct Order {
    uint64_t order_id;
    bool is_buy;  // true for buy, false for sell
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;
};

struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

struct BuyOrderComparator {
    bool operator()(const Order* left, const Order* right) const {
        if (left->price != right->price) {
            return left->price > right->price;  // higher price first
        }
        return left->timestamp_ns < right->timestamp_ns;  // earlier time first
    }
};

struct SellOrderComparator {
    bool operator()(const Order* left, const Order* right) const {
        if (left->price != right->price) {
            return left->price < right->price;  // lower price first
        }
        return left->timestamp_ns < right->timestamp_ns;
    }
};

class OrderBook {
private:
    std::unordered_map<uint64_t, Order> order_storage;  // for quick lookup
    std::set<Order*, BuyOrderComparator> buy_orders;
    std::set<Order*, SellOrderComparator> sell_orders;
    uint64_t total_trades;
    uint64_t total_volume;

    uint64_t get_current_timestamp() const {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch()).count();
    }

    void execute_trade(Order* buy_order, Order* sell_order) {
        uint64_t trade_quantity = std::min(buy_order->quantity, sell_order->quantity);
        
        std::cout << "Trade: " << buy_order->order_id << " @ " << buy_order->price 
                  << " vs " << sell_order->order_id << " @ " << sell_order->price 
                  << " qty " << trade_quantity << std::endl;
        
        total_trades++;
        total_volume += trade_quantity;
        
        buy_order->quantity -= trade_quantity;
        sell_order->quantity -= trade_quantity;
        
        // remove fully filled orders
        if (buy_order->quantity == 0) {
            buy_orders.erase(buy_order);
            order_storage.erase(buy_order->order_id);
        }
        
        if (sell_order->quantity == 0) {
            sell_orders.erase(sell_order);
            order_storage.erase(sell_order->order_id);
        }
    }

    void process_matching() {
        while (!buy_orders.empty() && !sell_orders.empty()) {
            auto best_buy = buy_orders.begin();
            auto best_sell = sell_orders.begin();
            
            Order* buy_order = *best_buy;
            Order* sell_order = *best_sell;
            
            if (buy_order->price >= sell_order->price) {  // can match
                execute_trade(buy_order, sell_order);
            } else {
                break;  // no more matches
            }
        }
    }

public:
    OrderBook() : total_trades(0), total_volume(0) {}

    void add_order(const Order& order) {
        Order order_with_timestamp = order;
        if (order_with_timestamp.timestamp_ns == 0) {
            order_with_timestamp.timestamp_ns = get_current_timestamp();  // add timestamp if missing
        }
        
        order_storage[order.order_id] = order_with_timestamp;
        
        if (order_with_timestamp.is_buy) {
            buy_orders.insert(&order_storage[order.order_id]);
        } else {
            sell_orders.insert(&order_storage[order.order_id]);
        }
        
        process_matching();  // try to match
    }

    bool cancel_order(uint64_t order_id) {
        auto it = order_storage.find(order_id);
        if (it == order_storage.end()) {
            return false;  // not found
        }
        
        Order* order_ptr = &it->second;
        
        if (order_ptr->is_buy) {
            buy_orders.erase(order_ptr);
        } else {
            sell_orders.erase(order_ptr);
        }
        
        order_storage.erase(it);
        return true;
    }

    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
        auto it = order_storage.find(order_id);
        if (it == order_storage.end()) {
            return false;  // order not found
        }
        
        Order* order_ptr = &it->second;
        
        // remove from current position
        if (order_ptr->is_buy) {
            buy_orders.erase(order_ptr);
        } else {
            sell_orders.erase(order_ptr);
        }
        
        order_ptr->price = new_price;
        order_ptr->quantity = new_quantity;
        
        // re-insert with new values
        if (order_ptr->is_buy) {
            buy_orders.insert(order_ptr);
        } else {
            sell_orders.insert(order_ptr);
        }
        
        process_matching();
        return true;
    }

    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
        bids.clear();
        asks.clear();
        
        std::map<double, uint64_t> bid_levels;
        size_t bid_count = 0;
        
        for (auto it = buy_orders.begin(); it != buy_orders.end() && bid_count < depth; ++it) {
            const Order* order = *it;
            bid_levels[order->price] += order->quantity;
            bid_count++;
        }
        
        for (auto it = bid_levels.rbegin(); it != bid_levels.rend(); ++it) {
            bids.push_back({it->first, it->second});
        }
        
        std::map<double, uint64_t> ask_levels;
        size_t ask_count = 0;
        
        for (auto it = sell_orders.begin(); it != sell_orders.end() && ask_count < depth; ++it) {
            const Order* order = *it;
            ask_levels[order->price] += order->quantity;
            ask_count++;
        }
        
        for (const auto& level : ask_levels) {
            asks.push_back({level.first, level.second});
        }
    }

    void print_book(size_t depth = 10) const {
        std::cout << "\nOrder Book:" << std::endl;
        
        std::cout << "Asks:" << std::endl;
        size_t ask_count = 0;
        for (auto it = sell_orders.begin(); it != sell_orders.end() && ask_count < depth; ++it) {
            const Order* order = *it;
            std::cout << "  " << order->order_id << " @ " << order->price 
                      << " qty " << order->quantity << std::endl;
            ask_count++;
        }
        
        std::cout << "Bids:" << std::endl;
        size_t bid_count = 0;
        for (auto it = buy_orders.begin(); it != buy_orders.end() && bid_count < depth; ++it) {
            const Order* order = *it;
            std::cout << "  " << order->order_id << " @ " << order->price 
                      << " qty " << order->quantity << std::endl;
            bid_count++;
        }
        
        std::cout << "Trades: " << total_trades << ", Volume: " << total_volume << std::endl;
    }

    void print_order(uint64_t order_id) const {
        auto it = order_storage.find(order_id);
        if (it == order_storage.end()) {
            std::cout << "Order " << order_id << " not found" << std::endl;
            return;
        }
        
        const Order& order = it->second;
        std::cout << "Order " << order_id << ": " 
                  << (order.is_buy ? "BUY" : "SELL") 
                  << " " << order.quantity << " @ " << order.price << std::endl;
    }

    void get_statistics(uint64_t& trades, uint64_t& volume, size_t& active_orders) const {
        trades = total_trades;
        volume = total_volume;
        active_orders = order_storage.size();
    }
};

void test_performance() {
    OrderBook book;
    
    auto start = std::chrono::high_resolution_clock::now();
    
    // add some orders
    for (int i = 0; i < 25000; i++) {
        Order o;
        o.order_id = i;
        o.is_buy = (i % 3 == 0);  // mix of buy/sell
        o.price = 99.5 + (i % 50) * 0.02;  
        o.quantity = 25 + (i % 150); 
        o.timestamp_ns = 0;
        book.add_order(o);
    }
    
    auto mid = std::chrono::high_resolution_clock::now();
    
    // cancel some orders
    for (int i = 0; i < 5000; i++) {
        book.cancel_order(i * 5);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    
    auto add_time = std::chrono::duration_cast<std::chrono::microseconds>(mid - start);
    auto cancel_time = std::chrono::duration_cast<std::chrono::microseconds>(end - mid);
    
    std::cout << "Added 25000 orders in " << add_time.count() << " us" << std::endl;
    std::cout << "Cancelled 5000 orders in " << cancel_time.count() << " us" << std::endl;
    
    uint64_t trades, volume;
    size_t active_orders;
    book.get_statistics(trades, volume, active_orders);
    std::cout << "Trades: " << trades << ", Volume: " << volume 
              << ", Orders: " << active_orders << std::endl;
}

int main() {
    OrderBook book;
    
    std::cout << "Testing order book" << std::endl;
    
    // add some buy orders
    Order b1 = {1, true, 10.5, 50, 1000};
    Order b2 = {2, true, 10.8, 75, 1001};
    Order b3 = {3, true, 10.2, 30, 1002};
    
    book.add_order(b1);
    book.add_order(b2);
    book.add_order(b3);
    
    book.print_book(4);
    
    // add some sell orders
    Order s1 = {4, false, 11.2, 40, 1003};
    Order s2 = {5, false, 11.5, 60, 1004};
    Order s3 = {6, false, 10.9, 25, 1005};
    
    book.add_order(s1);
    book.add_order(s2);
    book.add_order(s3);
    
    book.print_book(6);
    
    // test snapshot
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(2, bids, asks);
    
    std::cout << "Bids:" << std::endl;
    for (const auto& bid : bids) {
        std::cout << "  " << bid.price << " @ " << bid.total_quantity << std::endl;
    }
    
    std::cout << "Asks:" << std::endl;
    for (const auto& ask : asks) {
        std::cout << "  " << ask.price << " @ " << ask.total_quantity << std::endl;
    }
    
    // testing matching
    Order aggressive = {7, false, 10.3, 20, 1006};
    book.add_order(aggressive);
    book.print_book(6);
    
    // testing cancel
    bool ok = book.cancel_order(1);
    std::cout << "Cancel 1: " << (ok ? "OK" : "FAILED") << std::endl;
    
    ok = book.cancel_order(99);
    std::cout << "Cancel 99: " << (ok ? "OK" : "FAILED") << std::endl;
    
    book.print_book(6);
    
    // testing amend
    ok = book.amend_order(2, 10.1, 100);
    std::cout << "Amend 2: " << (ok ? "OK" : "FAILED") << std::endl;
    
    book.print_book(6);
    
    Order big_buy = {8, true, 12.0, 200, 1007};
    book.add_order(big_buy);
    book.print_book(6);
    
    book.print_order(2);
    book.print_order(99);
    
    test_performance();
    
    std::cout << "Done" << std::endl;
    
    return 0;
}
