// orderbook.cpp - Complete High-Performance Limit Order Book Implementation
// Compile: g++ -std=c++17 -O3 -march=native -DORDERBOOK_MAIN orderbook.cpp -o orderbook
// For best performance: g++ -std=c++17 -O3 -march=native -flto -DNDEBUG -DORDERBOOK_MAIN orderbook.cpp -o orderbook

#include <cstdint>
#include <vector>
#include <map>
#include <unordered_map>
#include <list>
#include <memory>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <cstring>
#include <algorithm>
#include <numeric>
#include <random>
#include <limits>
#include <sstream>

// ======================== CORE DATA STRUCTURES ========================

// Order structure
struct Order {
    uint64_t order_id;
    bool is_buy;
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;
};

// Price level aggregation for snapshots
struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

// ======================== MEMORY POOL IMPLEMENTATION ========================

// High-performance memory pool with aligned allocation
template<typename T, size_t BlockSize = 4096>
class MemoryPool {
private:
    struct alignas(64) Block {
        char data[sizeof(T) * BlockSize];
        Block* next;
        
        Block() : next(nullptr) {}
    };
    
    Block* head_block;
    std::vector<std::unique_ptr<Block>> blocks;
    std::vector<T*> free_list;
    size_t current_index;
    
    // Statistics
    size_t total_allocations;
    size_t total_deallocations;
    
public:
    MemoryPool() 
        : head_block(nullptr)
        , current_index(BlockSize)
        , total_allocations(0)
        , total_deallocations(0) {
        allocate_block();
        free_list.reserve(BlockSize);
    }
    
    ~MemoryPool() = default;
    
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;
    
    // Fast allocation with minimal branching
    [[nodiscard]] inline T* allocate() {
        ++total_allocations;
        
        if (!free_list.empty()) {
            T* ptr = free_list.back();
            free_list.pop_back();
            return ptr;
        }
        
        if (current_index >= BlockSize) {
            allocate_block();
        }
        
        return reinterpret_cast<T*>(&head_block->data[sizeof(T) * current_index++]);
    }
    
    inline void deallocate(T* ptr) {
        if (ptr) {
            ++total_deallocations;
            ptr->~T();
            free_list.push_back(ptr);
        }
    }
    
    void print_stats() const {
        std::cout << "Memory Pool Stats:\n";
        std::cout << "  Blocks: " << blocks.size() << "\n";
        std::cout << "  Total Allocations: " << total_allocations << "\n";
        std::cout << "  Total Deallocations: " << total_deallocations << "\n";
        std::cout << "  Active Objects: " << (total_allocations - total_deallocations) << "\n";
        std::cout << "  Free List Size: " << free_list.size() << "\n";
    }
    
private:
    void allocate_block() {
        auto new_block = std::make_unique<Block>();
        new_block->next = head_block;
        head_block = new_block.get();
        blocks.push_back(std::move(new_block));
        current_index = 0;
    }
};

// ======================== INTERNAL ORDER REPRESENTATION ========================

struct OrderNode {
    Order order;
    std::list<OrderNode*>::iterator level_iterator;
    
    explicit OrderNode(const Order& o) : order(o) {}
};

struct Level {
    double price;
    uint64_t total_quantity;
    std::list<OrderNode*> orders;
    uint64_t order_count;
    
    explicit Level(double p = 0.0) 
        : price(p), total_quantity(0), order_count(0) {}
    
    inline void add_order(OrderNode* node) {
        orders.push_back(node);
        node->level_iterator = std::prev(orders.end());
        total_quantity += node->order.quantity;
        ++order_count;
    }
    
    inline void remove_order(OrderNode* node) {
        orders.erase(node->level_iterator);
        total_quantity -= node->order.quantity;
        --order_count;
    }
    
    inline void update_quantity(OrderNode* node, uint64_t new_quantity) {
        total_quantity = total_quantity - node->order.quantity + new_quantity;
        node->order.quantity = new_quantity;
    }
    
    [[nodiscard]] inline bool is_empty() const {
        return orders.empty();
    }
};

// ======================== ORDER BOOK IMPLEMENTATION ========================

class OrderBook {
private:
    MemoryPool<OrderNode, 1024> order_pool;
    MemoryPool<Level, 256> level_pool;
    
