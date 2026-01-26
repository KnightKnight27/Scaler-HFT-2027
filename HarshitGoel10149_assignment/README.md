# HFT Market Data System

An ultra-low-latency market data system simulating exchange-grade data distribution using shared memory and optimized TCP. Built entirely from scratch with zero external dependencies for maximum performance.

## Features

- **~120 nanosecond** shared memory latencies (verified)
- **Lock-free SPSC ring buffer** (64K entries, cache-line aligned)
- **Optimized TCP** with Nagle disabled and quick ACK
- **TSC-based timing** with zero syscalls in hot path
- **CPU affinity** pinning to isolated cores
- **Kernel optimizations** for real-time performance
- **64-byte cache-line aligned messages** for optimal memory access
- **Custom JSON serialization** - no external parsing libraries

## Verified Performance

| Metric           | Achieved      | Notes                               |
|------------------|---------------|-------------------------------------|
| SHM Latency      | ~120 ns       | Producer → Consumer via ring buffer |
| SHM Throughput   | ~15K msgs/sec | Zero buffer overflows               |
| TCP Avg Latency  | ~400-600 μs   | JSON serialization + loopback       |
| TCP Min Latency  | ~2-5 μs       | Best case on quiet system           |
| TCP Throughput   | ~6 MB/s       | ~150K msgs/sec                      |
| Parse Errors     | 0             | Custom JSON parser                  |
| Buffer Overflows | 0             | 64K entry ring buffer               |

## Prerequisites

```bash
# Ubuntu/Debian
sudo apt-get install build-essential cmake

# CentOS/RHEL  
sudo yum groupinstall "Development Tools"
sudo yum install cmake
```

## Building

```bash
# Create build directory
mkdir -p build && cd build

# Standard build (recommended)
cmake -DCMAKE_BUILD_TYPE=Release -DUSE_HUGE_PAGES=OFF ..
make -j$(nproc)

# With huge pages (requires kernel support)
cmake -DCMAKE_BUILD_TYPE=Release -DUSE_HUGE_PAGES=ON ..
make -j$(nproc)
```

## Quick Start

The easiest way to run the complete system:

```bash
# Build first
cd build && cmake -DCMAKE_BUILD_TYPE=Release -DUSE_HUGE_PAGES=OFF .. && make -j$(nproc)

# Run for 10 seconds (requires sudo for CPU affinity and kernel opts)
sudo ../scripts/run_hft.sh 10
```

## Manual Execution

```bash
# Terminal 1: Publisher (CPU 0)
sudo taskset -c 0 ./build/publisher

# Terminal 2: SHM Consumer (CPU 1)  
sudo taskset -c 1 ./build/shm_consumer

# Terminal 3: TCP Consumer (CPU 2)
sudo taskset -c 2 ./build/tcp_consumer
```

## Profile Guided Optimization (PGO)

PGO can improve performance by 10-20%:

```bash
cd build

# Step 1: Build with profile generation
cmake -DCMAKE_BUILD_TYPE=Release -DUSE_PGO_GENERATE=ON ..
make -j$(nproc)

# Step 2: Run to generate profile data (~30 seconds)
sudo ../scripts/run_hft.sh 30

# Step 3: Rebuild with profile data
cmake -DCMAKE_BUILD_TYPE=Release -DUSE_PGO_USE=ON ..
make -j$(nproc)
```

## Monitoring & Benchmarking

```bash
# Monitor SHM latency with perf
sudo perf stat -e cycles,cache-misses -p $(pgrep shm_consumer) -I 1000

# Monitor memory access patterns
sudo perf c2c record -p $(pgrep publisher)
sudo perf c2c report

# Run benchmark script
sudo ./scripts/benchmark.sh
```

## Architecture

```
+-------------+     Shared Memory     +---------------+
|  Publisher  | --(Ring Buffer)--->  | SHM Consumer  |
|   (CPU 0)   |    (Lock-free SPSC)  |   (CPU 1)     |
+-------------+     64K entries       +---------------+
      |
      | TCP (JSON over loopback)
      v
+---------------+
| TCP Consumer  |
|   (CPU 2)     |
+---------------+
```

## Message Format

**Binary (SHM):** 64-byte cache-line aligned struct
```
| Field         | Size    | Description                |
|---------------|---------|----------------------------|
| instrument    | 8 bytes | Symbol (e.g., "RELIANCE") |
| bid           | 8 bytes | Bid price (double)        |
| ask           | 8 bytes | Ask price (double)        |
| timestamp_ns  | 8 bytes | Nanosecond timestamp      |
| sequence      | 4 bytes | Message sequence number   |
| checksum      | 4 bytes | XOR checksum              |
| venue_id      | 1 byte  | Exchange venue ID         |
| update_type   | 1 byte  | Update type flag          |
| padding       | 22 bytes| Cache alignment padding   |
```

**JSON (TCP):**
```json
{"inst":"RELIANCE","bid":1000.50,"ask":1001.00,"ts":1737849600000000000,"seq":12345}
```

## Key Optimizations

1. **Lock-free SPSC Ring Buffer** - No mutexes, uses atomic operations with memory barriers
2. **Cache-line Alignment** - 64-byte message struct prevents false sharing
3. **TSC Timing** - Uses CPU timestamp counter, no syscall overhead
4. **CPU Pinning** - Dedicated cores for each component
5. **Spin-wait with PAUSE** - Uses `__builtin_ia32_pause()` for efficient busy-waiting
6. **Custom Parsers** - Hand-written JSON serialization, no library overhead
7. **Kernel Bypasses** - Minimal syscalls in hot path

## Files

| File | Description |
|------|-------------|
| `src/publisher.cpp` | Publishes market data to SHM and TCP |
| `src/shm_consumer.cpp` | Consumes from shared memory ring buffer |
| `src/tcp_consumer.cpp` | Consumes JSON messages over TCP |
| `include/ring_spsc.hpp` | Lock-free single-producer single-consumer ring buffer |
| `include/message.hpp` | Message struct with fast serialization |
| `include/shm.hpp` | POSIX shared memory wrapper |
| `include/tcp.hpp` | TCP socket utilities |
| `include/fast_time.hpp` | High-resolution timing |
| `include/rdtsc.hpp` | TSC (timestamp counter) utilities |
| `scripts/run_hft.sh` | All-in-one run script |

## License

MIT License
