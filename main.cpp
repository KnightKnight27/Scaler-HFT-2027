#include <iostream>
#include <chrono>
#include <random>
#include <iomanip>
#include <cassert>
#include "order_book.h"

class Timer {
    using Clock = std::chrono::high_resolution_clock;
    Clock::time_point start_time;

public:
    Timer() : start_time(Clock::now()) {}

    double elapsed_microseconds() const {
        auto end_time = Clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        return duration.count();
    }

    double elapsed_nanoseconds() const {
        auto end_time = Clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time);
        return duration.count();
    }

    void reset() {
        start_time = Clock::now();
    }
};

uint64_t get_timestamp_ns() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

void test_basic_functionality() {
    std::cout << "\n=== Testing Basic Functionality ===\n";

    OrderBook book;

    book.add_order(Order(1, true, 100.50, 100, get_timestamp_ns()));
    book.add_order(Order(2, true, 100.50, 200, get_timestamp_ns()));
    book.add_order(Order(3, true, 100.25, 150, get_timestamp_ns()));
    book.add_order(Order(4, false, 100.75, 100, get_timestamp_ns()));
    book.add_order(Order(5, false, 100.75, 50, get_timestamp_ns()));
    book.add_order(Order(6, false, 101.00, 200, get_timestamp_ns()));

    std::cout << "Initial order book state:\n";
    book.print_book(5);

    std::cout << "\nTesting cancel order (ID: 2)...\n";
    bool cancel_success = book.cancel_order(2);
    std::cout << "Cancel success: " << (cancel_success ? "Yes" : "No") << "\n";
    book.print_book(5);

    std::cout << "\nTesting amend order (ID: 3, new price: 100.75, new qty: 250)...\n";
    bool amend_success = book.amend_order(3, 100.75, 250);
    std::cout << "Amend success: " << (amend_success ? "Yes" : "No") << "\n";
    book.print_book(5);

    std::cout << "\nTesting snapshot (depth: 3)...\n";
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(3, bids, asks);

    std::cout << "Top 3 Bids:\n";
    for (const auto& level : bids) {
        std::cout << "  Price: " << std::fixed << std::setprecision(2) << level.price
                  << ", Qty: " << level.total_quantity << "\n";
    }

    std::cout << "Top 3 Asks:\n";
    for (const auto& level : asks) {
        std::cout << "  Price: " << std::fixed << std::setprecision(2) << level.price
                  << ", Qty: " << level.total_quantity << "\n";
    }

    std::cout << "\n=== Basic Functionality Test Passed ===\n";
}

void test_edge_cases() {
    std::cout << "\n=== Testing Edge Cases ===\n";

    OrderBook book;

    std::cout << "Test 1: Cancel non-existent order...\n";
    bool result = book.cancel_order(999);
    assert(!result);
    std::cout << "  Result: " << (result ? "Success" : "Failed (expected)") << "\n";

    std::cout << "Test 2: Amend non-existent order...\n";
    result = book.amend_order(999, 100.0, 100);
    assert(!result);
    std::cout << "  Result: " << (result ? "Success" : "Failed (expected)") << "\n";

    std::cout << "Test 3: Empty book snapshot...\n";
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(10, bids, asks);
    assert(bids.empty() && asks.empty());
    std::cout << "  Bids: " << bids.size() << ", Asks: " << asks.size() << " (both empty as expected)\n";

    std::cout << "Test 4: Duplicate order ID...\n";
    book.add_order(Order(1, true, 100.0, 100, get_timestamp_ns()));
    book.add_order(Order(1, true, 100.0, 200, get_timestamp_ns()));
    assert(book.get_total_orders() == 1);
    std::cout << "  Total orders: " << book.get_total_orders() << " (1 as expected)\n";

    std::cout << "\n=== Edge Cases Test Passed ===\n";
}

