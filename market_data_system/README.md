# Market Data Publishing System

Low-latency market data publisher using TCP and Shared Memory (lock-free SPSC ring buffer).

## Build
```bash
mkdir build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release && make -j4
```

## Run
```bash
./publisher --cpu 0 --port 9000 --rate 100
./shm_consumer --cpu 2 -v
./tcp_consumer --cpu 3 -v
```

## Features
- Lock-free SPSC ring buffer with `std::atomic` (acquire/release)
- Cache-line aligned indices (64B) to avoid false sharing
- mmap/shm_open shared memory
- TCP with `TCP_NODELAY`, socket buffer tuning
- CPU affinity, real-time priority
- Latency stats (min/max/avg/p50/p95/p99)
