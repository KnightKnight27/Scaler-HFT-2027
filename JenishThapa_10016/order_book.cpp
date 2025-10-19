#include <iostream>
#include <cstdint>
#include <vector>
#include <string>
#include <map>
#include <unordered_map>
#include <memory>
#include <stdexcept>
#include <iomanip>
#include <algorithm>
#include <chrono>

// Forward declarations
struct OrderEntry;
struct PriceLevelNode;

// Represents a single order in the system.
struct Order {
    uint64_t order_id;
    bool is_buy;
    double price;
    uint64_t quantity;
    uint64_t timestamp_ns;
};

// Represents an aggregated price level for snapshots.
struct PriceLevel {
    double price;
    uint64_t total_quantity;
};

// Internal representation of an order within a price level's linked list.
struct OrderEntry {
    Order order;
    OrderEntry* prev = nullptr;
    OrderEntry* next = nullptr;
    PriceLevelNode* parent_level = nullptr;
};

// Represents a single price level in the order book, containing a list of orders.
struct PriceLevelNode {
    double price;
    uint64_t total_quantity = 0;
    OrderEntry* head = nullptr;
    OrderEntry* tail = nullptr;

    explicit PriceLevelNode(double p) : price(p) {}
};

// A simple memory pool for OrderEntry objects to reduce heap allocation overhead.
class OrderEntryPool {
private:
    std::vector<std::unique_ptr<OrderEntry[]>> pools_;
    OrderEntry* free_list_head_ = nullptr;
    size_t pool_size_;
    size_t allocated_count_ = 0;

public:
    explicit OrderEntryPool(size_t pool_size = 100000) : pool_size_(pool_size) {
        add_pool();
    }

    OrderEntry* get() {
        if (!free_list_head_) {
            add_pool();
        }
        OrderEntry* entry = free_list_head_;
        free_list_head_ = free_list_head_->next;
        allocated_count_++;
        return entry;
    }

    void release(OrderEntry* entry) {
        entry->next = free_list_head_;
        free_list_head_ = entry;
        allocated_count_--;
    }

    size_t get_allocated_count() const {
        return allocated_count_;
    }

private:
    void add_pool() {
        auto new_pool = std::make_unique<OrderEntry[]>(pool_size_);
        pools_.push_back(std::move(new_pool));
        
        OrderEntry* current_pool_ptr = pools_.back().get();
        for (size_t i = 0; i < pool_size_ - 1; ++i) {
            current_pool_ptr[i].next = &current_pool_ptr[i+1];
        }
        current_pool_ptr[pool_size_ - 1].next = free_list_head_;
        free_list_head_ = current_pool_ptr;
    }
};

class OrderBook {
public:
    // Constructor with an optional flag to enable the matching engine.
    explicit OrderBook(bool enable_matching = true) : enable_matching_(enable_matching) {}

    // Destructor to clean up dynamically allocated PriceLevelNodes.
    ~OrderBook() {
        for (auto& [price, level] : bids_) {
            delete level;
        }
        for (auto& [price, level] : asks_) {
            delete level;
        }
    }

    // Insert a new order into the book.
    void add_order(const Order& order);

    // Cancel an existing order by its ID.
    bool cancel_order(uint64_t order_id);

    // Amend an existing order's price or quantity.
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);

    // Get a snapshot of top N bid and ask levels.
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const;

    // Print current state of the order book up to a given depth.
    void print_book(size_t depth = 10) const;

private:
    // Core data structures for the order book
    std::map<double, PriceLevelNode*, std::greater<double>> bids_; // Bids sorted high to low
    std::map<double, PriceLevelNode*> asks_;                     // Asks sorted low to high
    std::unordered_map<uint64_t, OrderEntry*> order_lookup_;     // O(1) order lookup
    OrderEntryPool order_pool_;                                  // Memory pool for orders
    bool enable_matching_;

    // Helper methods for internal logic
    void insert_order_into_level(OrderEntry* entry, PriceLevelNode* level);
    void remove_order_from_level(OrderEntry* entry);
    void execute_trades();
    
    // Template helper to find or create a price level
    template<typename T>
    PriceLevelNode* find_or_create_level(double price, T& side_map);
};

// --- Implementation of OrderBook methods ---