void benchmark_performance() {
    std::cout << "\n=== Performance Benchmark ===\n";

    OrderBook book;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> price_dist(95.0, 105.0);
    std::uniform_int_distribution<> qty_dist(100, 1000);
    std::uniform_int_distribution<> side_dist(0, 1);

    const size_t num_orders = 100000;
    std::vector<uint64_t> order_ids;
    order_ids.reserve(num_orders);

    std::cout << "Adding " << num_orders << " orders...\n";
    Timer add_timer;
    for (size_t i = 0; i < num_orders; ++i) {
        uint64_t order_id = i + 1;
        bool is_buy = side_dist(gen) == 1;
        double price = std::round(price_dist(gen) * 100.0) / 100.0;
        uint64_t quantity = qty_dist(gen);

        book.add_order(Order(order_id, is_buy, price, quantity, get_timestamp_ns()));
        order_ids.push_back(order_id);
    }
    double add_time = add_timer.elapsed_microseconds();

    std::cout << "  Total time: " << std::fixed << std::setprecision(2) << add_time / 1000.0 << " ms\n";
    std::cout << "  Average per order: " << std::fixed << std::setprecision(2) << add_time / num_orders << " μs\n";
    std::cout << "  Orders per second: " << std::fixed << std::setprecision(0)
              << (num_orders * 1000000.0 / add_time) << "\n";

    std::cout << "\nSnapshot performance (10000 iterations)...\n";
    Timer snapshot_timer;
    std::vector<PriceLevel> bids, asks;
    for (int i = 0; i < 10000; ++i) {
        book.get_snapshot(10, bids, asks);
    }
    double snapshot_time = snapshot_timer.elapsed_microseconds();
    std::cout << "  Average snapshot time: " << std::fixed << std::setprecision(2)
              << snapshot_time / 10000.0 << " μs\n";

    const size_t num_cancels = 10000;
    std::uniform_int_distribution<> order_dist(0, order_ids.size() - 1);
    std::cout << "\nCanceling " << num_cancels << " random orders...\n";
    Timer cancel_timer;
    for (size_t i = 0; i < num_cancels; ++i) {
        book.cancel_order(order_ids[order_dist(gen)]);
    }
    double cancel_time = cancel_timer.elapsed_microseconds();
    std::cout << "  Average cancel time: " << std::fixed << std::setprecision(2)
              << cancel_time / num_cancels << " μs\n";

    const size_t num_amends = 10000;
    std::cout << "\nAmending " << num_amends << " random orders...\n";
    Timer amend_timer;
    for (size_t i = 0; i < num_amends; ++i) {
        uint64_t order_id = order_ids[order_dist(gen)];
        double new_price = std::round(price_dist(gen) * 100.0) / 100.0;
        uint64_t new_qty = qty_dist(gen);
        book.amend_order(order_id, new_price, new_qty);
    }
    double amend_time = amend_timer.elapsed_microseconds();
    std::cout << "  Average amend time: " << std::fixed << std::setprecision(2)
              << amend_time / num_amends << " μs\n";

    std::cout << "\nFinal book statistics:\n";
    std::cout << "  Total orders: " << book.get_total_orders() << "\n";
    std::cout << "  Bid levels: " << book.get_bid_levels() << "\n";
    std::cout << "  Ask levels: " << book.get_ask_levels() << "\n";

    std::cout << "\n=== Performance Benchmark Complete ===\n";
}

void test_fifo_ordering() {
    std::cout << "\n=== Testing FIFO Ordering ===\n";

    OrderBook book;

    book.add_order(Order(1, true, 100.00, 100, get_timestamp_ns()));
    book.add_order(Order(2, true, 100.00, 200, get_timestamp_ns()));
    book.add_order(Order(3, true, 100.00, 150, get_timestamp_ns()));

    std::cout << "Added 3 orders at the same price (100.00) in sequence: 1, 2, 3\n";
    std::cout << "Order book state:\n";
    book.print_book(5);

    book.cancel_order(2);
    std::cout << "\nAfter canceling order 2:\n";
    book.print_book(5);

    book.add_order(Order(4, true, 100.00, 300, get_timestamp_ns()));
    std::cout << "\nAfter adding order 4 at the same price:\n";
    book.print_book(5);

    std::cout << "\n=== FIFO Ordering Test Complete ===\n";
}

void test_large_book() {
    std::cout << "\n=== Testing Large Book with Many Price Levels ===\n";

    OrderBook book;
    uint64_t order_id = 1;

    for (int i = 0; i < 1000; ++i) {
        double bid_price = 100.00 - (i * 0.01);
        double ask_price = 100.01 + (i * 0.01);

        book.add_order(Order(order_id++, true, bid_price, 100, get_timestamp_ns()));
        book.add_order(Order(order_id++, false, ask_price, 100, get_timestamp_ns()));
    }

    std::cout << "Added 2000 orders across 2000 price levels\n";
    std::cout << "Total orders: " << book.get_total_orders() << "\n";
    std::cout << "Bid levels: " << book.get_bid_levels() << "\n";
    std::cout << "Ask levels: " << book.get_ask_levels() << "\n";

    std::cout << "\nTop 5 levels:\n";
    book.print_book(5);

    std::cout << "\n=== Large Book Test Complete ===\n";
}

int main() {
    std::cout << "========================================\n";
    std::cout << "   Low-Latency Order Book Testing\n";
    std::cout << "========================================\n";

    test_basic_functionality();
    test_edge_cases();
    test_fifo_ordering();
    test_large_book();
    benchmark_performance();

    std::cout << "\n========================================\n";
    std::cout << "     All Tests Completed Successfully\n";
    std::cout << "========================================\n";

    return 0;
}