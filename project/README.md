# C++ Limit Order Book

**Souvik Kumar (23BCS10132)**

## Features

* **Core Operations:** Add, Cancel, and Amend orders.
* **Market Data:** Get aggregated Top-N snapshots of bids and asks.
* **State Display:** Print the current book state to the console.
* **Priority:** Maintains strict Price-Time (FIFO) priority for orders at the same price level.
* **High Performance:** $O(1)$ average time for order lookup, cancellation, and quantity-only amendments.
* **Low Latency:** Utilizes a C++17 `std::pmr::unsynchronized_pool_resource` memory pool to minimize heap allocations and improve cache-friendliness.

## How to Run

### Locally

1.  **Compile:**
    ```bash
    g++ -std=c++17 -I. -O2 -o order_book_app src/demo.cpp src/order_book.cpp
    ```

2.  **Run:**
    ```bash
    ./order_book_app
    ```

    On Windows (PowerShell/CMD):
    ```powershell
    .\order_book_app.exe
    ```

### Using Docker

1.  **Build the image:**
    ```bash
    docker build -t order-book .
    ```

2.  **Run the container:**
    ```bash
    docker run --rm order-book
    ```

## Project Directory Structure

```text
project/
├── include/
│   └── order_book.hpp # Main header file for the Order Book class
├── structs/
│   ├── order.hpp # Header file defining the Order struct
│   └── price_level.hpp # Header file defining the PriceLevel struct
├── src/
│   ├── order_book.cpp # Implementation of the Order Book class
│   └── demo.cpp # Demo application to showcase Order Book functionality
├── Dockerfile # Dockerfile for containerizing the application
├── order_book_app.exe # Windows build output (created after local build)
└── README.md # This README file
```
