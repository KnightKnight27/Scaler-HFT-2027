#include <iostream>
#include <chrono>
#include <iomanip>
#include "order_book.h"

// get current timestamp in nanoseconds
uint64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

// helper to print order details
void print_order(const Order& order) {
    std::cout << "Order ID: " << order.order_id
              << " | Side: " << (order.is_buy ? "BUY " : "SELL")
              << " | Price: " << std::fixed << std::setprecision(2) << order.price
              << " | Qty: " << order.quantity << "\n";
}

// print separator line
void print_separator() {
    std::cout << "----------------------------------------\n";
}
