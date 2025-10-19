#include "../include/order_book.hpp"
#include <iostream>

uint64_t get_timestamp_ns() {
    static uint64_t ts = 1000000000;
    return ts++;
}

int main() {
    OrderBook book;

    std::cout << "--- 1. ADDING ORDERS ---" << std::endl;
    book.add_order({1, true, 100.0, 10, get_timestamp_ns()});
    book.add_order({2, true, 100.0, 5, get_timestamp_ns()});
    book.add_order({3, true, 99.0, 20, get_timestamp_ns()});
    book.add_order({4, false, 101.0, 15, get_timestamp_ns()});
    book.add_order({5, false, 101.0, 25, get_timestamp_ns()});
    book.add_order({6, false, 102.0, 30, get_timestamp_ns()});
    book.print_book(5);

    std::cout << "--- 2. CANCELLING ORDER 2 (Bid 100.0, Qty 5) ---" << std::endl;
    book.cancel_order(2);
    book.print_book(5);

    std::cout << "--- 3. AMENDING ORDER 5 (Ask 101.0, Qty 25) -> (Qty 50) ---" << std::endl;
    book.amend_order(5, 101.0, 50);
    book.print_book(5);

    std::cout << "--- 4. AMENDING ORDER 1 (Bid 100.0, Qty 10) -> (Price 98.0) ---" << std::endl;
    book.amend_order(1, 98.0, 10);
    book.print_book(5);

    std::cout << "--- 5. GET SNAPSHOT (Depth 2) ---" << std::endl;
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(2, bids, asks);
    std::cout << "Top 2 Bids:" << std::endl;
    for (const auto& level : bids) {
        std::cout << "  Price: " << level.price << ", Qty: " << level.total_quantity << std::endl;
    }
    std::cout << "Top 2 Asks:" << std::endl;
    for (const auto& level : asks) {
        std::cout << "  Price: " << level.price << ", Qty: " << level.total_quantity << std::endl;
    }

    std::cout << "\n--- 6. TEST EMPTY BOOK PRINT ---" << std::endl;
    OrderBook empty_book;
    empty_book.print_book();

    std::cout << "--- 7. TEST ONE-SIDED BOOK PRINT (NO BIDS) ---" << std::endl;
    empty_book.add_order({100, false, 200.0, 50, get_timestamp_ns()});
    empty_book.print_book();

    return 0;
}
