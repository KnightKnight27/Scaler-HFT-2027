// order_book.cpp
// C++17 implementation of an in-memory Limit Order Book.

#include <cstdint>
#include <vector>
#include <string>
#include <iostream>
#include <map>
#include <list>
#include <unordered_map>
#include <iomanip>

// Public data model requested by the assignment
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

// Internal price level representation (keeps a list of orders to enforce FIFO)
struct Level {
    double price;
    uint64_t total_quantity = 0;
    std::list<Order> orders; // FIFO queue at this price
};

class OrderBook {
public:
    OrderBook() = default;

    // Insert a new order into the book
    void add_order(const Order& order);

    // Cancel an existing order by its ID
    bool cancel_order(uint64_t order_id);

    // Amend an existing order's price or quantity
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);

    // Get a snapshot of top N bid and ask levels (aggregated quantities)
    void get_snapshot(size_t depth, std::vector<PriceLevel>& bids_out, std::vector<PriceLevel>& asks_out) const;

    // Print current state of the order book
    void print_book(size_t depth = 10) const;

    // Expose lookup (as requested in the assignment)
    std::unordered_map<uint64_t, Order*> order_lookup;

private:
    // Bids: highest price first
    std::map<double, Level, std::greater<>> bids;

    // Asks: lowest price first
    std::map<double, Level> asks;

    // Internal helper map to quickly erase the order from the list: order_id -> iterator
    std::unordered_map<uint64_t, std::list<Order>::iterator> order_iterator_lookup;

    // Helpers
    Level* find_level_map(bool is_buy, double price);
    std::map<double, Level, std::greater<>>::iterator find_bid_level(double price);
    std::map<double, Level>::iterator find_ask_level(double price);
};


// ---------- Implementation ----------

Level* OrderBook::find_level_map(bool is_buy, double price) {
    if (is_buy) {
        auto it = bids.find(price);
        if (it == bids.end()) return nullptr;
        return &it->second;
    } else {
        auto it = asks.find(price);
        if (it == asks.end()) return nullptr;
        return &it->second;
    }
}

std::map<double, Level, std::greater<>>::iterator OrderBook::find_bid_level(double price) {
    return bids.find(price);
}
std::map<double, Level>::iterator OrderBook::find_ask_level(double price) {
    return asks.find(price);
}

void OrderBook::add_order(const Order& order) {
    // find or create level
    Level* lvl = find_level_map(order.is_buy, order.price);
    if (!lvl) {
        if (order.is_buy) {
            auto [it, inserted] = bids.try_emplace(order.price, Level{order.price, 0, {}});
            lvl = &it->second;
        } else {
            auto [it, inserted] = asks.try_emplace(order.price, Level{order.price, 0, {}});
            lvl = &it->second;
        }
    }

    // append order to FIFO list
    lvl->orders.push_back(order);
    auto it = std::prev(lvl->orders.end()); // iterator to the newly pushed order

    // update totals
    lvl->total_quantity += order.quantity;

    // update lookup maps
    order_lookup[order.order_id] = &(*it);
    order_iterator_lookup[order.order_id] = it;
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto look = order_lookup.find(order_id);
    if (look == order_lookup.end()) return false;

    // pointer to the order object inside the price level list
    Order* ord_ptr = look->second;

    // find iterator in our iterator lookup
    auto it_iter = order_iterator_lookup.find(order_id);
    if (it_iter == order_iterator_lookup.end()) {
        // inconsistent state (shouldn't happen), but handle gracefully
        order_lookup.erase(order_id);
        return false;
    }
    auto list_it = it_iter->second;

    // find the price level
    double price = ord_ptr->price;
    bool is_buy = ord_ptr->is_buy;

    if (is_buy) {
        auto lvl_it = bids.find(price);
        if (lvl_it == bids.end()) {
            // inconsistent state
            order_lookup.erase(order_id);
            order_iterator_lookup.erase(order_id);
            return false;
        }
        Level& lvl = lvl_it->second;
        // subtract quantity
        if (lvl.total_quantity >= list_it->quantity) lvl.total_quantity -= list_it->quantity;
        else lvl.total_quantity = 0; // safety
        // erase order from list
        lvl.orders.erase(list_it);

        // remove price level if empty
        if (lvl.orders.empty()) bids.erase(lvl_it);
    } else {
        auto lvl_it = asks.find(price);
        if (lvl_it == asks.end()) {
            order_lookup.erase(order_id);
            order_iterator_lookup.erase(order_id);
            return false;
        }
        Level& lvl = lvl_it->second;
        if (lvl.total_quantity >= list_it->quantity) lvl.total_quantity -= list_it->quantity;
        else lvl.total_quantity = 0;
        lvl.orders.erase(list_it);
        if (lvl.orders.empty()) asks.erase(lvl_it);
    }

    // remove from lookups
    order_lookup.erase(order_id);
    order_iterator_lookup.erase(order_id);
    return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto look = order_lookup.find(order_id);
    if (look == order_lookup.end()) return false;

    Order* ord_ptr = look->second;
    auto it_iter = order_iterator_lookup.find(order_id);
    if (it_iter == order_iterator_lookup.end()) return false; // inconsistent

    auto list_it = it_iter->second;

    // if price changed -> treat as cancel + add
    if (ord_ptr->price != new_price) {
        // capture fields to re-add preserving timestamp and side
        Order new_order = *ord_ptr;
        new_order.price = new_price;
        new_order.quantity = new_quantity;

        // cancel old
        // Note: cancel removes the lookup entries as well
        cancel_order(order_id);

        // add new order (with same order_id)
        add_order(new_order);
        return true;
    }

    // only quantity changed -> update in place
    if (ord_ptr->quantity == new_quantity) return true; // nothing to do

    uint64_t old_qty = ord_ptr->quantity;
    if (new_quantity > old_qty) {
        uint64_t diff = new_quantity - old_qty;
        // update level total
        Level* lvl = find_level_map(ord_ptr->is_buy, ord_ptr->price);
        if (lvl) lvl->total_quantity += diff;
    } else {
        uint64_t diff = old_qty - new_quantity;
        Level* lvl = find_level_map(ord_ptr->is_buy, ord_ptr->price);
        if (lvl) {
            if (lvl->total_quantity >= diff) lvl->total_quantity -= diff;
            else lvl->total_quantity = 0;
        }
    }

    // update the order object
    list_it->quantity = new_quantity;
    // Update the pointer value in lookup (points to same object) - already valid.
    order_lookup[order_id] = &(*list_it);

    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids_out, std::vector<PriceLevel>& asks_out) const {
    bids_out.clear();
    asks_out.clear();
    bids_out.reserve(depth);
    asks_out.reserve(depth);

    // top bids
    size_t count = 0;
    for (auto it = bids.begin(); it != bids.end() && count < depth; ++it, ++count) {
        bids_out.push_back(PriceLevel{ it->first, it->second.total_quantity });
    }

    // top asks
    count = 0;
    for (auto it = asks.begin(); it != asks.end() && count < depth; ++it, ++count) {
        asks_out.push_back(PriceLevel{ it->first, it->second.total_quantity });
    }
}

