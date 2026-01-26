## Low-Latency Market Data System

This project is a high-performance market data distribution simulator using  **Modern C++ (C++17)** . It demonstrates two distinct IPC paths: a zero-copy **Shared Memory (mmap)** path and a **TCP Loopback** path.

### Key Features

* **Lock-Free SPSC Queue:** Single Producer Single Consumer ring buffer with cache-line alignment (`alignas(64)`) to prevent false sharing.
* **RDTSC Clock:** Optimized nanosecond timing using hardware TSC cycles to avoid kernel syscall overhead.
* **Boost.Asio:** High-performance TCP networking with `TCP_NODELAY` enabled.
* **CPU Pinning:** Native thread affinity to isolate processes on specific cores for jitter reduction.
* **Zero-Allocation Serialization:** Uses `fmt` for fast, stack-based JSON construction.


### Build & Run

**Bash**

```
# 1. Build the project
mkdir build && cd build
cmake ..
make

# 2. Run Publisher (Starts first)
./publisher

# 3. Run Consumers (In separate terminals)
./shm_consumer
./tcp_consumer
```
