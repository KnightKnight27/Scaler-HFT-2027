#include "order_book.hpp"
#include <iostream>
#include <chrono>
#include <cassert>

uint64_t get_current_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
}

void test_basic_operations() {
    std::cout << "\n=== Test 1: Basic Add and Print ===" << std::endl;
    OrderBook book;

    book.add_order({1, true, 100.50, 10, get_current_timestamp_ns()});
    book.add_order({2, true, 100.00, 20, get_current_timestamp_ns()});
    book.add_order({3, false, 101.00, 15, get_current_timestamp_ns()});
    book.add_order({4, false, 101.50, 25, get_current_timestamp_ns()});

    book.print_book(5);
}

void test_multiple_orders_same_price() {
    std::cout << "\n=== Test 2: Multiple Orders at Same Price ===" << std::endl;
    OrderBook book;

    book.add_order({1, true, 100.00, 10, get_current_timestamp_ns()});
    book.add_order({2, true, 100.00, 20, get_current_timestamp_ns()});
    book.add_order({3, true, 100.00, 15, get_current_timestamp_ns()});
    book.add_order({4, false, 101.00, 5, get_current_timestamp_ns()});
    book.add_order({5, false, 101.00, 10, get_current_timestamp_ns()});

    book.print_book(5);

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(5, bids, asks);

    assert(bids.size() == 1);
    assert(bids[0].price == 100.00);
    assert(bids[0].total_quantity == 45);
    assert(asks.size() == 1);
    assert(asks[0].price == 101.00);
    assert(asks[0].total_quantity == 15);

    std::cout << "✓ Aggregation test passed!" << std::endl;
}

void test_cancel_order() {
    std::cout << "\n=== Test 3: Cancel Order ===" << std::endl;
    OrderBook book;

    book.add_order({1, true, 100.00, 10, get_current_timestamp_ns()});
    book.add_order({2, true, 100.00, 20, get_current_timestamp_ns()});
    book.add_order({3, true, 99.00, 15, get_current_timestamp_ns()});

    std::cout << "Before cancel:" << std::endl;
    book.print_book(5);

    bool cancelled = book.cancel_order(2);
    assert(cancelled == true);

    std::cout << "After cancelling order 2:" << std::endl;
    book.print_book(5);

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(5, bids, asks);

    assert(bids[0].total_quantity == 10);

    bool cancelled_invalid = book.cancel_order(999);
    assert(cancelled_invalid == false);

    std::cout << "✓ Cancel test passed!" << std::endl;
}

void test_amend_quantity() {
    std::cout << "\n=== Test 4: Amend Order Quantity ===" << std::endl;
    OrderBook book;

    book.add_order({1, true, 100.00, 10, get_current_timestamp_ns()});
    book.add_order({2, true, 100.00, 20, get_current_timestamp_ns()});

    std::cout << "Before amend:" << std::endl;
    book.print_book(5);

    bool amended = book.amend_order(1, 100.00, 50);
    assert(amended == true);

    std::cout << "After amending order 1 quantity to 50:" << std::endl;
    book.print_book(5);

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(5, bids, asks);

    assert(bids[0].total_quantity == 70);

    std::cout << "✓ Amend quantity test passed!" << std::endl;
}

void test_amend_price() {
    std::cout << "\n=== Test 5: Amend Order Price ===" << std::endl;
    OrderBook book;

    book.add_order({1, true, 100.00, 10, get_current_timestamp_ns()});
    book.add_order({2, true, 99.00, 20, get_current_timestamp_ns()});

    std::cout << "Before amend:" << std::endl;
    book.print_book(5);

    bool amended = book.amend_order(1, 98.00, 10);
    assert(amended == true);

    std::cout << "After amending order 1 price to 98.00:" << std::endl;
    book.print_book(5);

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(5, bids, asks);

    assert(bids.size() == 2);
    assert(bids[0].price == 99.00);
    assert(bids[1].price == 98.00);

    std::cout << "✓ Amend price test passed!" << std::endl;
}

void test_snapshot_depth() {
    std::cout << "\n=== Test 6: Snapshot Depth ===" << std::endl;
    OrderBook book;

    for (int i = 0; i < 10; ++i) {
        book.add_order({static_cast<uint64_t>(i), true, 100.0 - i, 10, get_current_timestamp_ns()});
        book.add_order({static_cast<uint64_t>(i + 10), false, 101.0 + i, 10, get_current_timestamp_ns()});
    }

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(3, bids, asks);

    assert(bids.size() == 3);
    assert(asks.size() == 3);

    assert(bids[0].price == 100.0);
    assert(bids[1].price == 99.0);
    assert(bids[2].price == 98.0);

    assert(asks[0].price == 101.0);
    assert(asks[1].price == 102.0);
    assert(asks[2].price == 103.0);

    std::cout << "✓ Snapshot depth test passed!" << std::endl;
}

void test_performance() {
    std::cout << "\n=== Test 7: Performance Test ===" << std::endl;
    OrderBook book;

    const size_t num_orders = 100000;

    auto start = std::chrono::high_resolution_clock::now();

    for (size_t i = 0; i < num_orders; ++i) {
        bool is_buy = (i % 2 == 0);
        double price = is_buy ? (100.0 - (i % 100) * 0.01) : (100.0 + (i % 100) * 0.01);
        book.add_order({i, is_buy, price, 100, get_current_timestamp_ns()});
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    std::cout << "Added " << num_orders << " orders in " << duration.count() << " μs" << std::endl;
    std::cout << "Average: " << (duration.count() / static_cast<double>(num_orders)) << " μs per order" << std::endl;

    start = std::chrono::high_resolution_clock::now();
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(10, bids, asks);
    end = std::chrono::high_resolution_clock::now();
    duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    std::cout << "Snapshot (depth 10) took: " << duration.count() << " μs" << std::endl;

    start = std::chrono::high_resolution_clock::now();
    for (size_t i = 0; i < 1000; ++i) {
        book.cancel_order(i);
    }
    end = std::chrono::high_resolution_clock::now();
    duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    std::cout << "Cancelled 1000 orders in " << duration.count() << " μs" << std::endl;
    std::cout << "Average: " << (duration.count() / 1000.0) << " μs per cancel" << std::endl;
}

void test_edge_cases() {
    std::cout << "\n=== Test 8: Edge Cases ===" << std::endl;
    OrderBook book;

    bool result = book.cancel_order(999);
    assert(result == false);
    std::cout << "✓ Cancel non-existent order handled" << std::endl;

    result = book.amend_order(999, 100.0, 10);
    assert(result == false);
    std::cout << "✓ Amend non-existent order handled" << std::endl;

    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(10, bids, asks);
    assert(bids.empty() && asks.empty());
    std::cout << "✓ Empty book snapshot handled" << std::endl;

    book.add_order({1, true, 100.0, 10, get_current_timestamp_ns()});
    book.cancel_order(1);
    book.get_snapshot(10, bids, asks);
    assert(bids.empty());
    std::cout << "✓ Price level removed after all orders cancelled" << std::endl;
}

int main() {
    std::cout << "==================================" << std::endl;
    std::cout << "  Limit Order Book - Test Suite" << std::endl;
    std::cout << "==================================" << std::endl;

    test_basic_operations();
    test_multiple_orders_same_price();
    test_cancel_order();
    test_amend_quantity();
    test_amend_price();
    test_snapshot_depth();
    test_edge_cases();
    test_performance();

    std::cout << "\n==================================" << std::endl;
    std::cout << "  All tests passed! ✓" << std::endl;
    std::cout << "==================================" << std::endl;

    return 0;
}
