#pragma once

#include <iostream>
#include <vector>
#include <unordered_map>
#include <set>
#include <algorithm>
#include <chrono>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <memory>
#include <functional>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <set>
#include <unordered_map>
#include <vector>

using namespace std;

struct Order{
    uint64_t order_Id;
    bool is_buy;
    uint64_t quantity;
    uint64_t timestamp_ns;
    double price;
};

struct PriceLevel{
    uint64_t total_quantity;
    double price;
}

struct Bidding_Comparator{
    // this is buy the order or bids: high price first , then early timestamp, if not detault , early order_Id;
    bool operator()(const Order* left, const Order* right) const{
        if(left->price != right->price) return left->price > right->price;

        if(left->timestamp_ns != right->timestamp_ns) 
            return left->timestamp_ns < right->timestamp_ns;
        
        return left->order_Id < right->order_Id; 
    }
};

struct Asking_Comparator{
    // this is sell the order or asks: low price first , then early timestamp, if not detault , early order_Id;
    bool operator()(const Order* left, const Order* right) const{
        if(left->price != right->price) return left->price < right->price;

        if(left->timestamp_ns != right->timestamp_ns) 
            return left->timestamp_ns < right->timestamp_ns;
        
        return left->order_Id < right->order_Id; 
    }
};

class OrderBook{
    private:
        unordered_map<uint64_t, Order> orders_by_id;
        set<Order*, Bidding_Comparator> bids;
        set<Order*, Asking_Comparator> asks;
        uint64_t count_timestamp_ns =0;

        void match_orders();
    public:
        void add_order(const Order& order);
        bool cancel_order(uint64_t order_Id);
        bool modify_order(uint64_t order_Id, uint64_t new_quantity, double new_price);
        void get_snapshot(size_t max_levels, vector<PriceLevel> &out_bids, vector<PriceLevel> &out_asks) const;

        void print_order_book(size_t max_levels = 15) const;
}




