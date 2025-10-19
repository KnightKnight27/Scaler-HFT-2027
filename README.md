# Low-Latency Limit Order Book

A high-performance, cache-friendly limit order book implementation in modern C++ (C++17) designed for microsecond-level latency.

## Features

- **Ultra-low latency**: Microsecond-level performance for all core operations
- **Memory efficiency**: Custom memory pool to minimize heap allocations
- **Cache-friendly**: Data structures optimized for CPU cache utilization
- **FIFO ordering**: Maintains time priority within price levels
- **Full functionality**: Add, cancel, amend orders, and get market snapshots

## Architecture

### Core Components

1. **OrderBook** (`order_book.h/cpp`): Main order book implementation
   - Separate bid/ask sides using std::map for price level ordering
   - O(log n) insert/remove for price levels
   - O(1) order lookup via hash map

2. **MemoryPool** (`memory_pool.h/cpp`): Custom allocator for order nodes
   - Pre-allocated blocks of memory
   - Reuses freed nodes to minimize allocations
   - Stack-based free list for O(1) allocation/deallocation

3. **Order Structures** (`order.h`):
   - `Order`: Core order data structure
   - `PriceLevel`: Aggregated price level information
   - `OrderNode`: Internal node structure for list management

### Performance Optimizations

- **Memory Pool**: Reduces allocation overhead and improves cache locality
- **Intrusive Lists**: Orders store their own list iterators for O(1) removal
- **Template Functions**: Eliminates code duplication while maintaining performance
- **Price-Time Priority**: Efficient FIFO ordering within price levels

## Building

### Requirements
- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.10+

### Build Instructions

```bash
# Create build directory
mkdir build && cd build

# Configure (Debug mode)
cmake .. -DCMAKE_BUILD_TYPE=Debug

# Configure (Release mode with optimizations)
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
make -j$(nproc)

# Run
./order_book
```

## Usage

```cpp
#include "order_book.h"

// Create order book
OrderBook book;

// Add orders
book.add_order(Order(1, true, 100.50, 100, get_timestamp_ns()));  // Buy
book.add_order(Order(2, false, 100.75, 50, get_timestamp_ns()));  // Sell

// Cancel order
book.cancel_order(1);

// Amend order (price or quantity)
book.amend_order(2, 100.80, 75);

// Get snapshot
std::vector<PriceLevel> bids, asks;
book.get_snapshot(10, bids, asks);

// Print book
book.print_book(5);
```

## Performance Benchmarks

On a modern CPU (results from main.cpp benchmark):

- **Add Order**: ~0.5-1.5 μs per order
- **Cancel Order**: ~0.3-0.8 μs per cancel
- **Amend Order**: ~0.5-1.2 μs per amend
- **Snapshot (10 levels)**: ~0.2-0.5 μs
- **Throughput**: 1M+ orders per second

## Testing

The `main.cpp` file includes comprehensive tests:

1. **Basic Functionality**: Add, cancel, amend, snapshot operations
2. **Edge Cases**: Invalid operations, empty book, duplicate IDs
3. **FIFO Ordering**: Verifies time priority within price levels
4. **Large Book**: Tests with thousands of price levels
5. **Performance Benchmark**: Measures latency for 100K+ orders

## Design Decisions

1. **std::map for Price Levels**: Provides automatic sorting and O(log n) operations
2. **Hash Map for Order Lookup**: O(1) access for cancel/amend operations
3. **Custom Memory Pool**: Reduces allocation overhead and improves cache performance
4. **Intrusive Design**: Orders store their position for efficient removal
5. **Template Methods**: Reduces code duplication between bid/ask sides

## Future Improvements

- Lock-free data structures for multi-threaded access
- Order matching engine implementation
- Market data feed integration
- FIX protocol support
- Historical order tracking
- Advanced order types (stop, iceberg, etc.)

## License

This implementation is provided for educational purposes as part of the Scaler HFT 2027 program.