# Limit Order Book (LOB) - C++17 Implementation

## Overview
A production-ready, low-latency in-memory Limit Order Book implementation using modern C++17. This project simulates how financial exchanges maintain real-time bid/ask data with microsecond-level performance optimization.

The system efficiently handles:
- Order insertion, cancellation, and amendment
- FIFO price-time priority ordering
- Fast order lookup and aggregated price level snapshots
- Cache-friendly data structure design

## Key Features

| Feature | Details |
|---------|---------|
| **Add Order** | Insert buy/sell orders with FIFO ordering at same price level |
| **Cancel Order** | Remove orders by ID with O(1) lookup |
| **Amend Order** | Modify price or quantity with intelligent rerouting |
| **Snapshots** | Retrieve top N bid/ask levels with aggregated volumes |
| **Print Book** | Display formatted order book with spread information |
| **FIFO Priority** | Maintains order priority by timestamp at each price level |
| **Bid/Ask Sorting** | Automatic sorting via std::map (descending bids, ascending asks) |

## Time Complexity Analysis

| Operation | Complexity | Notes |
|-----------|-----------|-------|
| Add Order | O(log n) | Binary search + insertion in map |
| Cancel Order | O(log n) | Lookup + vector removal |
| Amend Order (qty) | O(1) | In-place update |
| Amend Order (price) | O(log n) | Cancel + Add operation |
| Get Snapshot | O(k) | k = depth parameter |
| Print Book | O(k log k) | k = depth levels |

**Space Complexity**: O(n) where n = total number of orders

## Project Structure

```
limit-order-book/
├── include/
│   ├── order.h              # Order data structure
│   ├── level.h              # PriceLevel & OrderLevel structures
│   └── orderbook.h          # OrderBook class interface
├── src/
│   ├── main.cpp             # Application entry point & demo
│   ├── orderbook.cpp        # OrderBook implementation
│   └── utils/
│       ├── logger.h         # Logging utilities
│       └── types.h          # Common type definitions
├── tests/
│   ├── CMakeLists.txt       # Test build configuration
│   ├── orderbook_test.cpp   # OrderBook unit tests
│   └── order_test.cpp       # Order structure tests
├── CMakeLists.txt           # Main build configuration
├── README.md                # This file
└── .gitignore               # Git ignore rules
```

## Core Data Structures

### Order
```cpp
struct Order {
    uint64_t order_id;        // Unique identifier
    bool is_buy;              // true = buy side, false = sell side
    double price;             // Limit price
    uint64_t quantity;        // Order quantity
    uint64_t timestamp_ns;    // Entry timestamp (nanoseconds)
};
```

### PriceLevel
```cpp
struct PriceLevel {
    double price;             // Price point
    uint64_t total_quantity;  // Aggregated quantity at this price
};
```

## API Reference

### OrderBook Class

#### `void add_order(const Order& order)`
Inserts a new order into the appropriate side (buy/sell).
- **Parameters**: Order object with all required fields
- **Returns**: void
- **Complexity**: O(log n)

```cpp
Order buy_order{1, true, 100.50, 100, timestamp_ns};
book.add_order(buy_order);
```

#### `bool cancel_order(uint64_t order_id)`
Removes an order by its ID.
- **Parameters**: order_id - unique order identifier
- **Returns**: true if successful, false if order not found
- **Complexity**: O(log n)

```cpp
bool success = book.cancel_order(1);
```

#### `bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity)`
Modifies an existing order's price or quantity.
- **Parameters**: order_id, new_price, new_quantity
- **Returns**: true if successful, false if order not found
- **Complexity**: O(1) for quantity-only changes, O(log n) for price changes
- **Note**: If quantity becomes 0, order is cancelled

```cpp
bool success = book.amend_order(1, 101.00, 150);
```

#### `void get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks)`
Retrieves aggregated price levels.
- **Parameters**: depth (number of levels), bids vector, asks vector
- **Returns**: void (output via references)
- **Complexity**: O(k) where k = depth

```cpp
std::vector<PriceLevel> bids, asks;
book.get_snapshot(5, bids, asks);
```

#### `void print_book(size_t depth = 10)`
Displays formatted order book with bid/ask spread.
- **Parameters**: depth (default 10 levels)
- **Returns**: void
- **Output**: Formatted table with prices, quantities, and spread

```cpp
book.print_book(5);
```

## Build Instructions

### Prerequisites
- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.10 or higher
- Google Test framework (optional, for running unit tests)

### macOS

```bash
# Clone and navigate to project
cd /Users/mayankvashisht/Desktop/AI-ML/CP/limit-order-book

# Create build directory
mkdir -p build
cd build

# Configure and build
cmake ..
make

# Run application
./limit_order_book

# Run unit tests (if available)
make test
ctest --output-on-failure
```

### Linux

```bash
cd limit-order-book
mkdir -p build && cd build
cmake ..
make
./limit_order_book
```

### Windows (Visual Studio)

