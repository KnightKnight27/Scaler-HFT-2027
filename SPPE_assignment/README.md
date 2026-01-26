# SPPE High-Frequency Trading Assignment

## Overview
This project implements a simplified high-frequency trading (HFT) market data system in C++20. It demonstrates low-latency data publishing and consumption using two different transport mechanisms: **Shared Memory** (for inter-process communication on the same machine) and **TCP** (for network communication).

The system is designed with a focus on clean code, descriptive variable naming, and core HFT concepts like lock-free data structures and high-precision timing.

---

## Architecture

### 1. Publisher (`src/publisher`)
- **Data Generation**: Simulates realistic market data (stock prices) using Geometric Brownian Motion.
- **Serialization**: Serializes market data into JSON format.
- **Transport**:
  - **Shared Memory**: Pushes data into a lock-free, cache-line aligned Ring Buffer.
  - **TCP**: Sends length-prefixed JSON messages to connected clients.

### 2. Consumers
- **SHM Consumer (`src/shm_consumer`)**:
  - Attaches to the shared memory segment.
  - Reads messages from the Ring Buffer using a busy-wait loop for minimum latency.
  - Parses JSON and prints market data.
- **TCP Consumer (`src/tcp_consumer`)**:
  - Connects to the Publisher via TCP (localhost:9000).
  - Reads length-prefixed messages.
  - Parses JSON and prints market data with high-precision timestamps.

### 3. Common (`src/common`)
- **RingBuffer**: A single-producer single-consumer (SPSC) lock-free ring buffer.
- **TscClock**: A high-precision clock using the RDTSCP instruction for nanosecond-level timing.

---

## Key Features
- **Modern C++20**: Uses concepts, standard threads, and modern memory management.
- **Lock-Free IPC**: Custom SPSC Ring Buffer implementation for low-latency shared memory communication.
- **Geometric Brownian Motion**: Realistic simulation of stock price movements, volatility, and spreads.
- **High-Precision Timing**: TSC-based clock for accurate latency measurements.
- **Descriptive Naming**: Codebase refactored for readability with clear, camelCase variable names.

---

## Prerequisites
- **C++ Compiler**: GCC 10+ or Clang 12+ (C++20 support required).
- **CMake**: Version 3.15 or higher.
- **Dependencies**:
  - `fmt` (Formatting)
  - `nlohmann_json` (JSON Serialization)
  - `boost` (Asio for networking)

---

## Build Instructions

1. **Create a build directory:**
   ```bash
   mkdir build
   cd build
   ```

2. **Configure with CMake:**
   ```bash
   cmake ..
   ```

3. **Build the project:**
   ```bash
   cmake --build .
   ```

---

## Running the System

The system consists of three separate executables. You should run them in separate terminal windows.

1. **Start the Publisher:**
   The publisher creates the shared memory segment and starts the TCP server.
   ```bash
   ./build/publisher
   ```

2. **Start the Shared Memory Consumer:**
   Reads data directly from memory (fastest).
   ```bash
   ./build/shm_consumer
   ```

3. **Start the TCP Consumer:**
   Connects via network socket.
   ```bash
   ./build/tcp_consumer
   ```

---

## Project Structure
```
SPPE_assignment/
├── CMakeLists.txt          # Build configuration
├── README.md               # This file
├── src/
│   ├── common/
│   │   ├── ring_buffer.h   # Lock-free SPSC ring buffer
│   │   └── tsc_clock.h     # RDTSCP-based clock
│   ├── publisher/
│   │   ├── main.cpp        # Publisher entry point
│   │   └── data_generator.hpp # Market data simulation
│   ├── shm_consumer/
│   │   └── main.cpp        # Shared memory consumer implementation
│   └── tcp_consumer/
│       └── main.cpp        # TCP consumer implementation
```
