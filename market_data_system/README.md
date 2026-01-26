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
- Non-blocking sockets with `poll()`
- CPU affinity (Linux)
- Busy-wait in SHM consumer (no syscall in hot path)
- Nanosecond timestamps
- fmt library for logging

## Kernel Tuning (Linux)

For optimal performance, apply these sysctl settings:

```bash
# Increase socket buffer sizes
sudo sysctl -w net.core.rmem_max=26214400
sudo sysctl -w net.core.wmem_max=26214400

# Enable TCP low latency mode
sudo sysctl -w net.ipv4.tcp_low_latency=1

# Disable TCP timestamps (reduces packet overhead)
sudo sysctl -w net.ipv4.tcp_timestamps=0
```

To make permanent, add to `/etc/sysctl.conf`.
