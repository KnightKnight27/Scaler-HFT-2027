# Scaler-HFT-2027: Low-Latency Market Data System

## Overview
This project implements a low-latency market data publishing and consumption system in modern C++ (C++17+), simulating a real-time exchange feed using both TCP (loopback) and Shared Memory (mmap, lock-free SPSC ring).

## Components
- **Publisher**
  - Generates dummy market data (instrument, bid, ask, nanosecond timestamp)
  - Publishes data as JSON over TCP (loopback, port 9000)
  - Publishes the same data as FlatBuffers into a lock-free SPSC ring in shared memory
- **SHM Consumer**
  - Reads from the shared memory ring buffer
  - Logs every message: `[timestamp_ns] RELIANCE BID=xxxx.xx ASK=xxxx.xx`
- **TCP Consumer**
  - Connects to the publisher over TCP loopback
  - Reads JSON messages
  - Logs every message: `[timestamp_ns] RELIANCE BID=xxxx.xx ASK=xxxx.xx`

## Key Features
- All logging uses `fmt` (no std::cout)
- Nanosecond timestamps everywhere (TSC-based, calibrated)
- Lock-free, cache-line-padded SPSC ring for SHM
- No syscalls or heap allocations in hot path
- TCP disables Nagle's algorithm for low latency
- CPU affinity and NUMA support (optional, via env vars)

## How to Build
```sh
cd market_system
mkdir -p build && cd build
cmake ..
make -j
```

## How to Run
In three separate terminals:

**1. Publisher:**
```sh
cd market_system
./build/publisher
```

**2. SHM Consumer:**
```sh
cd market_system
./build/shm_consumer
```

**3. TCP Consumer:**
```sh
cd market_system
./build/tcp_consumer
```

## Assignment Compliance
- [x] TCP loopback, JSON messages
- [x] Shared memory SPSC ring, lock-free
- [x] Nanosecond timestamps, optimized clock
- [x] fmt logging, no std::cout
- [x] No syscalls/allocations in hot path
- [x] Cache-line alignment
- [x] CPU affinity/NUMA (bonus)

## Notes
- Only one TCP consumer is supported at a time (demo/assignment requirement)
- All code is modern C++17, minimal dependencies
- For any issues, check the logs for error messages
