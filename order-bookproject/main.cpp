#include "order_book.hpp"
#include <iostream>
#include <chrono>

// Helper to get current time in nanoseconds
uint64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
}

int main() {
    OrderBook book;
    
    std::cout << "Low-Latency Order Book Demo\n";
    std::cout << "============================\n\n";
    
    // Add some buy orders
    std::cout << "Adding buy orders...\n";
    book.add_order({1, true, 100.0, 50, get_timestamp_ns()});
    book.add_order({2, true, 100.0, 30, get_timestamp_ns()});
    book.add_order({3, true, 99.5, 100, get_timestamp_ns()});
    book.add_order({4, true, 99.0, 75, get_timestamp_ns()});
    
    // Add some sell orders
    std::cout << "Adding sell orders...\n";
    book.add_order({5, false, 101.0, 40, get_timestamp_ns()});
    book.add_order({6, false, 101.5, 60, get_timestamp_ns()});
    book.add_order({7, false, 102.0, 80, get_timestamp_ns()});
    book.add_order({8, false, 101.0, 20, get_timestamp_ns()});
    
    // Print initial book
    book.print_book(5);
    
    // Cancel an order
    std::cout << "Cancelling order ID 2...\n";
    if (book.cancel_order(2)) {
        std::cout << "Order cancelled successfully\n";
    }
    book.print_book(5);
    
    // Amend an order (quantity only)
    std::cout << "Amending order ID 3 quantity to 150...\n";
    if (book.amend_order(3, 99.5, 150)) {
        std::cout << "Order amended successfully\n";
    }
    book.print_book(5);
    
    // Amend an order (price change)
    std::cout << "Amending order ID 4 price to 99.8...\n";
    if (book.amend_order(4, 99.8, 75)) {
        std::cout << "Order amended successfully\n";
    }
    book.print_book(5);
    
    // Get snapshot
    std::cout << "Getting depth snapshot (top 3 levels)...\n";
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
    
    std::cout << "\nDemo completed successfully!\n";
    
    return 0;
}

