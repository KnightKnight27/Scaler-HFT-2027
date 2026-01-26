# Market Data System

A simple market data publisher/consumer system in C++20. This project demonstrates inter-process communication (IPC) using shared memory and TCP sockets.

## Architecture

```
┌─────────────┐
│  Publisher  │
└──────┬──────┘
       │
       ├─→ [Shared Memory] ←─ consumer_shm
       │
       └─→ [TCP Socket]    ←─ consumer_tcp
```

- **Publisher**: Generates mock market data and publishes via both shared memory and TCP
- **consumer_shm**: Reads market data from shared memory
- **consumer_tcp**: Reads market data over TCP connection

## Project Structure

```
SPPE_Assignment/
├── CMakeLists.txt          # Build configuration
├── README.md               # This file
├── include/                # Header files
│   ├── market_message.hpp  # Market message struct with JSON serialization
│   ├── ring_buffer.hpp     # Lock-free SPSC ring buffer
│   └── data_generator.hpp  # Random market data generator
├── src/
│   ├── publisher/          # Publisher application
│   │   └── main.cpp
│   ├── consumer_shm/       # Shared memory consumer
│   │   └── main.cpp
│   └── consumer_tcp/       # TCP consumer
│       └── main.cpp
└── tests/                  # Test files (placeholder)
```

## Dependencies

- C++20 compiler (GCC 11+, Clang 13+)
- CMake 3.17+
- vcpkg (for dependency management)
- Libraries:
  - Boost (asio)
  - fmt
  - nlohmann_json

## Build Instructions

1. **Install vcpkg** (if not already installed):
   ```bash
   git clone https://github.com/microsoft/vcpkg.git
   ./vcpkg/bootstrap-vcpkg.sh
   ```

2. **Install dependencies**:
   ```bash
   ./vcpkg/vcpkg install fmt boost-asio nlohmann-json
   ```

3. **Build the project**:
   ```bash
   mkdir build && cd build
   cmake .. -DCMAKE_TOOLCHAIN_FILE=../vcpkg/scripts/buildsystems/vcpkg.cmake
   make
   ```

## Running

1. **Start the publisher** (in terminal 1):
   ```bash
   ./build/publisher
   ```

2. **Start the shared memory consumer** (in terminal 2):
   ```bash
   ./build/consumer_shm
   ```

3. **Start the TCP consumer** (in terminal 3):
   ```bash
   ./build/consumer_tcp
   ```

## Message Format

Messages are serialized as JSON:

```json
{
  "instrument": "RELIANCE",
  "bid": 2450.25,
  "ask": 2450.75,
  "timestamp_ns": 1706000000000000000
}
```

## Configuration

Key constants are defined at the top of each main.cpp file:

| Constant | Value | Description |
|----------|-------|-------------|
| `RING_CAPACITY` | 1024 | Shared memory ring buffer size |
| `SHM_NAME` | `/market_data_shm` | Shared memory segment name |
| `TCP_PORT` | 9000 | TCP server port |

## Design Notes

- The ring buffer uses a lock-free SPSC (Single Producer Single Consumer) design
- Messages are delimited by newline characters in shared memory
- TCP messages are length-prefixed (4-byte uint32 header)
- Standard `std::chrono` is used for timestamps
- JSON serialization via nlohmann_json for simplicity and readability

## License

MIT