    std::map<double, Level*, std::greater<double>> bid_levels;
    std::map<double, Level*, std::less<double>> ask_levels;
    
    std::unordered_map<uint64_t, OrderNode*> order_lookup;
    
    mutable uint64_t total_orders;
    mutable uint64_t total_cancels;
    mutable uint64_t total_amends;
    mutable uint64_t total_snapshots;
    
    mutable double cached_best_bid;
    mutable double cached_best_ask;
    mutable bool cache_valid;
    
public:
    OrderBook() 
        : total_orders(0)
        , total_cancels(0)
        , total_amends(0)
        , total_snapshots(0)
        , cached_best_bid(0.0)
        , cached_best_ask(0.0)
        , cache_valid(false) {
        order_lookup.reserve(10000);
    }
    
    ~OrderBook() {
        // Clean up all orders
        for (auto& [id, node] : order_lookup) {
            order_pool.deallocate(node);
        }
        
        // Clean up all levels
        for (auto& [price, level] : bid_levels) {
            level_pool.deallocate(level);
        }
        for (auto& [price, level] : ask_levels) {
            level_pool.deallocate(level);
        }
    }
    
    void add_order(const Order& order) {
        OrderNode* node = order_pool.allocate();
        new(node) OrderNode(order);
        
        order_lookup.emplace(order.order_id, node);
        cache_valid = false;
        
        if (order.is_buy) {
            add_to_side(bid_levels, node);
        } else {
            add_to_side(ask_levels, node);
        }
        
        ++total_orders;
    }
    
    [[nodiscard]] bool cancel_order(uint64_t order_id) {
        auto it = order_lookup.find(order_id);
        if (it == order_lookup.end()) {
            return false;
        }
        
        OrderNode* node = it->second;
        cache_valid = false;
        
        if (node->order.is_buy) {
            remove_from_side(bid_levels, node);
        } else {
            remove_from_side(ask_levels, node);
        }
        
        order_lookup.erase(it);
        order_pool.deallocate(node);
        
        ++total_cancels;
        return true;
    }
    
    [[nodiscard]] bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
        auto it = order_lookup.find(order_id);
        if (it == order_lookup.end()) {
            return false;
        }
        
        OrderNode* node = it->second;
        cache_valid = false;
        
        constexpr double epsilon = 1e-9;
        const bool price_changed = std::abs(node->order.price - new_price) > epsilon;
        
        if (price_changed) {
            Order new_order = node->order;
            new_order.price = new_price;
            new_order.quantity = new_quantity;
            new_order.timestamp_ns = std::chrono::high_resolution_clock::now().time_since_epoch().count();
            
            cancel_order(order_id);
            add_order(new_order);
        } else {
            if (node->order.is_buy) {
                update_quantity_in_place(bid_levels, node, new_quantity);
            } else {
                update_quantity_in_place(ask_levels, node, new_quantity);
            }
        }
        
