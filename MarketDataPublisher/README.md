# Market Data Publisher System
**Author**: Souvik Kumar [23BCS10132]


A low-latency C++ market data publishing system that simulates an exchange, distributing quotes via:
1.  **Shared Memory (SHM)**: Using a lock-free Single-Producer Single-Consumer (SPSC) Ring Buffer.
2.  **TCP Loopback**: Using `std::atomic` and non-blocking Asio (standalone).

## Features
-   **Lock-Free IPC**: Custom SPSC Ring Buffer with `std::atomic` (release/acquire) and `alignas(64)` to prevent false sharing.
-   **Low Latency**: Stdout buffering disabled (`_IONBF`), `TCP_NODELAY` enabled.
-   **Modern C++**: C++17 standard.
-   **Dependencies**: managed via CMake `FetchContent`:
    -   `fmt` (Fast logging)
    -   `nlohmann_json` (JSON serialization)
    -   `asio` (Standalone networking)

## Architecture
-   **Publisher**: Generates random walk data for 'RELIANCE', updates SHM, and broadcasts JSON over TCP `127.0.0.1:8080`.
-   **Consumer SHM**: Maps the shared memory segment `/market_data_shm` and polls for updates.
-   **Consumer TCP**: Connects to the publisher and logs received JSON messages.

## Build Instructions
### Prerequisites
-   C++17 compliant compiler (GCC/Clang)
-   CMake 3.14+

### Build
**Option 1: Automated Script (Recommended)**
```bash
./build.sh
```

**Option 2: Manual CMake**
```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## Running the System

### Automated Verification
Run the helper script to launch all processes and observe output:
```bash
./run_verification.sh
```

### Manual Run
```bash
# Terminal 1: Publisher
./build/publisher

# Terminal 2: SHM Consumer
./build/consumer_shm

# Terminal 3: TCP Consumer
./build/consumer_tcp
```

### Performance Mode (CPU Isolation)
Pin processes to specific CPU cores (0, 1, 2) for reduced context switching:
```bash
sudo ./run_optimized.sh
```
*(Note: sudo may be required for scheduling priority, though usually taskset works with user privileges for affinity)*


## Code Structure
-   `common/`: Shared headers (`message.h`, `ring_buffer.h`, `cpu_utils.h`).
-   `publisher/`: Publisher implementation (Pins to Core 0).
-   `consumer_shm/`: Shared Memory consumer (Pins to Core 1).
-   `consumer_tcp/`: TCP consumer (Pins to Core 2).

## Advanced Performance Features
1.  **CPU Pinning**: Processes explicitly pin themselves to cores 0, 1, and 2 using `pthread_setaffinity_np` (Defined in `common/cpu_utils.h`).
2.  **TCP Tuning**:
    -   `TCP_NODELAY` (Disable Nagle).
    -   `TCP_QUICKACK` (Linux specific, reduce ACK latency).
    -   Increased Send/Recv Buffer sizes (64KB).
3.  **Kernel Tuning**: Use `sudo ./set_latency_tuning.sh` to apply system-wide sysctl optimizations (low_latency mode, window scaling, max buffers).
