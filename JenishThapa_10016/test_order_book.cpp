#include "order_book.cpp"
#include <iostream>

// Helper to get a timestamp in nanoseconds
uint64_t get_timestamp_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

int main() {
    OrderBook book(true); // Enable matching engine

    std::cout << "--- 1. Populating initial order book ---\n";
    book.add_order({1, true, 100.50, 10, get_timestamp_ns()});
    book.add_order({2, true, 100.50, 5, get_timestamp_ns()});
    book.add_order({3, true, 100.25, 20, get_timestamp_ns()});
    book.add_order({4, false, 101.00, 15, get_timestamp_ns()});
    book.add_order({5, false, 101.25, 10, get_timestamp_ns()});
    book.add_order({6, false, 101.00, 8, get_timestamp_ns()});
    
    book.print_book(5);

    std::cout << "\n--- 2. Cancelling an order (ID: 3) ---\n";
    if (book.cancel_order(3)) {
        std::cout << "Order 3 cancelled successfully.\n";
    }
    book.print_book(5);

    std::cout << "\n--- 3. Attempting to cancel a non-existent order (ID: 99) ---\n";
    if (!book.cancel_order(99)) {
        std::cout << "Order 99 not found, as expected.\n";
    }

    std::cout << "\n--- 4. Amending quantity of an order (ID: 1) ---\n";
    book.amend_order(1, 100.50, 12); // From 10 to 12
    std::cout << "Amended Order 1: New quantity is 12.\n";
    book.print_book(5);

    std::cout << "\n--- 5. Amending price of an order (ID: 2), loses priority ---\n";
    book.amend_order(2, 100.00, 7);
    std::cout << "Amended Order 2: New price 100.00, quantity 7.\n";
    book.print_book(5);

    std::cout << "\n--- 6. Adding a crossing order (aggressive buy) to trigger matching ---\n";
    // Best ask is 101.00 for 23 (15+8)
    book.add_order({7, true, 101.50, 30, get_timestamp_ns()}); // This should trigger trades
    
    std::cout << "\nBook state after matching:\n";
    book.print_book(5);

    std::cout << "\n--- 7. Adding another crossing order (aggressive sell) ---\n";
    // Best bid is now 100.50 for 12
    book.add_order({8, false, 100.00, 50, get_timestamp_ns()}); // This should trigger trades

    std::cout << "\nBook state after second matching:\n";
    book.print_book(5);

    std::cout << "\n--- 8. Cancelling last order at a price level (ID: 5) ---\n";
    book.cancel_order(5);
    std::cout << "Cancelled Order 5. Price level 101.25 should be removed.\n";
    book.print_book(5);
    
    return 0;
}
