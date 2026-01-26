# HFT Market Data Publishing System

A low-latency market data publishing system implementing TCP and Shared Memory (mmap) communication for real-time bid/ask price distribution.

## System Architecture

The system consists of three independent processes:

1. **Publisher** (`publisher`) - Generates market data and publishes via TCP and Shared Memory
2. **Shared Memory Consumer** (`shm_consumer`) - Consumes data from shared memory ring buffer
3. **TCP Consumer** (`tcp_consumer`) - Consumes data from TCP loopback socket

## Requirements

- C++17 or later
- CMake 3.15+
- fmt library
- Linux/WSL (POSIX sockets, shm_open)

## Building

1. Install fmt library (if not already installed):
   ```bash
   # On Ubuntu/Debian
   sudo apt-get install libfmt-dev
   
   # Or build from source
   git clone https://github.com/fmtlib/fmt.git
   cd fmt && mkdir build && cd build
   cmake .. && make && sudo make install
   ```

2. Build the project:
   ```bash
   mkdir build
   cd build
   cmake ..
   make
   ```

This will create three executables:
- `publisher`
- `shm_consumer`
- `tcp_consumer`

## Running

### Terminal 1 - Start Publisher
```bash
./publisher
```

### Terminal 2 - Start Shared Memory Consumer
```bash
./shm_consumer
```

### Terminal 3 - Start TCP Consumer
```bash
./tcp_consumer
```

## Features

- **SPSC Ring Buffer**: Lock-free single producer, single consumer ring buffer with cache-line padding
- **Low Latency TCP**: TCP_NODELAY enabled, non-blocking sockets
- **Shared Memory**: POSIX shared memory (shm_open + mmap) for inter-process communication
- **Optimized Timestamps**: Nanosecond-precision timestamps using high_resolution_clock
- **JSON Format**: Market data messages in JSON format
- **fmt Logging**: Uses fmt library for formatted logging (no std::cout)

## Market Data Format

Each message contains:
```json
{
  "instrument": "RELIANCE",
  "bid": 2850.25,
  "ask": 2850.75,
  "timestamp_ns": 1234567890123
}
```

## Cleanup

If the publisher crashes, you may need to manually clean up shared memory:
```bash
rm /dev/shm/hft_market_data_shm
```

Or use:
```bash
sudo rm /dev/shm/hft_market_data_shm
```
