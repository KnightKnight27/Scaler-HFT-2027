#include "order_book.hpp"
#include <cassert>
#include <iostream>

int main() {
    OrderBook book;

    book.add_order({1, true, 100.5, 10, 1000});
    book.add_order({2, true, 100.5, 20, 1001});
    book.add_order({3, false, 101.0, 15, 1002});
    book.add_order({4, false, 101.5, 25, 1003});

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(5, bids, asks);

    assert(bids.size() == 1);
    assert(asks.size() == 2);
    assert(bids[0].total_quantity == 30);
    assert(asks[0].price == 101.0);

    book.amend_order(1, 100.5, 50);
    book.get_snapshot(5, bids, asks);
    assert(bids[0].total_quantity == 70);

    book.cancel_order(2);
    book.get_snapshot(5, bids, asks);
    assert(bids[0].total_quantity == 50);

    std::cout << "All tests passed ✅\n";
    book.print_book();
    return 0;
}
