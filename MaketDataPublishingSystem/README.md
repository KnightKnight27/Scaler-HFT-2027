
# Low-Latency Market Data Publishing System (C++ / HFT)

## Overview

This project implements a **low-latency market data publishing system** in modern C++ (C++17), simulating how an exchange publishes real-time bid/ask prices and distributes them via:

- **TCP loopback (Boost.Asio)**
- **Shared Memory (shm_open + mmap) with a lock-free SPSC ring buffer**

The system is designed with **HFT-style principles**:

- Lock-free IPC
- Zero heap allocations in hot path
- Cache-line padding
- Nanosecond timestamps
- TCP optimizations (TCP_NODELAY)

---

## Architecture

The system consists of **three independent processes**:

```
                  ┌─────────────────┐
                  │                 │
                  │   TCP Consumer  │
                  │   (Process C)   │
                  │                 │
                  └───────▲─────────┘
                          │ TCP
                          │
┌─────────────────┐       │
│                 │───────┘
│   Publisher     │
│   (Process A)   │───────┐
│                 │       │
└─────────────────┘       │ SHM
                          ▼
                  ┌─────────────────┐
                  │                 │
                  │   SHM Consumer  │
                  │   (Process B)   │
                  │                 │
                  └─────────────────┘
```

---

## Components

### 🔹 Process A — Publisher
- Generates dummy market data (RELIANCE)
- Publishes:
  - JSON over TCP (Boost.Asio)
  - Binary messages into Shared Memory ring buffer
- Disables Nagle’s algorithm (`TCP_NODELAY`)
- Uses fixed-size buffers

### 🔹 Process B — SHM Consumer
- Attaches to shared memory
- Reads from **lock-free SPSC ring buffer**
- Logs messages with nanosecond timestamps

### 🔹 Process C — TCP Consumer
- Connects to TCP publisher
- Reads JSON messages
- Logs received messages

---

## Message Format

Each message represents a quote update:

```json
{
  "instrument": "RELIANCE",
  "bid": 2850.25,
  "ask": 2850.75,
  "timestamp_ns": 1234567890123
}
```

---

## Shared Memory Queue Design

- Implemented as **Single Producer Single Consumer (SPSC) ring buffer**
- Located inside `shm_open + mmap` region
- Uses:
  - `std::atomic<size_t>` indices
  - `memory_order_acquire / memory_order_release`
- No locks, no mutexes
- Cache-line padded indices to avoid false sharing
- Power-of-two sized buffer for fast masking

### Memory Ordering Model

- Producer:
  - Writes message
  - Publishes `write_idx` with **release**
- Consumer:
  - Reads `write_idx` with **acquire**
  - Then reads message

This guarantees correct visibility without locks.

---

## Tech Stack

- **C++17**
- **Boost.Asio** (TCP networking)
- **POSIX Shared Memory** (`shm_open`, `mmap`)
- **fmt** (logging)
- **CMake** (build system)

---

## Project Structure

```
.
├── CMakeLists.txt
├── message.hpp
├── ring_buffer.hpp
├── shm.hpp
├── time.hpp
├── publisher.cpp
├── tcp_consumer.cpp
└── shm_consumer.cpp
```

---

## Build Instructions

### Install Dependencies (Ubuntu / Debian)

```bash
sudo apt update
sudo apt install libboost-all-dev libfmt-dev
```

### Build

```bash
mkdir build
cd build
cmake ..
make -j
```

---

## Run

Open **three terminals**:

### Terminal 1 — Publisher

```bash
./build/publisher
```

### Terminal 2 — TCP Consumer

```bash
./build/tcp_consumer
```

### Terminal 3 — SHM Consumer

```bash
./build/shm_consumer
```

---

## Example Output (SHM Consumer)

```
[12:34:56.123456789] RELIANCE BID=2850.25 ASK=2850.75
[12:34:56.123457012] RELIANCE BID=2850.26 ASK=2850.76
...
```

---

## Performance Features

- Lock-free IPC
- No syscalls in hot path
- No heap allocations
- Cache-line aligned atomics
- TCP_NODELAY (Nagle disabled)
- Fixed-size buffers
- Nanosecond timestamps

---

## Cleanup

After stopping the publisher:

```bash
ls /dev/shm
rm /dev/shm/hft_shm_ring
```

---

## Conclusion

This project demonstrates a production-style low-latency market data distribution system using:

- Shared memory lock-free IPC
- TCP networking with kernel tuning

---

### Author
Rushil Choudhary - 10178.