#include "orderBook.h"
#include <iostream>
#include <chrono>
#include <cassert>
#include <algorithm>

// Helper to get nanosecond timestamp.
uint64_t get_current_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
}

void test_order_book_functionality() {
    std::cout << "==========================================\n";
    std::cout << "  Limit Order Book - Functionality Test\n";
    std::cout << "==========================================\n";

    OrderBook book;
    uint64_t next_id = 1;

    // --- 1. Basic Add and FIFO Test ---
    std::cout << "\n--- Test 1: Add Orders ---\n";
    book.add_order({next_id++, true, 101.50, 10, get_current_timestamp_ns()}); // ID 1
    book.add_order({next_id++, true, 101.00, 20, get_current_timestamp_ns()}); // ID 2
    book.add_order({next_id++, true, 101.50, 5, get_current_timestamp_ns()});  // ID 3
    book.add_order({next_id++, false, 102.00, 25, get_current_timestamp_ns()});// ID 4
    book.add_order({next_id++, false, 102.50, 15, get_current_timestamp_ns()});// ID 5
    
    book.print_book(5);
    
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(5, bids, asks);
    assert(bids[0].price == 101.50 && bids[0].total_quantity == 15);
    std::cout << "Test 1 Passed: Add and Aggregation.\n";

    // --- 2. Cancel Order Test ---
    std::cout << "\n--- Test 2: Cancel Order (ID 3) ---\n";
    
    book.cancel_order(3);
    
    book.get_snapshot(5, bids, asks);
    assert(bids[0].price == 101.50 && bids[0].total_quantity == 10);
    std::cout << "Test 2 Passed: Cancel and Quantity Update.\n";
    book.print_book(5);

    // --- 3. Amend Quantity Test (ID 5) ---
    std::cout << "\n--- Test 3: Amend Quantity (ID 5: 102.50 to 30) ---\n";
    
    book.amend_order(5, 102.50, 30);
    
    book.get_snapshot(5, bids, asks);
    assert(asks[1].price == 102.50 && asks[1].total_quantity == 30);
    std::cout << "Test 3 Passed: Amend Quantity In-place.\n";
    book.print_book(5);

    // --- 4. Amend Price Test (Manual Cancel + Add) ---
    std::cout << "\n--- Test 4: Amend Price (ID 1: 101.50 to 100.50) ---\n";
    
    // Rule: Price change is Cancel + Add. We perform this manually to manage the new ID.
    bool cancelled_original = book.cancel_order(1); // Cancel ID 1
    assert(cancelled_original == true);

    const uint64_t replacement_id = next_id++; // Use ID 6 for the new order
    
    book.add_order({replacement_id, true, 100.50, 10, get_current_timestamp_ns()}); // Add new order
    
    book.get_snapshot(5, bids, asks);
    assert(bids[0].price == 101.00); // New best bid is 101.00 (ID 2).
    assert(bids.size() == 2);
    
    std::cout << "Test 4 Passed: Amend Price (Manual Cancel + Add).\n";
    book.print_book(5);

    // --- 5. Empty the Book ---
    std::cout << "\n--- Test 5: Emptying the Book ---\n";
    book.cancel_order(2); // ID 2
    book.cancel_order(4); // ID 4
    book.cancel_order(5); // ID 5
    
    // Cancel the replacement order (ID 6).
    bool cancelled_rep = book.cancel_order(replacement_id);
    assert(cancelled_rep == true);
    
    book.get_snapshot(5, bids, asks);
    assert(bids.empty() && asks.empty());
    std::cout << "Test 5 Passed: All orders cancelled.\n";
    book.print_book(5);

    std::cout << "\n==========================================\n";
    std::cout << "  All Functionality Tests Passed!\n";
    std::cout << "==========================================\n";
}

int main() {
    test_order_book_functionality();
    return 0;
}