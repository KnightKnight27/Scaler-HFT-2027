# **Low-Latency In-Memory Limit Order Book (C++17)**

## **Overview**

This project provides a single-file C++17 implementation of a high-performance, in-memory Limit Order Book (LOB). It is designed to simulate the core functionality of a financial exchange's order matching system, focusing on low-latency operations for adding, amending, and cancelling orders.

### **Key Features:**

* **Fast Operations**: Efficient add, amend, and cancel operations.  
* **FIFO Ordering**: Strict First-In-First-Out order priority is maintained within each price level.  
* **O(1) Order Lookup**: An unordered_map provides constant-time access to any order by its ID for fast modifications or cancellations.  
* **Cache-Friendly Memory Pool**: A custom memory pool is used for order entries to reduce heap allocation overhead, minimize memory fragmentation, and improve cache locality.  
* **Simple Matching Engine**: An optional but included matching engine executes trades when the book is crossed (best bid price is greater than or equal to the best ask price).

## **Files**

* order_book.cpp — A self-contained file with the core LOB implementation, including all necessary data structures and class definitions.  
* test_order_book.cpp — A simple demonstration and test program that showcases all the features of the OrderBook class.  
* README.md — This file.

## **Build and Usage**

### **Using the OrderBook Class in Your Project**

The order_book.cpp file is a self-contained implementation. To use the OrderBook class, you can include the .cpp file directly into your project.

**Example (my_app.cpp):**

```cpp
#include <iostream>  
#include <chrono>  
#include "order_book.cpp" // Include the implementation

// Helper to get a nanosecond timestamp  
uint64_t get_timestamp_ns() {  
    return std::chrono::duration_cast<std::chrono::nanoseconds>(  
        std::chrono::high_resolution_clock::now().time_since_epoch()  
    ).count();  
}

int main() {  
    // Instantiate the order book (true = enable matching engine)  
    OrderBook book(true);

    std::cout << "--- Initial Empty Book ---" << std::endl;  
    book.print_book();

    // Create and add a buy order  
    Order buy_order = {1, true, 99.50, 100, get_timestamp_ns()};  
    book.add_order(buy_order);  
    std::cout << "n--- Added Buy Order ID 1 ---" << std::endl;  
    book.print_book();

    // Create and add a sell order  
    Order sell_order = {2, false, 100.50, 50, get_timestamp_ns()};  
    book.add_order(sell_order);  
    std::cout << "n--- Added Sell Order ID 2 ---" << std::endl;  
    book.print_book();

    // Cancel the buy order  
    if (book.cancel_order(1)) {  
        std::cout << "n--- Cancelled Order ID 1 ---" << std::endl;  
        book.print_book();  
    }

    return 0;  
}
```

**Compile and run your application:**

```bash
g++ -std=c++17 -O2 -o my_app my_app.cpp  
./my_app
```

### **Running the Provided Test File**

To compile and run the comprehensive test file (test_order_book.cpp):

```bash
g++ -std=c++17 -O2 -o lob_test test_order_book.cpp  
./lob_test
```

## **Design Summary**

### **Price Levels**

The book is split into two sides, bids and asks, which are managed by std::map.

* **Bids**: std::map<double, PriceLevelNode*, std::greater<double>> — This keeps bid levels sorted from the highest price to the lowest, ensuring the best bid is always at the beginning.  
* **Asks**: std::map<double, PriceLevelNode*> — This keeps ask levels sorted from the lowest price to the highest, ensuring the best ask is always at the beginning.

This structure provides **O(log P)** complexity for finding or creating a price level, where P is the number of distinct price levels.

### **Orders within a Price Level**

Each PriceLevelNode contains a **doubly-linked list** of OrderEntry objects. This allows for:

* **FIFO Ordering**: New orders are appended to the tail of the list.  
* **O(1) Complexity**: Insertion and removal of an order from the list are constant-time operations once the order entry is located.

### **Order Lookup**

A hash map, std::unordered_map<uint64_t, OrderEntry*>, is used to store pointers to every active OrderEntry.

* This provides **O(1) average time complexity** for accessing any order by its order_id, which is crucial for high-performance cancel and amend operations.

### **Memory Pool**

To avoid the performance cost of frequent new and delete calls on the heap, a simple memory pool (OrderEntryPool) is implemented.

* It pre-allocates blocks of OrderEntry objects.  
* When an order is added, an entry is taken from a "free list".  
* When an order is cancelled, its entry is returned to the free list.  
* This strategy significantly reduces system call overhead and improves cache performance.

### **Amend Logic**

* **Price Change**: If an order's price is amended, its time priority is lost. This is handled as a cancel followed by a new add operation. The new order gets a fresh timestamp and is placed at the back of the queue at its new price level.  
* **Quantity Change**: If only the quantity changes, the update is done in-place to preserve the order's time priority. This is an O(1) operation.

## **Complexity**

| Operation | Time Complexity | Notes |
| :---- | :---- | :---- |
| **Add Order** | O(log P) | O(log P) to find the price level, O(1) to insert. |
| **Cancel Order** | O(1) | O(1) to find order, O(1) to remove from list. |
| **Amend Order** | O(1) / O(log P) | O(1) for quantity change; O(log P) for price change. |
| **Get Snapshot** | O(D) | D is the requested depth; iterates through maps. |

*P = number of distinct price levels on one side of the book.*

## **Future Optimizations**

* **Concurrency**: Implement lock-free data structures for use in a multi-threaded matching engine.  
* **Custom Data Structures**: Replace std::map with more specialized structures like B-trees or indexed skip lists for potentially flatter access times.  
* **Data Locality**: For dense price distributions, a flat array with binary search could outperform a map due to better data locality.  
* **Memory Compaction**: For services requiring extremely long uptime, implement memory recycling and compaction strategies for the memory pool.