void OrderBook::add_order(const Order& order) {
    if (order_lookup_.count(order.order_id)) {
        // Reject order with duplicate ID
        return;
    }
    
    // Get a new OrderEntry from the memory pool
    OrderEntry* new_entry = order_pool_.get();
    new_entry->order = order;

    if (order.is_buy) {
        PriceLevelNode* level = find_or_create_level(order.price, bids_);
        insert_order_into_level(new_entry, level);
    } else {
        PriceLevelNode* level = find_or_create_level(order.price, asks_);
        insert_order_into_level(new_entry, level);
    }

    order_lookup_[order.order_id] = new_entry;
    
    // If matching is enabled, try to execute trades
    if (enable_matching_) {
        execute_trades();
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = order_lookup_.find(order_id);
    if (it == order_lookup_.end()) {
        return false; // Order not found
    }

    OrderEntry* entry_to_cancel = it->second;
    PriceLevelNode* level = entry_to_cancel->parent_level; // FIX: Get the parent level before removing the entry

    remove_order_from_level(entry_to_cancel);

    // Clean up empty price levels
    if (level->total_quantity == 0) {
        if (entry_to_cancel->order.is_buy) {
            bids_.erase(level->price);
        } else {
            asks_.erase(level->price);
        }
        delete level;
    }

    order_lookup_.erase(it);
    order_pool_.release(entry_to_cancel); // Return the entry to the pool
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto it = order_lookup_.find(order_id);
    if (it == order_lookup_.end()) {
        return false; // Order not found
    }

    OrderEntry* entry_to_amend = it->second;
    const Order& old_order = entry_to_amend->order;

    // If price is different, it's a cancel + add operation to maintain priority.
    if (old_order.price != new_price) {
        Order new_order = old_order;
        new_order.price = new_price;
        new_order.quantity = new_quantity;
        // Keep original timestamp to maintain time priority if it moves to a level with other orders.
        // Or update it to current time if business logic requires losing priority.
        new_order.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        cancel_order(order_id);
        add_order(new_order);
    } else { // Only quantity changed, update in-place
        int64_t quantity_delta = new_quantity - old_order.quantity;
        entry_to_amend->order.quantity = new_quantity;
        entry_to_amend->parent_level->total_quantity += quantity_delta;
    }

    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();
    bids.reserve(depth);
    asks.reserve(depth);

    auto bid_it = bids_.begin();
    for (size_t i = 0; i < depth && bid_it != bids_.end(); ++i, ++bid_it) {
        bids.push_back({bid_it->first, bid_it->second->total_quantity});
    }

    auto ask_it = asks_.begin();
    for (size_t i = 0; i < depth && ask_it != asks_.end(); ++i, ++ask_it) {
        asks.push_back({ask_it->first, ask_it->second->total_quantity});
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    std::cout << "--------------------------------------------------\n";
    std::cout << "                   ORDER BOOK                     \n";
    std::cout << "--------------------------------------------------\n";
    std::cout << std::setw(20) << "BIDS" << " | " << std::setw(20) << "ASKS" << "\n";
    std::cout << std::setw(10) << "QTY" << std::setw(10) << "PRICE" 
              << " | " << std::setw(10) << "PRICE" << std::setw(10) << "QTY" << "\n";
    std::cout << "---------------------|--------------------------\n";

    size_t max_rows = std::max(bids.size(), asks.size());
    for (size_t i = 0; i < max_rows; ++i) {
        // Print Bid side
        if (i < bids.size()) {
            std::cout << std::setw(10) << bids[i].total_quantity 
                      << std::setw(10) << std::fixed << std::setprecision(2) << bids[i].price;
        } else {
            std::cout << std::setw(20) << " ";
        }

        std::cout << " | ";

        // Print Ask side
        if (i < asks.size()) {
            std::cout << std::setw(10) << std::fixed << std::setprecision(2) << asks[i].price 
                      << std::setw(10) << asks[i].total_quantity;
        } else {
            std::cout << std::setw(20) << " ";
        }
        std::cout << "\n";
    }
    std::cout << "--------------------------------------------------\n";
}

// --- Helper methods implementation ---

void OrderBook::insert_order_into_level(OrderEntry* entry, PriceLevelNode* level) {
    if (!level->head) { // Level is empty
        level->head = level->tail = entry;
    } else { // Append to the end (FIFO)
        level->tail->next = entry;
        entry->prev = level->tail;
        level->tail = entry;
    }
    level->total_quantity += entry->order.quantity;
    entry->parent_level = level;
}

void OrderBook::remove_order_from_level(OrderEntry* entry) {
    PriceLevelNode* level = entry->parent_level;
    level->total_quantity -= entry->order.quantity;

    if (entry->prev) {
        entry->prev->next = entry->next;
    } else { // It's the head
        level->head = entry->next;
    }

    if (entry->next) {
        entry->next->prev = entry->prev;
    } else { // It's the tail
        level->tail = entry->prev;
    }
    
    // Reset pointers to be clean
    entry->prev = nullptr;
    entry->next = nullptr;
    entry->parent_level = nullptr;
}


template<typename T>
PriceLevelNode* OrderBook::find_or_create_level(double price, T& side_map) {
    auto it = side_map.find(price);
    if (it != side_map.end()) {
        return it->second;
    } else {
        PriceLevelNode* new_level = new PriceLevelNode(price);
        side_map[price] = new_level;
        return new_level;
    }
}

void OrderBook::execute_trades() {
    while (!bids_.empty() && !asks_.empty()) {
        auto best_bid_it = bids_.begin();
        auto best_ask_it = asks_.begin();

        double best_bid_price = best_bid_it->first;
        double best_ask_price = best_ask_it->first;

        if (best_bid_price < best_ask_price) {
            break; // No more crossing orders
        }

        PriceLevelNode* bid_level = best_bid_it->second;
        PriceLevelNode* ask_level = best_ask_it->second;

        OrderEntry* bid_order_entry = bid_level->head;
        OrderEntry* ask_order_entry = ask_level->head;

        uint64_t trade_quantity = std::min(bid_order_entry->order.quantity, ask_order_entry->order.quantity);

        std::cout << "[TRADE EXECUTED] Price: " << best_bid_price 
                  << ", Quantity: " << trade_quantity << "\n";

        bid_order_entry->order.quantity -= trade_quantity;
        ask_order_entry->order.quantity -= trade_quantity;
        
        bid_level->total_quantity -= trade_quantity;
        ask_level->total_quantity -= trade_quantity;

        if (bid_order_entry->order.quantity == 0) {
            cancel_order(bid_order_entry->order.order_id);
        }
        if (ask_order_entry->order.quantity == 0) {
            cancel_order(ask_order_entry->order.order_id);
        }
    }
}