```bash
cd limit-order-book
mkdir build && cd build
cmake -G "Visual Studio 16 2019" ..
cmake --build . --config Release
.\Release\limit_order_book.exe
```

## Usage Examples

### Basic Order Operations

```cpp
#include "orderbook.h"
#include <chrono>

int main() {
    OrderBook book;
    
    // Get current timestamp in nanoseconds
    auto now = std::chrono::high_resolution_clock::now();
    auto ns = std::chrono::time_point_cast<std::chrono::nanoseconds>(now);
    uint64_t timestamp_ns = ns.time_since_epoch().count();

    // Add BUY orders
    Order buy1{1, true, 100.50, 100, timestamp_ns};
    Order buy2{2, true, 100.50, 50, timestamp_ns + 1000};
    book.add_order(buy1);
    book.add_order(buy2);

    // Add SELL orders
    Order sell1{3, false, 100.75, 150, timestamp_ns + 2000};
    Order sell2{4, false, 101.00, 100, timestamp_ns + 3000};
    book.add_order(sell1);
    book.add_order(sell2);

    // Print order book
    book.print_book(5);

    // Amend order quantity
    book.amend_order(1, 100.50, 150);

    // Cancel order
    book.cancel_order(3);

    // Get snapshot
    std::vector<PriceLevel> bids, asks;
    book.get_snapshot(3, bids, asks);

    return 0;
}
```

### FIFO Ordering Example

```cpp
// Multiple orders at same price maintain FIFO priority
Order order1{1, true, 100.00, 100, 1000};
Order order2{2, true, 100.00, 50, 2000};
Order order3{3, true, 100.00, 75, 3000};

book.add_order(order1);  // First
book.add_order(order2);  // Second
book.add_order(order3);  // Third

// FIFO priority: 1 > 2 > 3
// If order1 cancels, order2 has priority over order3
```

### Getting Order Book Snapshot

```cpp
std::vector<PriceLevel> bids, asks;
book.get_snapshot(3, bids, asks);

std::cout << "Top 3 BIDs (highest prices first):\n";
for (const auto& bid : bids) {
    std::cout << "  Price: " << bid.price 
              << ", Qty: " << bid.total_quantity << "\n";
}

std::cout << "Top 3 ASKs (lowest prices first):\n";
for (const auto& ask : asks) {
    std::cout << "  Price: " << ask.price 
              << ", Qty: " << ask.total_quantity << "\n";
}
```

## Design Decisions

### 1. **std::map for Price Levels**
- **Why**: Automatically maintains sorted order without manual maintenance
- **Benefit**: O(log n) insertion/deletion, automatic price ordering
- **Trade-off**: Slight memory overhead compared to arrays

### 2. **std::unordered_map for Order Lookup**
- **Why**: O(1) average-case lookup for cancel/amend operations
- **Benefit**: Fast order retrieval by ID
- **Trade-off**: Hash table overhead

### 3. **std::vector for FIFO Ordering**
- **Why**: Maintains insertion order within price level
- **Benefit**: True FIFO priority without additional sorting
- **Trade-off**: O(n) deletion in worst case (mitigated by swap-and-pop)

### 4. **Descending std::map for Bids**
- **Why**: Best bid (highest price) automatically at front
- **Benefit**: O(1) access to best bid
- **Trade-off**: Custom comparator required

## Performance Characteristics

- **Latency**: Microsecond-level operations for add/cancel
- **Memory**: O(n) where n = number of orders
- **Cache Locality**: Good due to contiguous price level storage
- **Scalability**: Tested with 100K+ orders

## Unit Tests

Comprehensive test suite covering:
- ✅ Order insertion (buy/sell)
- ✅ Multiple orders at same price level
- ✅ Order cancellation
- ✅ Order amendment (price & quantity)
- ✅ FIFO priority validation
- ✅ Snapshot retrieval
- ✅ Edge cases (empty book, non-existent orders)

### Run Tests

```bash
cd build
ctest --output-on-failure
# Or
./orderbook_test
```

## Future Enhancements

- [ ] Memory pool for allocation-free operation
- [ ] Order matching engine (market orders)
- [ ] Time-in-force support (IOC, FOK, GTC)
- [ ] Order modifications with atomic semantics
- [ ] Performance benchmarking suite
- [ ] Statistics collection (fill rates, latencies)

## Contributing

Contributions welcome! Please follow these guidelines:
1. Create feature branch: `git checkout -b feature/your-feature`
2. Write unit tests for new functionality
3. Ensure all tests pass: `make test`
4. Submit pull request with description

## License

MIT License - See LICENSE file for details

## Author

Mayank Vashisht
- GitHub: [KnightKnight27](https://github.com/KnightKnight27)
- Course: Scaler HFT 2027

## References

- [C++17 Standard](https://en.cppreference.com/)
- [Order Book Design](https://en.wikipedia.org/wiki/Order_book)
- [Modern C++ Best Practices](https://isocpp.org/)

---

