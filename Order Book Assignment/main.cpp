#include <iostream>
#include <vector>
#include <unordered_map>
#include <map>
#include <list>
#include <memory>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <cassert>

struct Order;
struct PriceLevel;
class OrderBook;

// Order structure as specified
struct Order
{
    uint64_t order_id;     // Unique order identifier
    bool is_buy;           // true = buy, false = sell
    double price;          // Limit price
    uint64_t quantity;     // Remaining quantity
    uint64_t timestamp_ns; // Order entry timestamp in nanoseconds

    Order() : order_id(0), is_buy(false), price(0.0), quantity(0), timestamp_ns(0) {}

    Order(uint64_t id, bool buy, double p, uint64_t qty, uint64_t ts = 0)
        : order_id(id), is_buy(buy), price(p), quantity(qty), timestamp_ns(ts)
    {
        if (ts == 0)
        {
            timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                               std::chrono::high_resolution_clock::now().time_since_epoch())
                               .count();
        }
    }
};

// Price level structure for snapshots
struct PriceLevel
{
    double price;
    uint64_t total_quantity;

    PriceLevel(double p = 0.0, uint64_t qty = 0) : price(p), total_quantity(qty) {}
};

// Simple memory pool for Order objects to minimize heap allocations
class OrderPool
{
private:
    static constexpr size_t POOL_SIZE = 10000;
    std::vector<Order> pool_;
    std::vector<size_t> free_indices_;
    size_t next_index_;

public:
    OrderPool() : pool_(POOL_SIZE), next_index_(0)
    {
        free_indices_.reserve(POOL_SIZE);
        for (size_t i = POOL_SIZE; i > 0; --i)
        {
            free_indices_.push_back(i - 1);
        }
    }

    Order *allocate(uint64_t id, bool buy, double price, uint64_t qty, uint64_t ts = 0)
    {
        size_t index;
        if (!free_indices_.empty())
        {
            index = free_indices_.back();
            free_indices_.pop_back();
        }
        else if (next_index_ < POOL_SIZE)
        {
            index = next_index_++;
        }
        else
        {
            // Pool exhausted, fall back to heap allocation
            return new Order(id, buy, price, qty, ts);
        }

        pool_[index] = Order(id, buy, price, qty, ts);
        return &pool_[index];
    }

    void deallocate(Order *order)
    {
        if (order >= &pool_[0] && order < &pool_[POOL_SIZE])
        {
            size_t index = order - &pool_[0];
            free_indices_.push_back(index);
        }
        else
        {
            delete order; // Was heap allocated
        }
    }
};

// Price level container that maintains FIFO order
class PriceLevelContainer
{
private:
    std::list<Order *> orders_;
    uint64_t total_quantity_;

public:
    PriceLevelContainer() : total_quantity_(0) {}

    void add_order(Order *order)
    {
        orders_.push_back(order);
        total_quantity_ += order->quantity;
    }

    bool remove_order(Order *order)
    {
        auto it = std::find(orders_.begin(), orders_.end(), order);
        if (it != orders_.end())
        {
            total_quantity_ -= order->quantity;
            orders_.erase(it);
            return true;
        }
        return false;
    }

    bool update_quantity(Order *order, uint64_t old_qty, uint64_t new_qty)
    {
        auto it = std::find(orders_.begin(), orders_.end(), order);
        if (it != orders_.end())
        {
            total_quantity_ = total_quantity_ - old_qty + new_qty;
            return true;
        }
        return false;
    }

    uint64_t get_total_quantity() const { return total_quantity_; }
    bool empty() const { return orders_.empty(); }
    size_t size() const { return orders_.size(); }

    const std::list<Order *> &get_orders() const { return orders_; }
};

// Main OrderBook class implementation
class OrderBook
{
private:
    // Bid side: higher prices first (descending order)
    std::map<double, std::unique_ptr<PriceLevelContainer>, std::greater<double>> bids_;

    // Ask side: lower prices first (ascending order)
    std::map<double, std::unique_ptr<PriceLevelContainer>, std::less<double>> asks_;

    // Order lookup for O(1) access
    std::unordered_map<uint64_t, Order *> order_lookup_;

    // Memory pool for efficient allocation
    OrderPool order_pool_;

public:
    OrderBook() = default;

