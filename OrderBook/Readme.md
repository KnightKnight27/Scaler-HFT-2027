# ⚡ Scaler-HFT-2027 — In-Memory Limit Order Book (C++17)

A **low-latency in-memory Limit Order Book** implemented in **modern C++17**.  
Simulates how financial exchanges maintain real-time bid/ask data efficiently, supporting core order operations with microsecond-level performance.

---

## 🎯 **Assignment Objective**

Design and implement a **Limit Order Book** that:
- Maintains **bid and ask sides** efficiently
- Supports **add**, **cancel**, and **amend** operations
- Provides **aggregated snapshots** up to N depth
- Is **cache-friendly** and minimizes heap allocations  
  (Bonus: use a memory pool if desired)

---
# Documentation and build instructions

## 💾 **Data Model**

### `Order`
```cpp
struct Order {
    uint64_t order_id;     // Unique order identifier
    bool is_buy;           // true = buy, false = sell
    double price;          // Limit price
    uint64_t quantity;     // Remaining quantity
    uint64_t timestamp_ns; // Timestamp in nanoseconds
};
````

### `PriceLevel`

Represents a price level with total aggregated quantity.

```cpp
struct PriceLevel {
    double price;
    uint64_t total_quantity;
};
```

---

## ⚙️ **Core Functionalities**

| Operation          | Description                                              |
| ------------------ | -------------------------------------------------------- |
| **add_order()**    | Inserts a new order (maintains FIFO at same price level) |
| **cancel_order()** | Cancels existing order by ID                             |
| **amend_order()**  | Updates price/quantity (price change = cancel + add)     |
| **get_snapshot()** | Returns top N bid & ask levels (aggregated)              |
| **print_book()**   | Displays current book state in a formatted table         |

---

## 🧩 **Algorithm & Data Structures**

| Component            | Implementation                                                                                                         |
| -------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| **Order storage**    | `std::list<Order>` (for FIFO order queue)                                                                              |
| **Price levels**     | `std::map<double, std::list<Order>>` for asks, and `std::map<double, std::list<Order>, std::greater<double>>` for bids |
| **Order lookup**     | `std::unordered_map<uint64_t, Order*>` for O(1) access to cancel/amend                                                 |
| **Cache efficiency** | Avoids frequent allocations; uses in-place storage in STL containers                                                   |

---

## 🧪 **Tested Scenarios**

✅ Add multiple buy/sell orders
✅ Aggregate same-price orders
✅ Amend quantity and reprice orders
✅ Cancel and remove empty price levels
✅ Retrieve top-N level snapshots

---

## 🛠️ **Build Instructions**

### Option 1 — Using `g++`

```bash
g++ -std=c++17 -O2 -Iinclude src/order_book.cpp tests/test_order_book.cpp -o test_book
```

### Option 2 — Using `CMake`

```bash
mkdir build && cd build
cmake ..
make
```

---

## ▶️ **Run the Tests**

```bash
./test_book
```

**Expected Output:**

```
All tests passed ✅

------ ORDER BOOK (Top 10) ------
ASK_QTY     | ASK_PRICE   || BID_PRICE   | BID_QTY
---------------------------------------------------------
25           | 101.500000  || 100.500000  | 50
15           | 101.000000  || 
```

---

## 🧮 **Sample Test Code**

```cpp
OrderBook book;

book.add_order({1, true, 100.5, 10, 1000});
book.add_order({2, true, 100.5, 20, 1001});
book.add_order({3, false, 101.0, 15, 1002});
book.add_order({4, false, 101.5, 25, 1003});

book.amend_order(1, 100.5, 50);
book.cancel_order(2);

book.print_book();
```

---

## 🚀 **Performance Considerations**

* **O(1)** cancel/amend lookup via `unordered_map`
* **O(log N)** price level insertions via `map`
* FIFO maintained using `list`
* Minimal data copying (references & in-place updates)

---

## 🧠 **Future Enhancements**

* 🔁 Matching engine (execute trades when `best_bid >= best_ask`)
* 💾 Persistent trade/order logging
* ⚡ Custom memory pool for ultra-low latency
* 🧪 Google Benchmark integration for microsecond profiling

---

## 👨‍💻 **Author**

Developed by **Rohith Thirunagari**
Scaler School of Technology — *High Frequency Trading Module (2027)*

---

> ⚡ *"Designed for low latency, built for precision."*

```