
# HFT Low-Latency Market Data System

## Overview
This project implements a high-performance, low-latency market data publisher/consumer system in modern C++20. It is designed for HFT research, benchmarking, and systems programming education. The architecture leverages shared memory, lock-free data structures, FlatBuffers serialization, NUMA-aware optimizations, and system-level tuning for maximum throughput and minimal jitter.

---

## Architecture
- **Publisher**: Generates market data using a configurable data generator and FlatBuffers serialization. Publishes data via:
  - Shared memory (lock-free SPSC ring buffer, using shm_open + mmap)
  - TCP loopback (Boost.Asio, non-blocking, length-prefixed FlatBuffers messages)
- **Consumers**:
  - `consumer_shm`: Reads from shared memory ring buffer.
  - `consumer_tcp`: Reads from TCP socket, parses length-prefixed FlatBuffers messages.

---

## Key Optimizations
- Lock-free, cache-line aligned SPSC ring buffer for shared memory IPC
- FlatBuffers for zero-copy, schema-driven serialization
- Minimal, batched async logging with nanosecond timestamps
- NUMA-aware CPU pinning and memory binding (dynamic node selection at runtime)
- System tuning script (`setup_hft_env.sh`): sets CPU governor, hugepages, and essential TCP stack parameters
- All critical paths avoid dynamic memory allocation and minimize syscalls
- CMake build: links with `-lnuma`, uses `-O3 -march=native -flto` for maximum performance

---

## Prerequisites
- C++20 compatible compiler (GCC 11+, Clang 13+)
- CMake 3.17+
- vcpkg (for dependency management)
- FlatBuffers compiler (`flatc`)
- Hugepages enabled (see `scripts/setup_hft_env.sh`)
- libnuma (for NUMA support)

---

## Build Instructions

1. **Clone the repository:**
   ```sh
   git clone <repo-url>
   cd <repo-root>
   ```

2. **Install dependencies with vcpkg:**
   ```sh
   git clone https://github.com/microsoft/vcpkg.git
   ./vcpkg/bootstrap-vcpkg.sh
   ./vcpkg/vcpkg install fmt boost-asio flatbuffers
   ```

3. **Configure and build:**
   ```sh
   mkdir build && cd build
   cmake .. -DCMAKE_TOOLCHAIN_FILE=../vcpkg/scripts/buildsystems/vcpkg.cmake -DCMAKE_BUILD_TYPE=Release
   make -j$(nproc)
   ```

---

## Running the System

1. **System Tuning (Recommended):**
   ```sh
   sudo ./scripts/setup_hft_env.sh
   ```

2. **Start Publisher:**
   ```sh
   ./build/publisher
   ```

3. **Start Shared Memory Consumer:**
   ```sh
   ./build/consumer_shm
   ```

4. **Start TCP Consumer:**
   ```sh
   ./build/consumer_tcp
   ```

---

## System Tuning Details
- The `setup_hft_env.sh` script sets the CPU governor to performance, enables hugepages, and applies essential TCP stack tuning for low-latency networking.
- For best results, run publisher and consumers on isolated CPU cores (consider using `taskset` or `numactl`).
- NUMA node selection and CPU pinning are performed dynamically at runtime for optimal locality.

---

## Logging
- Minimal, batched async logging is provided (see `src/common/logger.h/cpp`).
- Logging is disabled on the critical path by default for maximum throughput.

---

## Code Structure
- `src/publisher/`: Publisher logic and data generator
- `src/consumer_shm/`: Shared memory consumer
- `src/consumer_tcp/`: TCP consumer
- `src/common/`: Shared code (ring buffer, logger, FlatBuffers schema, TSC clock)
- `scripts/`: System tuning scripts

---

## License
MIT (or specify your license)
