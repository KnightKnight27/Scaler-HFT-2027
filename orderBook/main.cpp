#include "order_book.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <iomanip>

using namespace std;

uint64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

void run_test_scenario() {
    cout << "--- Starting Limit Order Book Simulation ---" << endl;
    OrderBook book;

    book.add_order({1001, true, 100.50, 50, now_ns()});
    book.add_order({1002, true, 100.00, 100, now_ns()});
    this_thread::sleep_for(chrono::milliseconds(1)); 
    book.add_order({1003, true, 100.50, 75, now_ns()});

    book.add_order({2001, false, 101.50, 200, now_ns()});
    book.add_order({2002, false, 102.00, 150, now_ns()});
    this_thread::sleep_for(chrono::milliseconds(1));
    book.add_order({2003, false, 101.50, 100, now_ns()});

    book.print_book(5);

    cout << "\n--- Step 2: Canceling Order 1003 (Bid at 100.50) ---" << endl;
    book.cancel_order(1003); 

    cout << "Attempting to cancel non-existent order 9999: " << (book.cancel_order(9999) ? "Success" : "Failed (Expected)") << endl;

    book.print_book(5);

    cout << "\n--- Step 3a: Amending Order 2002 Quantity (150 -> 250) ---" << endl;
    book.amend_order(2002, 102.00, 250);

    cout << "\n--- Step 3b: Amending Order 1002 Price (100.00 -> 100.80) ---" << endl;
    book.amend_order(1002, 100.80, 100);

    book.print_book(5);

    cout << "\n--- Step 4: Canceling all orders at 100.50 (Order 1001) ---" << endl;
    book.cancel_order(1001);

    book.print_book(5);
}

int main() {
    cout << fixed << setprecision(2);
    run_test_scenario();
    return 0;
}