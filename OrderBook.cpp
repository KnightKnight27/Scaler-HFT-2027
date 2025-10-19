#include <map>
#include <unordered_map>
#include <vector>
#include <memory>
#include <iostream>
#include <algorithm>
#include <deque>
#include <cstdint>

struct Order{
    uint64_t order_id;     // Unique order identifier
    bool is_buy;           // true = buy, false = sell
    double price;          // Limit price
    uint64_t quantity;     // Remaining quantity
    uint64_t timestamp_ns; // Order entry timestamp in nanoseconds
};
struct PriceLevel{
    double price;
    uint64_t quantity;
};

class OrderBook {
public:
    std::unordered_map<uint64_t, Order*> order_lookup;
    std::vector<PriceLevel> bids;
    std::vector<PriceLevel> asks;   
    // Insert a new order into the book
    void add_order(const Order& order) {
        order_lookup[order.order_id] = new Order(order);
        
        if(order.is_buy) {
            // Look for existing price level
            for(auto& bid : bids) {
                if(bid.price == order.price) {
                    bid.quantity += order.quantity;
                    return;
                }
            }
            // Create new price level
            bids.push_back({order.price, order.quantity});
            // Sort bids in descending order
            std::sort(bids.begin(), bids.end(), 
                     [](const PriceLevel& a, const PriceLevel& b) { 
                         return a.price > b.price; 
                     });
        } else {
            // Look for existing price level
            for(auto& ask : asks) {
                if(ask.price == order.price) {
                    ask.quantity += order.quantity;
                    return;
                }
            }
            // Create new price level
            asks.push_back({order.price, order.quantity});
            // Sort asks in ascending order
            std::sort(asks.begin(), asks.end(), 
                     [](const PriceLevel& a, const PriceLevel& b) { 
                         return a.price < b.price; 
                     });
        }
    }

    // Cancel an existing order by its ID
    bool cancel_order(uint64_t order_id){
        if(order_lookup.find(order_id) == order_lookup.end()){
            return false;
        }
        Order& order = *order_lookup[order_id];
        //Remove the order from the total quantity of the price level
        if(order.is_buy){
            for(auto it = bids.begin(); it != bids.end(); ++it){
                if(it->price == order.price){
                    it->quantity -= order.quantity;
                    if(it->quantity == 0){
                        bids.erase(it);
                    }
                    return true;
                }
            }
        }
        else{
            for(auto it = asks.begin(); it != asks.end(); ++it){
                if(it->price == order.price){
                    it->quantity -= order.quantity;
                    if(it->quantity == 0){
                        asks.erase(it);
                    }
                    return true;
                }
            }
        }
        return false;
    }

    // Amend an existing order's price or quantity
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity){
        if(order_lookup.find(order_id) == order_lookup.end()){
            return false;
        }
        Order* order = order_lookup[order_id];
        if(order->price != new_price){
            //If the price is changed, cancel the old order and add the new order
            cancel_order(order_id);
            order->price = new_price;
            order->quantity = new_quantity;
            add_order(*order);
            return true;
        }
        else{
            //If the quantity is changed, update the quantity
            order->quantity = new_quantity;
            return true;
        }
        return false;
    }

    // Get a snapshot of top N bid and ask levels (aggregated quantities)
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const{
        bids.clear();
        asks.clear();
        for(auto& bid : this->bids){
            bids.push_back(bid);
            if(bids.size() == depth){
                break;
            }
        }
        for(auto& ask : this->asks){
            asks.push_back(ask);
            if(asks.size() == depth){
                break;
            }
        }
    }

    // Print current state of the order book
    void print_book(size_t depth = 10) const{
        std::cout << "Order Book Snapshot:" << std::endl;
        std::cout << "Bids:" << std::endl;
        for(auto& bid : bids){
            std::cout << "Price: " << bid.price << ", Quantity: " << bid.quantity << std::endl;
        }
        std::cout << "Asks:" << std::endl;
        for(auto& ask : asks){
            std::cout << "Price: " << ask.price << ", Quantity: " << ask.quantity << std::endl;
        }
    }

    // Match orders with crossing prices
    void match_orders() {
        while (!bids.empty() && !asks.empty() && bids.front().price >= asks.front().price) {
            PriceLevel &top_bid = bids.front();
            PriceLevel &top_ask = asks.front();
            uint64_t matched_quantity = std::min(top_bid.quantity, top_ask.quantity);
            
            // Print match information
            std::cout << "Matched: " << matched_quantity << " @ " << top_ask.price 
                     << " (bid " << top_bid.price << " x ask " << top_ask.price << ")" << std::endl;
            
            // Decrease quantities from the price levels
            top_bid.quantity -= matched_quantity;
            top_ask.quantity -= matched_quantity;
            
            // Remove empty price levels
            if (top_bid.quantity == 0) {
                bids.erase(bids.begin());
            }
            if (!asks.empty() && top_ask.quantity == 0) {
                asks.erase(asks.begin());
            }
        }
    }
};

int main() {
    OrderBook order_book;
    
    std::cout << "Adding initial orders..." << std::endl;
    // Add some test orders
    order_book.add_order({1, true, 100.5, 10, 1000000});   // Buy 10 @ 100.5
    order_book.add_order({2, false, 101.0, 5, 1000001});   // Sell 5 @ 101.0
    order_book.add_order({3, true, 100.5, 15, 1000002});   // Buy 15 @ 100.5
    order_book.add_order({4, false, 100.8, 20, 1000003});  // Sell 20 @ 100.8
    
    std::cout << "\nInitial Order Book:" << std::endl;
    order_book.print_book();
    
    std::cout << "\nAmending order 3 (price: 100.5 -> 101.2, quantity: 15 -> 25)" << std::endl;
    order_book.amend_order(3, 101.2, 25);
    order_book.print_book();
    
    std::cout << "\nCancelling order 2" << std::endl;
    order_book.cancel_order(2);
    order_book.print_book();
    
    std::cout << "\nAdding crossing orders..." << std::endl;
    order_book.add_order({5, true, 102.0, 30, 1000004});   // Buy 30 @ 102.0
    order_book.add_order({6, false, 101.5, 10, 1000005});  // Sell 10 @ 101.5
    order_book.print_book();
    
    std::cout << "\nMatching orders..." << std::endl;
    order_book.match_orders();
    order_book.print_book();
    
    return 0;
}
