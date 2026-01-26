# Market Data Publishing System

Low-latency market data system in C++17 using TCP and Shared Memory.

## Architecture

```
Publisher (Process A)
    |
    |--- TCP (JSON) ---> TCP Consumer (Process C)
    |
    +--- Shared Memory --> SHM Consumer (Process B)
```

## Features

- **Lock-free SPSC Ring Buffer**: Single producer, single consumer queue using `std::atomic` with proper memory ordering (relaxed, acquire, release)
- **Cache-line Padding**: Uses `alignas(64)` to avoid false sharing between read and write indices
- **Nanosecond Timestamps**: Uses `CLOCK_MONOTONIC` via `clock_gettime()` for accurate cross-process timing
- **TCP with Nagle Disabled**: `TCP_NODELAY` set to reduce latency
- **Non-blocking Accept**: Server socket uses `O_NONBLOCK` so publisher doesn't wait for clients
- **CPU Affinity**: Pins processes to specific CPU cores on Linux using `sched_setaffinity()`
- **Skip Backlog**: SHM consumer skips old messages on startup to get fresh data
- **fmt Library**: Uses fmt for all logging instead of std::cout

## Message Format

```json
{"instrument":"RELIANCE","bid":2850.25,"ask":2850.75,"timestamp_ns":1234567890123}
```

## Files

```
market_data_system/
├── CMakeLists.txt          # Build config with fmt library
├── README.md
├── include/
│   ├── market_data.h       # MarketData struct, SHM_NAME, TCP_PORT, RING_SIZE
│   ├── ring_buffer.h       # Lock-free SPSC ring buffer with atomic operations
│   ├── fast_clock.h        # Timestamp using CLOCK_MONOTONIC
│   └── cpu_affinity.h      # CPU pinning for Linux
└── src/
    ├── publisher.cpp       # Process A - generates and publishes market data
    ├── consumer_shm.cpp    # Process B - reads from shared memory
    └── consumer_tcp.cpp    # Process C - reads from TCP socket
```

## Build

```bash
cd market_data_system
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make
```

![Build Output](screenshots/build.png)

## Run

Open 3 terminals:

```bash
# Terminal 1 - Start publisher first
./publisher

# Terminal 2 - Start SHM consumer
./consumer_shm

# Terminal 3 - Start TCP consumer
./consumer_tcp
```

Press `Ctrl+C` to stop.

## Test Results

**Publisher:**
```
Publisher started - TCP: 9000, SHM: /market_data_shm
Client connected (total: 1)
Published 10000 messages
Published 20000 messages
Published 30000 messages
...
Total published: 265161
```

![Publisher Output](screenshots/publisher.png)

**SHM Consumer:**
```
SHM Consumer connected
[11:47:42.421060000] RELIANCE BID=2884.11 ASK=2884.43
[11:47:42.542207000] RELIANCE BID=2891.43 ASK=2892.15
[11:47:42.662340000] RELIANCE BID=2864.94 ASK=2865.48
...

=== Stats ===
Messages: 37678
Avg latency: 2085ns
Min: 0ns, Max: 1956000ns
```

![SHM Consumer Output](screenshots/consumer_shm.png)

**TCP Consumer:**
```
TCP Consumer connected to 127.0.0.1:9000
[11:47:57.022617000] {"instrument":"RELIANCE","bid":2871.70,"ask":2872.31,"timestamp_ns":649466706629000}
[11:47:57.154078000] {"instrument":"RELIANCE","bid":2824.27,"ask":2825.25,"timestamp_ns":649466838128000}
...

=== Stats ===
Messages received: 34484
```

![TCP Consumer Output](screenshots/consumer_tcp.png)

## Performance

| Metric | SHM | TCP |
|--------|-----|-----|
| Avg Latency | ~2 microseconds | N/A (network dependent) |
| Throughput | ~8,000 msg/sec | ~7,000 msg/sec |

## Implementation Details

### Ring Buffer
- Size: 1024 entries (power of 2 for fast modulo using bitmask)
- Uses `std::memory_order_acquire` and `std::memory_order_release` for thread-safe access
- No locks or mutexes - pure atomic operations

### Shared Memory
- Created with `shm_open()` and mapped with `mmap()`
- Ring buffer placed directly in shared memory using placement new
- Consumer waits for publisher to create the shared memory segment

### TCP Server
- Handles up to 10 clients
- Messages sent as newline-delimited JSON
- Disconnected clients removed automatically
