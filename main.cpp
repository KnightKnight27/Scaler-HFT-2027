#include "order_book.h"
#include <iostream>
#include <chrono>

// helper function to get timestamp
uint64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

int main() {
    OrderBook book;

    std::cout << "Testing Order Book Implementation\n";
    std::cout << "==================================\n\n";

    // Test 1: Adding some buy orders
    std::cout << "Test 1: Adding buy orders\n";
    book.add_order({1, true, 100.0, 50, get_timestamp_ns()});
    book.add_order({2, true, 100.0, 30, get_timestamp_ns()});
    book.add_order({3, true, 99.5, 100, get_timestamp_ns()});
    book.add_order({4, true, 99.0, 75, get_timestamp_ns()});

    std::cout << "Added 4 buy orders\n\n";

    // Test 2: Adding some sell orders
    std::cout << "Test 2: Adding sell orders\n";
    book.add_order({5, false, 101.0, 60, get_timestamp_ns()});
    book.add_order({6, false, 101.5, 40, get_timestamp_ns()});
    book.add_order({7, false, 102.0, 80, get_timestamp_ns()});
    book.add_order({8, false, 101.0, 20, get_timestamp_ns()});

    std::cout << "Added 4 sell orders\n\n";

    // Print initial book state
    book.print_book(5);

    // Test 3: Cancel an order
    std::cout << "Test 3: Cancelling order ID 2\n";
    if (book.cancel_order(2)) {
        std::cout << "Successfully cancelled order 2\n\n";
    }
    book.print_book(5);

    // Test 4: Amend order quantity
    std::cout << "Test 4: Amending order 3 quantity to 150\n";
    if (book.amend_order(3, 99.5, 150)) {
        std::cout << "Successfully amended order 3\n\n";
    }
    book.print_book(5);

    // Test 5: Amend order price (should work like cancel + add)
    std::cout << "Test 5: Amending order 4 price to 98.5\n";
    if (book.amend_order(4, 98.5, 75)) {
        std::cout << "Successfully amended order 4 price\n\n";
    }
    book.print_book(5);

    // Test 6: Get snapshot
    std::cout << "Test 6: Getting top 3 levels snapshot\n";
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(3, bids, asks);

    std::cout << "\nTop 3 Bid Levels:\n";
    for (const auto& level : bids) {
        std::cout << "  Price: " << level.price << ", Qty: " << level.total_quantity << "\n";
    }

    std::cout << "\nTop 3 Ask Levels:\n";
    for (const auto& level : asks) {
        std::cout << "  Price: " << level.price << ", Qty: " << level.total_quantity << "\n";
    }
    std::cout << "\n";

    // Test 7: Try to cancel non-existent order
    std::cout << "Test 7: Trying to cancel non-existent order 999\n";
    if (!book.cancel_order(999)) {
        std::cout << "Order 999 not found (expected)\n\n";
    }

    // Final state
    std::cout << "Final Order Book State:\n";
    book.print_book(10);

    std::cout << "\nAll tests completed!\n";

    return 0;
}
