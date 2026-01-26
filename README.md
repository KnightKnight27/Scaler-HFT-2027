# Ultra-Low Latency Market Data System (C++17)

Highly optimized real-time market data publishing system designed for High-Frequency Trading (HFT) environments. This project demonstrates extreme performance engineering using lock-free primitives and shared memory.

## 🚀 Performance Highlights

| Transport Mechanism | Observed Latency |
| :--- | :--- |
| **Shared Memory (SPSC)** | **< 5,000 ns** |
| **TCP Loopback** | **~150,000 ns** |

*Note: Shared memory is ~30x faster than TCP loopback by bypassing the OS networking stack.*

## 🛠 Tech Stack & Optimizations

- **Modern C++ (C++17)**: Leveraging strong typing and modern memory management.
- **Lock-Free SPSC Ring Buffer**: Single Producer, Single Consumer queue using `std::atomic` with `memory_order_acquire/release`. Zero mutexes, zero blocking.
- **Cache-Line Alignment**: Used `alignas(64)` to prevent **False Sharing**, ensuring producer and consumer indices live on separate cache lines.
- **Zero-Copy Serialization**: Binary packets for Shared Memory to avoid overhead.
- **TCP_NODELAY**: Nagle's algorithm disabled for the TCP channel to ensure immediate packet transmission.
- **CPU Affinity**: Thread pinning (Linux) to minimize context switches and maximize L1/L2 cache locality.
- **`fmt` Library**: High-performance logging to avoid `std::ostream` bottlenecks.

## 🏗 Project Architecture

```mermaid
graph TD
    subgraph Process A: Publisher
        GEN[Data Generator] --> TCP_S[TCP Server]
        GEN --> SHM_W[SHM Writer]
    end

    subgraph Process B: SHM Consumer
        SHM_W -->|Lock-Free Ring Buffer| SHM_R[SHM Reader]
        SHM_R --> LOG_B[FMT Logger]
    end

    subgraph Process C: TCP Consumer
        TCP_S -->|Loopback Socket| TCP_R[TCP Client]
        TCP_R --> LOG_C[FMT Logger]
    end
```

## 🛠 Installation & Build

### Prerequisites
- CMake 3.10+
- Boost (system)
- fmt library
- nlohmann_json

### Build
```bash
mkdir build && cd build
cmake ..
make
```

## 🏃 Running the System

1. **Start Publisher**: `./build/publisher`
2. **Start SHM Consumer**: `./build/shm_consumer`
3. **Start TCP Consumer**: `./build/tcp_consumer`

## 📊 Benchmarking Results
The system provides real-time latency calculation printed to the console:
`[SHM] [timestamp] RELIANCE BID=2850.25 ASK=2850.75 (Latency: 1450 ns)`

---
**Developed for Scaler-HFT-2027 Excellence.**