void OrderBook::print_book(size_t depth) const {
    std::vector<PriceLevel> bids_v, asks_v;
    get_snapshot(depth, bids_v, asks_v);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "------- ORDER BOOK (Top " << depth << ") -------\n";
    std::cout << std::setw(12) << "BidsQty" << std::setw(16) << "BidPrice"
              << "    | " << std::setw(12) << "AskPrice" << std::setw(12) << "AsksQty" << "\n";
    std::cout << "-----------------------------------------------\n";

    // print in rows: align upto max(bids,asks)
    size_t rows = std::max(bids_v.size(), asks_v.size());
    for (size_t i = 0; i < rows; ++i) {
        if (i < bids_v.size()) {
            std::cout << std::setw(12) << bids_v[i].total_quantity << std::setw(16) << bids_v[i].price;
        } else {
            std::cout << std::setw(28) << " ";
        }
        std::cout << "    | ";

        if (i < asks_v.size()) {
            std::cout << std::setw(10) << asks_v[i].price << std::setw(12) << asks_v[i].total_quantity;
        }
        std::cout << "\n";
    }
    std::cout << "-----------------------------------------------\n";
    std::cout << "Total orders in lookup: " << order_lookup.size() << "\n\n";
}

// ---------- Example test / usage ----------
#ifdef ORDER_BOOK_UNIT_TEST
#include <chrono>

int main() {
    OrderBook ob;

    // sample timestamps
    uint64_t ts = 1;

    // Add some bids
    ob.add_order(Order{1, true, 100.25, 500, ts++});
    ob.add_order(Order{2, true, 100.25, 200, ts++});
    ob.add_order(Order{3, true, 99.50, 700, ts++});

    // Add some asks
    ob.add_order(Order{10, false, 101.00, 400, ts++});
    ob.add_order(Order{11, false, 102.00, 600, ts++});
    ob.add_order(Order{12, false, 101.00, 100, ts++});

    ob.print_book(5);

    // snapshot
    std::vector<PriceLevel> bids_snap, asks_snap;
    ob.get_snapshot(3, bids_snap, asks_snap);

    // Cancel an order
    std::cout << "Cancel order id 2: " << ob.cancel_order(2) << "\n";
    ob.print_book(5);

    // Amend order (quantity change)
    std::cout << "Amend order id 1 (quantity -> 300): " << ob.amend_order(1, 100.25, 300) << "\n";
    ob.print_book(5);

    // Amend order (price change)
    std::cout << "Amend order id 1 (price -> 98.75, qty -> 300): " << ob.amend_order(1, 98.75, 300) << "\n";
    ob.print_book(5);

    // Cancel non-existent
    std::cout << "Cancel order 999 (should be false): " << ob.cancel_order(999) << "\n";
    return 0;
}
#endif
