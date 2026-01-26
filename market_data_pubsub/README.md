# Market Data Publishing System

Low-latency market data publisher using TCP and Shared Memory (lock-free SPSC ring buffer).

## Features

- **Lock-free SPSC Ring Buffer**: Single Producer, Single Consumer ring buffer using `std::atomic` with proper memory ordering (acquire/release)
- **Cache-line Aligned**: Indices are aligned to 64-byte cache lines to avoid false sharing
- **Shared Memory**: Uses `mmap`/`shm_open` for inter-process communication
- **TCP Server**: Boost.Asio-based TCP server with `TCP_NODELAY` and optimized socket buffers
- **Optimized Clocks**: Nanosecond-resolution timestamps using `std::chrono::steady_clock`
- **fmt Logging**: Uses fmt library for fast, formatted logging (no `std::cout`)
- **Per-Run Log Files**: Automatically creates timestamped log files in `logs/` directory while also printing to stdout

## Build

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
```

## Run

### Terminal 1: Start Publisher
```bash
./md_publisher --port 9000 --rate 100
```

Options:
- `--port <port>`: TCP port (default: 9000)
- `--rate <hz>`: Messages per second (default: 100)

### Terminal 2: Start Shared Memory Consumer
```bash
./md_shm_consumer -v
```

Options:
- `-v, --verbose`: Show statistics every 1000 messages

### Terminal 3: Start TCP Consumer
```bash
./md_tcp_consumer --port 9000 -v
```

Options:
- `--port <port>`: TCP port to connect to (default: 9000)
- `-v, --verbose`: Show statistics every 1000 messages

## Market Data Format

Each message represents a quote update in JSON format:

```json
{"instrument":"RELIANCE","bid":2850.25,"ask":2850.75,"timestamp_ns":1234567890123}
```

## Logging

All processes log to both stdout and timestamped log files in the `logs/` directory:
- **Publisher**: `logs/publisher-YYYYmmdd-HHMMSS.log`
- **SHM Consumer**: `logs/shm_consumer-YYYYmmdd-HHMMSS.log`
- **TCP Consumer**: `logs/tcp_consumer-YYYYmmdd-HHMMSS.log`

Log files are created automatically when each process starts. The `logs/` directory is created if it doesn't exist. All logging uses fmt library (no `std::cout`).

## Example Output

```
[12:34:56.123456789] RELIANCE BID=2850.25 ASK=2850.75
[12:34:56.123567890] TCS BID=3456.50 ASK=3457.00
[12:34:56.123678901] INFY BID=1823.75 ASK=1824.25
```

The same output appears both in the terminal and in the log files.

## Architecture

### Process A - Publisher
- Generates realistic dummy market data (bid/ask prices with spreads)
- Publishes to both TCP (JSON) and Shared Memory (binary struct)
- Uses lock-free ring buffer for SHM publishing
- TCP server accepts multiple clients and broadcasts messages

### Process B - SHM Consumer
- Reads messages from shared memory ring buffer
- Direct binary struct access (no JSON parsing)
- Logs messages with timestamps

### Process C - TCP Consumer
- Connects to publisher via TCP loopback socket
- Parses JSON messages
- Logs messages with timestamps

## Performance Optimizations

- **Memory Ordering**: Uses `memory_order_release` for writes and `memory_order_acquire` for reads
- **Cache-line Padding**: Ring buffer indices aligned to 64-byte boundaries
- **TCP_NODELAY**: Disabled Nagle's algorithm for low latency
- **Socket Buffers**: Tuned send/receive buffer sizes
- **Nanosecond Timestamps**: High-resolution clock for precise timing
- **Minimal Syscalls**: Avoids syscalls in hot paths where possible

## Requirements

- C++17 or later
- CMake 3.16+
- Boost (system component)
- fmt library
- POSIX shared memory support (`shm_open`, `mmap`)

## Notes

- Shared memory segment is created at `/market_data_shm`
- On macOS, shared memory segments persist until reboot or explicit cleanup
- CPU affinity and NUMA optimizations can be added with `#ifdef __linux__` guards
- The ring buffer size is 1024 messages (configurable via `RING_BUFFER_SIZE`)