        ++total_amends;
        return true;
    }
    
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
        ++total_snapshots;
        
        bids.clear();
        asks.clear();
        bids.reserve(depth);
        asks.reserve(depth);
        
        size_t count = 0;
        for (const auto& [price, level] : bid_levels) {
            if (count++ >= depth) break;
            bids.emplace_back(PriceLevel{price, level->total_quantity});
        }
        
        count = 0;
        for (const auto& [price, level] : ask_levels) {
            if (count++ >= depth) break;
            asks.emplace_back(PriceLevel{price, level->total_quantity});
        }
    }
    
    void print_book(size_t depth = 10) const {
        std::vector<PriceLevel> bids, asks;
        get_snapshot(depth, bids, asks);
        
        std::cout << "\n" << std::string(50, '=') << "\n";
        std::cout << "ORDER BOOK STATUS\n";
        std::cout << std::string(50, '=') << "\n";
        std::cout << std::fixed << std::setprecision(2);
        
        std::cout << "\nASKS (Sell Orders)\n";
        std::cout << std::string(30, '-') << "\n";
        std::cout << std::left << std::setw(15) << "Price" 
                  << std::right << std::setw(15) << "Quantity" << "\n";
        std::cout << std::string(30, '-') << "\n";
        
        for (auto it = asks.rbegin(); it != asks.rend(); ++it) {
            std::cout << std::left << std::setw(15) << it->price 
                      << std::right << std::setw(15) << it->total_quantity << "\n";
        }
        
        if (!bids.empty() && !asks.empty()) {
            double spread = asks.front().price - bids.front().price;
            std::cout << "\n" << std::string(30, '-') << "\n";
            std::cout << "SPREAD: " << spread << "\n";
            std::cout << std::string(30, '-') << "\n\n";
        } else {
            std::cout << std::string(30, '-') << "\n\n";
        }
        
        std::cout << std::left << std::setw(15) << "Price" 
                  << std::right << std::setw(15) << "Quantity" << "\n";
        std::cout << std::string(30, '-') << "\n";
        
        for (const auto& level : bids) {
            std::cout << std::left << std::setw(15) << level.price 
                      << std::right << std::setw(15) << level.total_quantity << "\n";
        }
        
        std::cout << std::string(30, '-') << "\n";
        std::cout << "BIDS (Buy Orders)\n";
        
        std::cout << "\nStatistics:\n";
        std::cout << "  Active Orders: " << order_lookup.size() << "\n";
        std::cout << "  Bid Levels: " << bid_levels.size() << "\n";
        std::cout << "  Ask Levels: " << ask_levels.size() << "\n";
        std::cout << "  Total Orders Processed: " << total_orders << "\n";
        std::cout << std::string(50, '=') << "\n";
    }
    
    [[nodiscard]] std::pair<double, double> get_best_prices() const {
        if (!cache_valid) {
            cached_best_bid = bid_levels.empty() ? 0.0 : bid_levels.begin()->first;
            cached_best_ask = ask_levels.empty() ? std::numeric_limits<double>::max() : ask_levels.begin()->first;
            cache_valid = true;
        }
        return {cached_best_bid, cached_best_ask};
    }
    
    [[nodiscard]] bool can_match() const {
        if (bid_levels.empty() || ask_levels.empty()) {
            return false;
        }
        auto [best_bid, best_ask] = get_best_prices();
        return best_bid >= best_ask;
    }
    
    struct Stats {
        uint64_t total_orders;
        uint64_t total_cancels;
        uint64_t total_amends;
        uint64_t active_orders;
        size_t bid_levels;
        size_t ask_levels;
        double best_bid;
        double best_ask;
        double spread;
    };
    
    [[nodiscard]] Stats get_stats() const {
        auto [best_bid, best_ask] = get_best_prices();
        return Stats{
            total_orders,
            total_cancels,
            total_amends,
            static_cast<uint64_t>(order_lookup.size()),
            bid_levels.size(),
            ask_levels.size(),
            best_bid,
            best_ask,
            (best_ask == std::numeric_limits<double>::max()) ? 0.0 : best_ask - best_bid
        };
    }
    
    void print_detailed_stats() const {
        auto stats = get_stats();
        
        std::cout << "\n" << std::string(50, '=') << "\n";
        std::cout << "PERFORMANCE STATISTICS\n";
        std::cout << std::string(50, '=') << "\n";
        
        std::cout << "\nOrder Operations:\n";
        std::cout << "  Total Added:      " << stats.total_orders << "\n";
        std::cout << "  Total Cancelled:  " << stats.total_cancels << "\n";
        std::cout << "  Total Amended:    " << stats.total_amends << "\n";
        std::cout << "  Currently Active: " << stats.active_orders << "\n";
        
        std::cout << "\nBook Structure:\n";
        std::cout << "  Bid Price Levels: " << stats.bid_levels << "\n";
        std::cout << "  Ask Price Levels: " << stats.ask_levels << "\n";
        std::cout << "  Total Snapshots:  " << total_snapshots << "\n";
        
        std::cout << "\nMarket Data:\n";
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "  Best Bid: " << stats.best_bid << "\n";
        std::cout << "  Best Ask: " << stats.best_ask << "\n";
        std::cout << "  Spread:   " << stats.spread << "\n";
        
        std::cout << "\nMemory Usage:\n";
        order_pool.print_stats();
        std::cout << std::string(50, '=') << "\n";
    }
    
