#include <iostream>
#include "orderbook.h"

int main() {
    OrderBook orderBook;

    // Demonstrating adding orders
    orderBook.addOrder(Order{1, true, 100.0, 10, 123456789});
    orderBook.addOrder(Order{2, false, 101.0, 5, 123456790});
    
    // Displaying the order book snapshot
    std::cout << "Order Book Snapshot:\n";
    orderBook.printOrderBook();

    // Demonstrating amending an order
    orderBook.amendOrder(1, 100.0, 15);
    std::cout << "\nAfter amending order 1:\n";
    orderBook.printOrderBook();

    // Demonstrating canceling an order
    orderBook.cancelOrder(2);
    std::cout << "\nAfter canceling order 2:\n";
    orderBook.printOrderBook();

    return 0;
}