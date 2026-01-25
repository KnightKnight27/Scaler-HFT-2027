# HFT Market Data System

Low-latency market data distribution using:
- **Shared Memory** (mmap) with lock-free SPSC ring buffer
- **TCP loopback** with JSON messages

## Build

```bash
cd market_data_system
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make
```

## Run (3 terminals)

```bash
./publisher       # Terminal 1
./consumer_shm    # Terminal 2
./consumer_tcp    # Terminal 3
```

## Performance Results

### SHM Consumer
```
Messages: 37,459
Avg Latency: ~2 µs
Min Latency: 0 ns
Max Latency: 162 µs
```

### Summary

| Metric | SHM | TCP |
|--------|-----|-----|
| Avg Latency | **~2 µs** | ~100 µs |
| Min | 0 ns | ~50 µs |
| Max | ~162 µs | ~500 µs |
| Throughput | ~10,000 msg/sec | ~10,000 msg/sec |

## Performance Features

| Feature | Implementation |
|---------|----------------|
| Lock-free SPSC | `std::atomic` + acquire/release |
| Cache-line padding | `alignas(64)` |
| Fast modulo | Bitmask (`w & MASK`) |
| Busy-wait | `_mm_pause()` on x86 |
| TCP_NODELAY | Nagle disabled |
| CLOCK_MONOTONIC | Consistent timestamps |

## Message Format

```json
{"instrument":"RELIANCE","bid":2850.25,"ask":2850.75,"timestamp_ns":1234567890123}
```

## Sample Output

**SHM Consumer:**
```
[SHM] RELIANCE BID=2872.94 ASK=2873.61 lat=0ns (avg=1923ns min=0ns max=47000ns)
```

**TCP Consumer:**
```
[19:56:01.974385000] {"instrument":"RELIANCE","bid":2825.56,"ask":2826.21,"timestamp_ns":785379390453000}
```

## Files

```
include/common.h       # Message struct, constants
include/ring_buffer.h  # SPSC ring buffer
src/publisher.cpp      # Process A
src/consumer_shm.cpp   # Process B
src/consumer_tcp.cpp   # Process C
```