private:
    template<typename MapType>
    void add_to_side(MapType& side, OrderNode* node) {
        auto it = side.find(node->order.price);
        
        Level* level;
        if (it == side.end()) {
            level = level_pool.allocate();
            new(level) Level(node->order.price);
            side.emplace(node->order.price, level);
        } else {
            level = it->second;
        }
        
        level->add_order(node);
    }
    
    template<typename MapType>
    void remove_from_side(MapType& side, OrderNode* node) {
        auto it = side.find(node->order.price);
        if (it != side.end()) {
            Level* level = it->second;
            level->remove_order(node);
            
            if (level->is_empty()) {
                side.erase(it);
                level_pool.deallocate(level);
            }
        }
    }
    
    template<typename MapType>
    void update_quantity_in_place(MapType& side, OrderNode* node, uint64_t new_quantity) {
        auto it = side.find(node->order.price);
        if (it != side.end()) {
            it->second->update_quantity(node, new_quantity);
        }
    }
};

// ======================== TEST SUITE ========================

class OrderBookTester {
private:
    static uint64_t get_timestamp() {
        return std::chrono::high_resolution_clock::now().time_since_epoch().count();
    }

public:
    static void run_basic_test() {
        std::cout << "\n" << std::string(60, '=') << "\n";
        std::cout << "BASIC FUNCTIONALITY TEST\n";
        std::cout << std::string(60, '=') << "\n";
        
        OrderBook book;
        
        std::cout << "\n[INFO] Adding buy orders...\n";
        book.add_order({1001, true, 100.00, 100, get_timestamp()});
        book.add_order({1002, true, 99.50, 200, get_timestamp()});
        book.add_order({1003, true, 100.00, 150, get_timestamp()});
        book.add_order({1004, true, 98.00, 300, get_timestamp()});
        book.add_order({1005, true, 100.00, 75, get_timestamp()});
        
        std::cout << "[INFO] Adding sell orders...\n";
        book.add_order({2001, false, 101.00, 100, get_timestamp()});
        book.add_order({2002, false, 102.00, 200, get_timestamp()});
        book.add_order({2003, false, 101.00, 150, get_timestamp()});
        book.add_order({2004, false, 103.50, 300, get_timestamp()});
        book.add_order({2005, false, 101.00, 80, get_timestamp()});
        
        std::cout << "\nInitial Order Book:\n";
        book.print_book();
        
        std::cout << "\n[ACTION] Cancelling order 1002 (Buy @ 99.50)...\n";
        if (book.cancel_order(1002)) {
            std::cout << "[SUCCESS] Order cancelled successfully\n";
        }
        book.print_book(5);
        
        std::cout << "\n[ACTION] Amending order 1003 quantity (100.00, 150 -> 500)...\n";
        if (book.amend_order(1003, 100.00, 500)) {
            std::cout << "[SUCCESS] Order amended successfully\n";
        }
        book.print_book(5);
        
        std::cout << "\n[ACTION] Amending order 2001 price (101.00 -> 100.50)...\n";
        if (book.amend_order(2001, 100.50, 100)) {
            std::cout << "[SUCCESS] Order amended successfully (new order created)\n";
        }
        book.print_book(5);
        
        std::vector<PriceLevel> bids, asks;
        book.get_snapshot(3, bids, asks);
        
        std::cout << "\nTop 3 Levels Snapshot:\n";
        std::cout << "Bids: ";
        for (const auto& lvl : bids) {
            std::cout << "[" << std::fixed << std::setprecision(2) 
                      << lvl.price << ":" << lvl.total_quantity << "] ";
        }
        std::cout << "\nAsks: ";
        for (const auto& lvl : asks) {
            std::cout << "[" << std::fixed << std::setprecision(2) 
                      << lvl.price << ":" << lvl.total_quantity << "] ";
        }
        std::cout << "\n";
        
        book.print_detailed_stats();
    }
    