    ~OrderBook()
    {
        // Clean up all orders
        for (auto &[order_id, order_ptr] : order_lookup_)
        {
            order_pool_.deallocate(order_ptr);
        }
    }

    // Insert a new order into the book
    void add_order(const Order &order)
    {
        if (order_lookup_.find(order.order_id) != order_lookup_.end())
        {
            std::cerr << "Order with ID " << order.order_id << " already exists!" << std::endl;
            return;
        }

        // Allocate order from pool
        Order *order_ptr = order_pool_.allocate(
            order.order_id, order.is_buy, order.price, order.quantity, order.timestamp_ns);

        // Add to order lookup
        order_lookup_[order.order_id] = order_ptr;

        // Get the appropriate side
        if (order.is_buy)
        {
            auto price_it = bids_.find(order.price);
            if (price_it == bids_.end())
            {
                bids_[order.price] = std::make_unique<PriceLevelContainer>();
                price_it = bids_.find(order.price);
            }
            // Add order to price level
            price_it->second->add_order(order_ptr);
        }
        else
        {
            auto price_it = asks_.find(order.price);
            if (price_it == asks_.end())
            {
                asks_[order.price] = std::make_unique<PriceLevelContainer>();
                price_it = asks_.find(order.price);
            }
            // Add order to price level
            price_it->second->add_order(order_ptr);
        }

        // Implement basic matching for extra credit
        try_match();
    }

    // Cancel an existing order by its ID
    bool cancel_order(uint64_t order_id)
    {
        auto lookup_it = order_lookup_.find(order_id);
        if (lookup_it == order_lookup_.end())
        {
            return false;
        }

        Order *order_ptr = lookup_it->second;

        // Find the price level
        if (order_ptr->is_buy)
        {
            auto price_it = bids_.find(order_ptr->price);
            if (price_it == bids_.end())
            {
                return false;
            }

            // Remove order from price level
            bool removed = price_it->second->remove_order(order_ptr);
            if (!removed)
            {
                return false;
            }

            // Remove price level if empty
            if (price_it->second->empty())
            {
                bids_.erase(price_it);
            }
        }
        else
        {
            auto price_it = asks_.find(order_ptr->price);
            if (price_it == asks_.end())
            {
                return false;
            }

            // Remove order from price level
            bool removed = price_it->second->remove_order(order_ptr);
            if (!removed)
            {
                return false;
            }

            // Remove price level if empty
            if (price_it->second->empty())
            {
                asks_.erase(price_it);
            }
        }

        // Remove from lookup and deallocate
        order_lookup_.erase(lookup_it);
        order_pool_.deallocate(order_ptr);

        return true;
    }

