# Low-Latency Market Data Publishing System

A high-performance market data distribution system in C++17, demonstrating:
- **TCP loopback** with FlatBuffers (zero-copy serialization)
- **Shared Memory (mmap)** with lock-free SPSC ring buffer
- **Nanosecond timestamps** using optimized clocks

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    PUBLISHER (Process A)                    │
│         Generates market data for instrument RELIANCE       │
└──────────────────────┬──────────────────┬───────────────────┘
                       │                  │
          TCP (FlatBuffers)         mmap (binary)
          127.0.0.1:9000           /dev/shm/market_data
                       │                  │
                       ▼                  ▼
         ┌─────────────────┐    ┌─────────────────┐
         │  TCP Consumer   │    │  SHM Consumer   │
         │   (Process C)   │    │   (Process B)   │
         └─────────────────┘    └─────────────────┘
```

## Log Output Format

Both consumers log in the format specified by project requirements:
```
[12:34:56.123456789] RELIANCE BID=2850.25 ASK=2850.75
```

## Build

```bash
cd market_system
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

## Run

### Option 1: Quick Start (using launch script)
```bash
cd market_system
./launch.sh
```

### Option 2: Manual Launch (3 terminals)

**Terminal 1 - Publisher:**
```bash
rm -f /dev/shm/market_data
./build/publisher
```

**Terminal 2 - SHM Consumer:**
```bash
./build/shm_consumer
```

**Terminal 3 - TCP Consumer:**
```bash
./build/tcp_consumer
```

Press `Ctrl+C` to stop any process.

## Performance Tuning

### 1. Run the tuning script (requires root)
```bash
sudo ./tune.sh
```

This script:
- Disables CPU frequency scaling (sets performance governor)
- Increases network buffer sizes
- Enables TCP low-latency mode
- Disables ASLR for consistent memory layout

### 2. CPU Affinity (Pin processes to specific cores)
```bash
# Pin publisher to CPU 0
PUBLISHER_CPU=0 ./build/publisher

# Pin SHM consumer to CPU 1  
SHM_CONSUMER_CPU=1 ./build/shm_consumer

# Pin TCP consumer to CPU 2
TCP_CONSUMER_CPU=2 ./build/tcp_consumer
```

### 3. NUMA Optimization (multi-socket systems)
```bash
NUMA_NODE=0 PUBLISHER_CPU=0 ./build/publisher
NUMA_NODE=0 SHM_CONSUMER_CPU=1 ./build/shm_consumer
```

### 4. Manual Kernel Tuning
```bash
# Increase network buffers
sudo sysctl -w net.core.rmem_max=16777216
sudo sysctl -w net.core.wmem_max=16777216
sudo sysctl -w net.ipv4.tcp_rmem="4096 87380 16777216"
sudo sysctl -w net.ipv4.tcp_wmem="4096 87380 16777216"

# Enable TCP low latency
sudo sysctl -w net.ipv4.tcp_low_latency=1

# Disable CPU frequency scaling
echo performance | sudo tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor
```

## Key Optimizations

| Feature | Implementation |
|---------|---------------|
| **Serialization** | FlatBuffers (TCP) - zero-copy, no parsing overhead |
| **Ring Buffer** | Lock-free SPSC with `std::atomic` acquire/release |
| **Cache** | 64-byte alignment to prevent false sharing |
| **TCP** | `TCP_NODELAY` (Nagle disabled), non-blocking I/O |
| **Clock** | RDTSC (~20 cycles) for low-overhead timestamps |
| **Affinity** | pthread CPU pinning, NUMA-aware allocation |
| **Compiler** | `-O3 -march=native -flto` (Link-Time Optimization) |
| **Logging** | `fmt` library (no std::cout) |

## Files

```
market_system/
├── CMakeLists.txt
├── launch.sh              # Quick-start launcher
├── tune.sh               # Performance tuning script
├── include/
│   ├── cycle_clock.hpp   # RDTSC-based timestamps
│   ├── shm_ring.hpp      # Lock-free SPSC ring buffer
│   ├── thread_affinity.hpp # CPU/NUMA pinning
│   ├── quote.fbs         # FlatBuffers schema
│   └── quote_generated.h # Generated FlatBuffers code
└── src/
    ├── cycle_clock.cpp   # Clock calibration
    ├── shm_ring.cpp      # mmap implementation
    ├── publisher.cpp     # Process A: data generator
    ├── shm_consumer.cpp  # Process B: SHM reader
    └── tcp_consumer.cpp  # Process C: TCP reader
```

## Requirements

- C++17 compiler (GCC 7+ / Clang 6+)
- CMake 3.14+
- Boost (Asio)
- fmt library
- FlatBuffers
- Linux (for mmap/shm_open, RDTSC)

## Expected Performance

| Path | Typical Latency |
|------|-----------------|
| **SHM** | ~200-500 ns (p50) |
| **TCP** | ~5-15 μs (p50) |

*Results vary based on hardware, kernel config, and CPU load.*
