# Low-Latency Market Data Publishing System

A high-performance, low-latency market data publishing system implemented in modern C++17. The system simulates real-time bid/ask price publishing for financial instruments using TCP networking and shared memory with a lock-free ring buffer.

## Description

This project implements a three-process system for publishing and consuming market data:
- **Publisher**: Generates dummy market data, sends JSON over TCP, and pushes data to a shared memory ring buffer.
- **Consumer SHM**: Reads data from shared memory and logs with timestamps.
- **Consumer TCP**: Reads data over TCP loopback and logs with timestamps.

Designed for low-latency trading applications, inspired by high-frequency trading (HFT) practices.

## Features

- **TCP Networking**: Asynchronous TCP server using Boost.Asio on loopback (127.0.0.1:8080).
- **Shared Memory**: Lock-free SPSC ring buffer with mmap/shm_open, atomic operations, and cache-line padding.
- **Logging**: fmt-based logging with nanosecond-precision timestamps.
- **Market Data**: JSON format with realistic dummy data (instrument: RELIANCE, bid/ask prices, timestamps).
- **Performance**: Optimized for low latency with memory barriers, async I/O, and syscall minimization.
- **Build System**: CMake-based with dependency management.

## Requirements

- **OS**: Linux (tested on Ubuntu)
- **Compiler**: GCC 11+ or Clang with C++17 support
- **Dependencies**:
  - Boost (system component)
  - fmt
  - nlohmann_json
- **Tools**: CMake 3.16+

Install dependencies:
```bash
sudo apt update
sudo apt install cmake libboost-all-dev libfmt-dev nlohmann-json3-dev
```

## Build Instructions

1. Clone or navigate to the project directory.
2. Create a build directory:
   ```bash
   mkdir build && cd build
   ```
3. Configure with CMake:
   ```bash
   cmake ..
   ```
4. Build:
   ```bash
   make
   ```

Executables will be generated: `publisher`, `consumer_shm`, `consumer_tcp`.

## Usage

Run the processes in separate terminals from the `build` directory. Start the publisher first, then the consumers.

1. **Start Publisher**:
   ```bash
   ./publisher
   ```
   - Generates data every 10ms, sends over TCP, pushes to SHM.

2. **Start SHM Consumer**:
   ```bash
   ./consumer_shm
   ```
   - Reads from SHM, logs to stdout.

3. **Start TCP Consumer**:
   ```bash
   ./consumer_tcp
   ```
   - Connects to TCP, reads JSON, logs to stdout.

Example output:
```
[12:34:56.123456789] RELIANCE BID=2850.25 ASK=2850.75
```

To stop, use Ctrl+C or `pkill -f <process_name>`.

## Architecture

- **Publisher Process**: Runs TCP server (Boost.Asio) and SHM producer. Generates JSON for TCP and Message structs for SHM.
- **SHM Consumer Process**: Attaches to SHM via mmap, pops from ring buffer, formats timestamps.
- **TCP Consumer Process**: Connects to publisher's TCP server, parses incoming JSON.
- **Ring Buffer**: SPSC, lock-free, with atomic indices and padding to prevent false sharing.
- **Data Flow**: Publisher → (TCP + SHM) → Consumers (independent).

