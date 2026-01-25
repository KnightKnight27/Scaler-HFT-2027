# Market Data Publishing System

A low-latency market data publishing system in C++17 that simulates exchange price distribution using:
- **TCP loopback networking** with optimized sockets
- **Shared Memory (mmap) with lock-free ring buffer**

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                     Publisher (Process A)                        │
│  - Generates dummy market data (bid/ask prices)                 │
│  - Sends data via TCP socket (port 9000)                        │
│  - Pushes data to Shared Memory ring buffer                     │
│  - Pinned to CPU core 0 (configurable)                          │
└─────────────────────────────────────────────────────────────────┘
            │                                    │
            │ TCP (127.0.0.1:9000)               │ Shared Memory
            ▼                                    ▼
┌───────────────────────────┐     ┌───────────────────────────────┐
│   TCP Consumer (Process C)│     │ SHM Consumer (Process B)      │
│   - Reads JSON over TCP   │     │ - Reads from mmap ring buffer │
│   - Logs with timestamps  │     │ - Logs with timestamps        │
│   - Pinned to CPU core 3  │     │ - Pinned to CPU core 2        │
└───────────────────────────┘     └───────────────────────────────┘
```

## Building

```bash
cd market_data_system
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
```

## Running

Open 3 terminals:

**Terminal 1 - Publisher:**
```bash
./publisher --cpu 0 --rate 100
```

**Terminal 2 - SHM Consumer:**
```bash
./shm_consumer --cpu 2 -v          # verbose mode
./shm_consumer --cpu 2 --busy-wait # lower latency, higher CPU
```

**Terminal 3 - TCP Consumer:**
```bash
./tcp_consumer --cpu 3 -v
```

## Command Line Options

### Publisher
```
--cpu <n>    Pin to CPU core n (default: 0)
--port <p>   TCP port (default: 9000)
--rate <us>  Microseconds between messages (default: 100)
```

### SHM Consumer
```
--cpu <n>     Pin to CPU core n (default: 2)
-v, --verbose Print every message
--busy-wait   Use busy-wait loop (lower latency, more CPU)
```

### TCP Consumer
```
--host <h>    Server host (default: 127.0.0.1)
--port <p>    Server port (default: 9000)
--cpu <n>     Pin to CPU core n (default: 3)
-v, --verbose Print every message
```

## Performance Features

### Core Features
| Feature | Implementation |
|---------|----------------|
| Lock-free SPSC | `std::atomic` with acquire/release ordering |
| Cache-line padding | `alignas(64)` on write_idx and read_idx |
| No locks/mutexes | Pure atomics, no blocking |
| mmap shared memory | `shm_open()` + `mmap()` with RAII |
| TCP with Nagle disabled | `TCP_NODELAY` enabled |
| fmt logging | No `std::cout` anywhere |
| Nanosecond timestamps | `[HH:MM:SS.nnnnnnnnn]` format |

### Bonus Performance Features
| Feature | Implementation |
|---------|----------------|
| CPU Affinity | Pin processes to specific cores |
| Real-time Priority | `SCHED_FIFO` scheduling (requires root on Linux) |
| Power-of-2 Buffer | Bitmask instead of modulo for index wrap |
| Prefetching | `__builtin_prefetch()` for cache optimization |
| CPU Pause | `pause`/`yield` instructions in spin loops |
| Branch Hints | `LIKELY`/`UNLIKELY` macros |
| Socket Optimizations | `TCP_NODELAY`, `SO_KEEPALIVE`, buffer tuning |
| Busy Polling | `SO_BUSY_POLL` on Linux |
| Latency Stats | P50, P95, P99 percentile tracking |

### Memory Ordering

The ring buffer uses carefully chosen memory orderings:

```cpp
// Producer side
write_idx.load(memory_order_relaxed);   // Own index - relaxed OK
read_idx.load(memory_order_acquire);    // See consumer's progress
write_idx.store(next, memory_order_release);  // Publish data

// Consumer side
read_idx.load(memory_order_relaxed);    // Own index - relaxed OK
write_idx.load(memory_order_acquire);   // See producer's data
read_idx.store(next, memory_order_release);   // Signal we're done
```

## Latency Statistics

On shutdown, consumers display latency percentiles:

```
╔══════════════════════════════════════════════════════════╗
║                  LATENCY STATISTICS                      ║
╠══════════════════════════════════════════════════════════╣
║  Count:            30431                                 ║
║  Min:                  0 ns                              ║
║  Max:          576137000 ns                              ║
║  Avg:           17357343 ns                              ║
║  P50:              10000 ns                              ║
║  P95:              17000 ns                              ║
║  P99:          540385000 ns                              ║
╚══════════════════════════════════════════════════════════╝
```

## Message Format

```json
{
  "instrument": "RELIANCE",
  "bid": 2850.25,
  "ask": 2850.75,
  "timestamp_ns": 1234567890123
}
```

## Dependencies

- C++17 compiler
- Boost (header-only, 1.69+)
- fmt library
- POSIX (mmap, shm_open)

### macOS
```bash
brew install boost fmt
```

### Ubuntu/Debian
```bash
sudo apt install libboost-dev libfmt-dev
```

## Project Structure

```
market_data_system/
├── CMakeLists.txt
├── README.md
├── common/
│   ├── cpu_affinity.hpp    # CPU pinning utilities
│   ├── fast_timestamp.hpp  # High-performance timestamps, prefetch, pause
│   ├── message.hpp         # 64-byte aligned Message struct
│   ├── ring_buffer.hpp     # Lock-free SPSC ring buffer
│   ├── shared_memory.hpp   # RAII mmap/shm_open wrapper
│   ├── socket_opts.hpp     # TCP optimization utilities
│   └── timestamp.hpp       # Nanosecond timestamp utilities
├── publisher/
│   └── main.cpp            # Process A
├── shm_consumer/
│   └── main.cpp            # Process B
└── tcp_consumer/
    └── main.cpp            # Process C
```

## Linux Kernel Tuning (Optional)

For maximum performance on Linux:

```bash
# Increase socket buffer sizes
sudo sysctl -w net.core.rmem_max=16777216
sudo sysctl -w net.core.wmem_max=16777216

# Enable busy polling
sudo sysctl -w net.core.busy_poll=50
sudo sysctl -w net.core.busy_read=50

# Run with real-time priority (requires root)
sudo chrt -f 99 ./publisher
```
