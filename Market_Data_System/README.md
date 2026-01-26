# Market Data System

Low-latency market data publishing system in C++17 with TCP and Shared Memory IPC.

## Features

- **Lock-free SPSC Ring Buffer** with cache-line alignment for minimal latency
- **TCP Broadcasting** via Boost.Asio for network distribution
- **Shared Memory IPC** using mmap for ultra-low latency local consumers
- **JSON Serialization** with nlohmann/json
- **Nanosecond Timestamps** for latency measurement

## Components

| Process | Description |
|---------|-------------|
| `publisher` | Generates market data, writes to SHM ring buffer, broadcasts via TCP on port 9000 |
| `shm_consumer` | Reads from shared memory ring buffer |
| `tcp_consumer` | Connects to TCP server, parses JSON messages |

## Quick Start (Docker)

```bash
# Build all images
docker-compose build

# Run all services
docker-compose up

# Run in background
docker-compose up -d

# View logs
docker-compose logs -f

# Stop
docker-compose down
```

## Native Build (Linux)

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

### Run

```bash
# Terminal 1
./publisher

# Terminal 2
./shm_consumer

# Terminal 3
./tcp_consumer
```

## Dependencies

- C++17 compiler
- Boost.Asio
- fmt
- nlohmann/json

## Market Data Format

```json
{
  "instrument": "RELIANCE",
  "bid": 2850.25,
  "ask": 2850.75,
  "timestamp_ns": 1234567890123
}
```

## Project Structure

```
Market_Data_System/
├── CMakeLists.txt
├── Dockerfile
├── docker-compose.yml
├── include/
│   ├── market_data.hpp
│   ├── ring_buffer.hpp
│   ├── shm_utils.hpp
│   ├── tcp_server.hpp
│   └── tcp_client.hpp
└── src/
    ├── publisher.cpp
    ├── shm_consumer.cpp
    └── tcp_consumer.cpp
```
