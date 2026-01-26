# Low-Latency Market Data Publishing System

A C++17 implementation of a market data distribution system using TCP and Shared Memory.

## Architecture

```
Process A (Publisher) ──┬── TCP ────────► Process C (TCP Consumer)
                        │
                        └── Shared Mem ──► Process B (SHM Consumer)
```

## Build

```bash
mkdir build && cd build
cmake ..
make
```

## Run

Open 3 terminals:

```bash
# Terminal 1 - Start Publisher first
./publisher

# Terminal 2 - Start TCP Consumer
./tcp_consumer

# Terminal 3 - Start SHM Consumer
./shm_consumer
```

## Features

- Lock-free SPSC ring buffer with `std::atomic`
- Cache-line aligned indices (`alignas(64)`)
- TCP with Nagle disabled (`TCP_NODELAY`)
- Nanosecond timestamps
- fmt library for logging