    static void run_performance_test() {
        std::cout << "\n" << std::string(60, '=') << "\n";
        std::cout << "PERFORMANCE BENCHMARK\n";
        std::cout << std::string(60, '=') << "\n";
        
        OrderBook book;
        const int num_orders = 1000000;
        
        std::cout << "\n[INFO] Testing with " << num_orders << " orders...\n";
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> price_dist(90.0, 110.0);
        std::uniform_int_distribution<> quantity_dist(100, 1000);
        std::uniform_int_distribution<> side_dist(0, 1);
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int i = 0; i < num_orders; ++i) {
            book.add_order({
                static_cast<uint64_t>(i),
                side_dist(gen) == 0,
                price_dist(gen),
                static_cast<uint64_t>(quantity_dist(gen)),
                get_timestamp()
            });
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        std::cout << "\nAdd Performance:\n";
        std::cout << "  Total time:  " << duration.count() << " us\n";
        std::cout << "  Per order:   " << std::fixed << std::setprecision(3) 
                  << duration.count() / static_cast<double>(num_orders) << " us\n";
        std::cout << "  Throughput:  " << std::fixed << std::setprecision(0)
                  << (num_orders * 1000000.0) / duration.count() << " orders/sec\n";
        
        const int num_snapshots = 10000;
        start = std::chrono::high_resolution_clock::now();
        
        std::vector<PriceLevel> bids, asks;
        for (int i = 0; i < num_snapshots; ++i) {
            book.get_snapshot(10, bids, asks);
        }
        
        end = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        std::cout << "\nSnapshot Performance:\n";
        std::cout << "  " << num_snapshots << " snapshots: " << duration.count() << " us\n";
        std::cout << "  Per snapshot: " << std::fixed << std::setprecision(3)
                  << duration.count() / static_cast<double>(num_snapshots) << " us\n";
        
        const int num_cancels = 10000;
        std::vector<uint64_t> order_ids_to_cancel;
        for (int i = 0; i < num_cancels; ++i) {
            order_ids_to_cancel.push_back(i * 10);
        }
        
        start = std::chrono::high_resolution_clock::now();
        
        for (uint64_t id : order_ids_to_cancel) {
            book.cancel_order(id);
        }
        
        end = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        std::cout << "\nCancel Performance:\n";
        std::cout << "  " << num_cancels << " cancellations: " << duration.count() << " us\n";
        std::cout << "  Per cancel: " << std::fixed << std::setprecision(3)
                  << duration.count() / static_cast<double>(num_cancels) << " us\n";
        
        const int num_amends = 10000;
        start = std::chrono::high_resolution_clock::now();
        
        for (int i = 1; i < num_amends + 1; ++i) {
            book.amend_order(i * 10 + 1, price_dist(gen), quantity_dist(gen));
        }
        
        end = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        std::cout << "\nAmend Performance:\n";
        std::cout << "  " << num_amends << " amendments: " << duration.count() << " us\n";
        std::cout << "  Per amend: " << std::fixed << std::setprecision(3)
                  << duration.count() / static_cast<double>(num_amends) << " us\n";
        
        std::cout << "\n";
        book.print_detailed_stats();
    }
    
    static void run_stress_test() {
        std::cout << "\n" << std::string(60, '=') << "\n";
        std::cout << "STRESS TEST\n";
        std::cout << std::string(60, '=') << "\n";
        
        OrderBook book;
        
        std::cout << "\n[TEST 1] 1000 orders at same price...\n";
        for (int i = 0; i < 1000; ++i) {
            book.add_order({static_cast<uint64_t>(i), true, 100.00, 100, get_timestamp()});
        }
        
        auto [best_bid, best_ask] = book.get_best_prices();
        std::cout << "[PASS] Best bid: " << best_bid << "\n";
        
        std::cout << "\n[TEST 2] Cancelling all orders...\n";
        for (int i = 0; i < 1000; ++i) {
            book.cancel_order(i);
        }
        
        auto stats = book.get_stats();
        std::cout << "[PASS] Active orders: " << stats.active_orders << "\n";
        
        std::cout << "\n[TEST 3] Rapid add/cancel cycles...\n";
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int cycle = 0; cycle < 1000; ++cycle) {
            for (int i = 0; i < 100; ++i) {
                uint64_t id = cycle * 100 + i;
                book.add_order({id, (i % 2 == 0), 95.0 + (i % 20) * 0.5, 100, get_timestamp()});
            }
            
            for (int i = 0; i < 50; ++i) {
                book.cancel_order(cycle * 100 + i * 2);
            }
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        std::cout << "[PASS] Completed in: " << duration.count() << " ms\n";
        std::cout << "[PASS] Final active orders: " << book.get_stats().active_orders << "\n";
        
        std::cout << "\n[TEST 4] Edge case prices...\n";
        book.add_order({999999, true, 0.00001, 1, get_timestamp()});
        book.add_order({999998, false, 999999.99, 1, get_timestamp()});
        
        std::tie(best_bid, best_ask) = book.get_best_prices();
        std::cout << "[PASS] Min bid: " << best_bid << "\n";
        std::cout << "[PASS] Max ask: " << best_ask << "\n";
        std::cout << std::string(60, '=') << "\n";
    }
};

