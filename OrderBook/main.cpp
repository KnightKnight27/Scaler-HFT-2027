#include "order_book.h"
#include <iostream>
#include <chrono>

uint64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::high_resolution_clock::now().time_since_epoch())
        .count();
}

void print_snapshot(const OrderBook& book, size_t top_n) {
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(top_n, bids, asks);

    std::cout << "\nTop " << top_n << " Bids:\n";
    for (auto& b : bids) std::cout << b.price << " : " << b.total_quantity << "\n";

    std::cout << "Top " << top_n << " Asks:\n";
    for (auto& a : asks) std::cout << a.price << " : " << a.total_quantity << "\n";
}

int main() {
    OrderBook book;

    // Add orders
    book.add_order(Order{1, true, 100.0, 10, now_ns()});
    book.add_order(Order{2, true, 100.0, 20, now_ns()});
    book.add_order(Order{3, true, 101.0, 15, now_ns()});

    book.add_order(Order{4, false, 102.0, 5, now_ns()});
    book.add_order(Order{5, false, 102.0, 10, now_ns()});
    book.add_order(Order{6, false, 101.5, 12, now_ns()});

    book.print_book(5);

    std::cout << "\nCancel order 2\n";
    book.cancel_order(2);
    book.print_book(5);

    std::cout << "\nAmend order 1 to qty 5\n";
    book.amend_order(1, 100.0, 5);
    book.print_book(5);

    std::cout << "\nAmend order 3 to price 101.5\n";
    book.amend_order(3, 101.5, 15);
    book.print_book(5);

    print_snapshot(book, 3);

    return 0;
}
