# HFT Market Data System

Low-latency market data publishing system in C++17.

## Components
- **Publisher** - Generates RELIANCE market data, publishes via TCP & shared memory
- **TCP Consumer** - Receives data over TCP loopback (127.0.0.1:8080)  
- **SHM Consumer** - Reads from shared memory ring buffer

## Data Format
```json
{
  "instrument": "RELIANCE",
  "bid": 2850.25, 
  "ask": 2850.50,
  "timestamp_ns": 1234567890123
}
```

## Build & Run
```bash
./build.sh

# Run in 3 terminals:
./publisher
./tcp_consumer
./shm_consumer
```

## Features
- Lock-free ring buffer for shared memory
- Nanosecond timestamp precision
- TCP server with JSON messaging
- Latency measurement and logging