    // Amend an existing order's price or quantity
    bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity)
    {
        auto lookup_it = order_lookup_.find(order_id);
        if (lookup_it == order_lookup_.end())
        {
            return false;
        }

        Order *order_ptr = lookup_it->second;
        double old_price = order_ptr->price;
        uint64_t old_quantity = order_ptr->quantity;

        // If price changes, treat as cancel + add
        if (std::abs(old_price - new_price) > 1e-9)
        {
            Order new_order(order_id, order_ptr->is_buy, new_price, new_quantity, order_ptr->timestamp_ns);
            cancel_order(order_id);
            add_order(new_order);
            return true;
        }

        // Only quantity change - update in place
        if (order_ptr->is_buy)
        {
            auto price_it = bids_.find(old_price);
            if (price_it == bids_.end())
            {
                return false;
            }

            // Update quantity in price level
            bool updated = price_it->second->update_quantity(order_ptr, old_quantity, new_quantity);
            if (updated)
            {
                order_ptr->quantity = new_quantity;
                // Try matching after amendment
                try_match();
            }
            return updated;
        }
        else
        {
            auto price_it = asks_.find(old_price);
            if (price_it == asks_.end())
            {
                return false;
            }

            // Update quantity in price level
            bool updated = price_it->second->update_quantity(order_ptr, old_quantity, new_quantity);
            if (updated)
            {
                order_ptr->quantity = new_quantity;
                // Try matching after amendment
                try_match();
            }
            return updated;
        }
    }

    // Get a snapshot of top N bid and ask levels (aggregated quantities)
    void get_snapshot(size_t depth, std::vector<PriceLevel> &bids, std::vector<PriceLevel> &asks) const
    {
        bids.clear();
        asks.clear();
        bids.reserve(depth);
        asks.reserve(depth);

        // Get top bid levels (highest prices first)
        size_t count = 0;
        for (const auto &[price, level_container] : bids_)
        {
            if (count >= depth)
                break;
            bids.emplace_back(price, level_container->get_total_quantity());
            ++count;
        }

        // Get top ask levels (lowest prices first)
        count = 0;
        for (const auto &[price, level_container] : asks_)
        {
            if (count >= depth)
                break;
            asks.emplace_back(price, level_container->get_total_quantity());
            ++count;
        }
    }

    // Print current state of the order book
    void print_book(size_t depth = 10) const
    {
        std::vector<PriceLevel> bids, asks;
        get_snapshot(depth, bids, asks);

        std::cout << "\n=== ORDER BOOK ===" << std::endl;
        std::cout << std::fixed << std::setprecision(2);

        // Print asks in reverse order (highest to lowest)
        std::cout << "\nASKS:" << std::endl;
        for (auto it = asks.rbegin(); it != asks.rend(); ++it)
        {
            std::cout << std::setw(10) << it->total_quantity << " @ " << std::setw(8) << it->price << std::endl;
        }

        std::cout << "        --- SPREAD ---" << std::endl;

        // Print bids (highest to lowest)
        std::cout << "\nBIDS:" << std::endl;
        for (const auto &bid : bids)
        {
            std::cout << std::setw(10) << bid.total_quantity << " @ " << std::setw(8) << bid.price << std::endl;
        }

        std::cout << "\nTotal Orders: " << order_lookup_.size() << std::endl;
        std::cout << "Bid Levels: " << bids_.size() << std::endl;
        std::cout << "Ask Levels: " << asks_.size() << std::endl;
    }

    // Get best bid and ask prices (for spread calculation)
    std::pair<double, double> get_best_prices() const
    {
        double best_bid = 0.0;
        double best_ask = 0.0;

        if (!bids_.empty())
        {
            best_bid = bids_.begin()->first;
        }

        if (!asks_.empty())
        {
            best_ask = asks_.begin()->first;
        }

        return {best_bid, best_ask};
    }

    // Get total number of orders
    size_t get_order_count() const
    {
        return order_lookup_.size();
    }

private:
    // Basic matching implementation
    void try_match()
    {
        while (!bids_.empty() && !asks_.empty())
        {
            auto best_bid_it = bids_.begin();
            auto best_ask_it = asks_.begin();

            double best_bid_price = best_bid_it->first;
            double best_ask_price = best_ask_it->first;

            // Check if prices cross
            if (best_bid_price < best_ask_price)
            {
                break; // No match possible
            }

            auto &bid_level = best_bid_it->second;
            auto &ask_level = best_ask_it->second;

            if (bid_level->empty() || ask_level->empty())
            {
                break;
            }

            // Get the oldest orders from each side
            const auto &bid_orders = bid_level->get_orders();
            const auto &ask_orders = ask_level->get_orders();

            if (bid_orders.empty() || ask_orders.empty())
            {
                break;
            }

            Order *bid_order = bid_orders.front();
            Order *ask_order = ask_orders.front();

            // Calculate match quantity
            uint64_t match_qty = std::min(bid_order->quantity, ask_order->quantity);

            std::cout << "MATCH: " << match_qty << " @ " << best_ask_price
                      << " (Bid:" << bid_order->order_id
                      << ", Ask:" << ask_order->order_id << ")" << std::endl;

            // Update quantities
            bid_order->quantity -= match_qty;
            ask_order->quantity -= match_qty;

            // Update price level totals
            bid_level->update_quantity(bid_order, bid_order->quantity + match_qty, bid_order->quantity);
            ask_level->update_quantity(ask_order, ask_order->quantity + match_qty, ask_order->quantity);

            // Remove fully filled orders
            if (bid_order->quantity == 0)
            {
                cancel_order(bid_order->order_id);
            }
            if (ask_order->quantity == 0)
            {
                cancel_order(ask_order->order_id);
            }
        }
    }
};