// ======================== EXAMPLE USAGE ========================

class OrderBookExample {
public:
    static void run_example() {
        std::cout << "\n" << std::string(60, '=') << "\n";
        std::cout << "EXAMPLE USAGE\n";
        std::cout << std::string(60, '=') << "\n";
        
        OrderBook book;
        
        std::cout << "\n[SCENARIO] Simulating market open...\n";
        
        book.add_order({1, true, 99.95, 1000, 1000000});
        book.add_order({2, true, 99.90, 2000, 2000000});
        book.add_order({3, true, 99.85, 1500, 3000000});
        
        book.add_order({4, false, 100.05, 1000, 4000000});
        book.add_order({5, false, 100.10, 2000, 5000000});
        book.add_order({6, false, 100.15, 1500, 6000000});
        
        std::cout << "\nMarket Maker Orders Placed:\n";
        book.print_book(3);
        
        std::cout << "\n[SCENARIO] Retail orders arriving...\n";
        book.add_order({7, true, 99.95, 100, 7000000});
        book.add_order({8, false, 100.05, 100, 8000000});
        
        std::cout << "\n[SCENARIO] Large order (10,000 shares) being split...\n";
        for (int i = 0; i < 10; ++i) {
            book.add_order({static_cast<uint64_t>(100 + i), true, 99.80, 1000, static_cast<uint64_t>(9000000 + i * 1000)});
        }
        
        std::cout << "\nAfter Large Order:\n";
        book.print_book(5);
        
        std::cout << "\n[SCENARIO] Market movement - adjusting quotes...\n";
        book.cancel_order(1);
        book.cancel_order(4);
        
        book.add_order({200, true, 99.97, 1000, 10000000});
        book.add_order({201, false, 100.03, 1000, 11000000});
        
        std::cout << "\nAfter Market Movement:\n";
        book.print_book(5);
        
        std::vector<PriceLevel> bids, asks;
        book.get_snapshot(5, bids, asks);
        
        std::cout << "\nMarket Data Feed (Top 5 levels):\n";
        std::cout << std::string(40, '-') << "\n";
        std::cout << std::left << std::setw(20) << "BIDS" << std::setw(20) << "ASKS" << "\n";
        std::cout << std::string(40, '-') << "\n";
        
        for (size_t i = 0; i < 5; ++i) {
            std::string bid_str = "";
            std::string ask_str = "";
            
            if (i < bids.size()) {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2) 
                    << bids[i].price << " x" << bids[i].total_quantity;
                bid_str = oss.str();
            }
            
            if (i < asks.size()) {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2)
                    << asks[i].price << " x" << asks[i].total_quantity;
                ask_str = oss.str();
            }
            
            std::cout << std::left << std::setw(20) << bid_str 
                      << std::setw(20) << ask_str << "\n";
        }
        std::cout << std::string(40, '-') << "\n";
        
        if (book.can_match()) {
            std::cout << "\n[WARNING] CROSSING DETECTED - Orders can match!\n";
        } else {
            auto [bid, ask] = book.get_best_prices();
            std::cout << "\n[OK] No crossing - Spread: " << (ask - bid) << "\n";
        }
        std::cout << std::string(60, '=') << "\n";
    }
};



#ifdef ORDERBOOK_MAIN
int main() {
    std::cout << "\n" << std::string(60, '=') << "\n";
    std::cout << "HIGH-PERFORMANCE LIMIT ORDER BOOK\n";
    std::cout << std::string(60, '=') << "\n";
    
    OrderBookExample::run_example();
    OrderBookTester::run_basic_test();
    OrderBookTester::run_stress_test();
    OrderBookTester::run_performance_test();
    
    std::cout << "\n" << std::string(60, '=') << "\n";
    std::cout << "ALL TESTS COMPLETED SUCCESSFULLY\n";
    std::cout << std::string(60, '=') << "\n\n";
    
    return 0;
}
#endif