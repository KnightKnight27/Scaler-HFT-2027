#include "order_book.h"
#include <iostream>
#include <chrono>

static inline uint64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()).count();
}

int main() {
    OrderBook book;

    book.add_order({1, true, 100.50, 10, now_ns()});
    book.add_order({2, true, 100.50, 15, now_ns()});
    book.add_order({3, true, 101.00, 5, now_ns()});
    book.add_order({4, false, 102.00, 20, now_ns()});
    book.add_order({5, false, 102.50, 10, now_ns()});
    book.add_order({6, false, 102.00, 5, now_ns()});

    std::cout << "Initial book:\n";
    book.print_book(5);

    book.cancel_order(2);
    std::cout << "After cancel 2:\n";
    book.print_book(5);

    book.amend_order(1, 100.50, 12);
    book.amend_order(3, 100.75, 7);
    std::cout << "After amends:\n";
    book.print_book(5);

    // Matching scenarios
    std::cout << "Adding crossing orders to trigger matching...\n";
    book.add_order({10, true, 103.00, 8, now_ns()});
    book.add_order({11, false, 101.00, 6, now_ns()});
    book.print_book(5);

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(3, bids, asks);
    std::cout << "Top-3 bids: ";
    for (const auto& pl : bids) std::cout << "(" << pl.price << "," << pl.total_quantity << ") ";
    std::cout << "\nTop-3 asks: ";
    for (const auto& pl : asks) std::cout << "(" << pl.price << "," << pl.total_quantity << ") ";
    std::cout << "\n";

    return 0;
}