void run_basic_demo()
{
    std::cout << "\n=== BASIC ORDER BOOK DEMO ===" << std::endl;

    OrderBook book;

    // Add some orders
    book.add_order(Order(1, true, 100.50, 1000)); // Buy 1000 @ 100.50
    book.add_order(Order(2, true, 100.25, 500));  // Buy 500 @ 100.25
    book.add_order(Order(3, true, 100.75, 750));  // Buy 750 @ 100.75

    book.add_order(Order(4, false, 101.00, 800)); // Sell 800 @ 101.00
    book.add_order(Order(5, false, 101.25, 600)); // Sell 600 @ 101.25
    book.add_order(Order(6, false, 100.90, 400)); // Sell 400 @ 100.90

    std::cout << "\nAfter adding initial orders:";
    book.print_book(5);

    // Test cancellation
    std::cout << "\nCancelling order 2 (Buy 500 @ 100.25)...";
    book.cancel_order(2);
    book.print_book(5);

    // Test amendment
    std::cout << "\nAmending order 3: changing quantity from 750 to 1200...";
    book.amend_order(3, 100.75, 1200);
    book.print_book(5);

    // Test price amendment (should trigger cancel+add)
    std::cout << "\nAmending order 1: changing price from 100.50 to 100.60...";
    book.amend_order(1, 100.60, 1000);
    book.print_book(5);

    // Get snapshot
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(3, bids, asks);
    std::cout << "\nTop 3 levels snapshot:" << std::endl;
    std::cout << "Bids: ";
    for (const auto &bid : bids)
    {
        std::cout << bid.total_quantity << "@" << bid.price << " ";
    }
    std::cout << "\nAsks: ";
    for (const auto &ask : asks)
    {
        std::cout << ask.total_quantity << "@" << ask.price << " ";
    }
    std::cout << std::endl;
}

void run_matching_demo()
{
    std::cout << "\n=== MATCHING DEMO ===" << std::endl;

    OrderBook book;

    // Add non-crossing orders first
    book.add_order(Order(10, true, 99.00, 1000));  // Buy 1000 @ 99.00
    book.add_order(Order(11, false, 101.00, 800)); // Sell 800 @ 101.00

    std::cout << "\nInitial state (no crossing):";
    book.print_book(3);

    // Add crossing order to trigger matching
    std::cout << "\nAdding aggressive buy order that crosses spread...";
    book.add_order(Order(12, true, 101.50, 500)); // Buy 500 @ 101.50 (crosses with ask)

    book.print_book(3);
}

void run_performance_test()
{
    std::cout << "\n=== PERFORMANCE TEST ===" << std::endl;

    OrderBook book;
    const size_t num_orders = 10000;

    auto start = std::chrono::high_resolution_clock::now();

    // Add many orders
    for (size_t i = 1; i <= num_orders; ++i)
    {
        bool is_buy = (i % 2 == 0);
        double base_price = is_buy ? 100.0 - (i % 50) * 0.01 : 100.0 + (i % 50) * 0.01;
        book.add_order(Order(i, is_buy, base_price, 100 + (i % 500)));
    }

    auto mid = std::chrono::high_resolution_clock::now();

    // Cancel half the orders
    for (size_t i = 1; i <= num_orders / 2; ++i)
    {
        book.cancel_order(i * 2);
    }

    auto end = std::chrono::high_resolution_clock::now();

    auto add_time = std::chrono::duration_cast<std::chrono::microseconds>(mid - start);
    auto cancel_time = std::chrono::duration_cast<std::chrono::microseconds>(end - mid);

    std::cout << "Added " << num_orders << " orders in " << add_time.count() << " μs" << std::endl;
    std::cout << "Cancelled " << num_orders / 2 << " orders in " << cancel_time.count() << " μs" << std::endl;
    std::cout << "Average add time: " << (double)add_time.count() / num_orders << " μs per order" << std::endl;
    std::cout << "Average cancel time: " << (double)cancel_time.count() / (num_orders / 2) << " μs per order" << std::endl;
    std::cout << "Final order count: " << book.get_order_count() << std::endl;

    book.print_book(5);
}

int main()
{
    std::cout << "=== LOW-LATENCY LIMIT ORDER BOOK ===" << std::endl;

    run_basic_demo();
    run_matching_demo();
    run_performance_test();

    std::cout << "\n=== END OF DEMO ===" << std::endl;

    return 0;
}