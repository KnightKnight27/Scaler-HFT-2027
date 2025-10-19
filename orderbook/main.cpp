#include "order_book.hpp"
#include <iostream>
#include <chrono>

uint64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()
    ).count();
}

int main() {
    OrderBook book;
    book.add_order({1, true, 100.5, 1000, now_ns()});
    book.add_order({2, false, 100.7, 500, now_ns()});
    book.add_order({3, true, 100.5, 200, now_ns()});
    book.add_order({4, false, 100.8, 300, now_ns()});
    book.print_book(5);

    book.cancel_order(2);
    std::cout << "After cancel:\n";
    book.print_book(5);

    book.amend_order(1, 100.55, 1200);
    std::cout << "After amend:\n";
    book.print_book(5);

    return 0;
}
