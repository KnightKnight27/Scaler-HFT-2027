# Market Data Publishing System

Low-latency market data publishing system for HFT with 3 independent processes communicating via TCP and shared memory.

## Architecture

- **Process A (Publisher)**: Generates market data and publishes via both TCP and shared memory
- **Process B (SHM Consumer)**: Reads from shared memory using lock-free ring buffer
- **Process C (TCP Consumer)**: Reads from TCP socket using Boost.Asio async I/O

## Features

### Core Functionality
- ✅ Lock-free SPSC ring buffer with cache-line alignment
- ✅ Asymmetric memory ordering (acquire/release semantics)
- ✅ JSON format market data
- ✅ Nanosecond timestamps
- ✅ fmt library for logging (no std::cout)

### HFT Optimizations (Bonus Points)
- ✅ **TCP Optimizations**: TCP_NODELAY, SO_REUSEADDR, SO_REUSEPORT, large buffers
- ✅ **Kernel Tuning**: sysctl settings for tcp_low_latency, buffer sizes, BBR congestion control
- ✅ **CPU Affinity**: Thread pinning to dedicated cores
- ✅ **Real-time Priority**: SCHED_FIFO scheduling
- ✅ **Memory Ordering**: Proper acquire/release semantics
- ✅ **Cache-line Alignment**: 64-byte alignment to prevent false sharing
- ✅ **Optimized Clocks**: CLOCK_MONOTONIC_RAW, RDTSC support

## Build Requirements

- C++20 compiler (g++ 10+ or clang++ 11+)
- CMake 3.16+
- Boost 1.70+ (system component)
- fmt library 7.0+
- pthread
- Linux: librt (for shm_open/shm_unlink)

### Install Dependencies

**Ubuntu/Debian:**
```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libboost-all-dev libfmt-dev
```

**macOS:**
```bash
brew install cmake boost fmt
```

## Build Instructions

```bash
cd market_data_system
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

## Running the System

### Option 1: Manual (Recommended for First Run)

**Terminal 1 - Publisher:**
```bash
cd build
./publisher
```

**Terminal 2 - SHM Consumer:**
```bash
cd build
./shm_consumer
```

**Terminal 3 - TCP Consumer:**
```bash
cd build
./tcp_consumer
```

### Option 2: Automated Launch Script

```bash
cd build
../scripts/run_system.sh
```

### Option 3: With Kernel Tuning (Linux only)

```bash
# Apply kernel optimizations (requires sudo)
sudo ./scripts/kernel_tuning.sh

# Run processes with real-time priority (requires sudo)
cd build
sudo ./publisher      # Terminal 1
sudo ./shm_consumer   # Terminal 2
./tcp_consumer        # Terminal 3 (doesn't need sudo)
```

## Output Format

### SHM Consumer:
```
[1738000000.123456789] RELIANCE BID=2850.25 ASK=2850.75 LATENCY=2.34us
```

### TCP Consumer:
```
[TCP] RELIANCE BID=2850.25 ASK=2850.75 LATENCY=45.67us
```

## Performance Characteristics

**Expected Latencies (on modern hardware):**
- Shared Memory: < 5 microseconds
- TCP Loopback: < 100 microseconds

**Throughput:**
- Configurable: 10 updates/second (default)
- Can be increased by modifying `PUBLISH_INTERVAL_MS` in constants.h

## Architecture Details

### Lock-Free Ring Buffer
- SPSC (Single Producer Single Consumer)
- Power-of-2 capacity (8192 elements)
- Cache-line aligned atomic indices (64 bytes)
- Asymmetric memory ordering for optimal performance

### Memory Ordering Strategy
```cpp
Producer (push):
  write_idx.load(relaxed)      // Own cursor, no sync needed
  read_idx.load(acquire)       // Consumer's cursor, synchronize
  write_idx.store(release)     // Publish to consumer

Consumer (pop):
  read_idx.load(relaxed)       // Own cursor, no sync needed
  write_idx.load(acquire)      // Producer's cursor, synchronize
  read_idx.store(release)      // Publish to producer
```

### CPU Affinity
- Publisher → Core 0 (RT priority 99)
- SHM Consumer → Core 1 (RT priority 98)
- TCP Consumer → Core 2 (RT priority 97)

## Testing

### Verify CPU Affinity (Linux):
```bash
ps -eLo pid,tid,psr,comm | grep -E "publisher|consumer"
```

### Monitor Latency:
Watch the output logs for LATENCY measurements

### Stress Test:
```bash
# Launch multiple TCP consumers
for i in {1..5}; do
    ./tcp_consumer &
done
```

## Troubleshooting

### "Failed to open shared memory"
- Make sure publisher is started first
- Check if `/dev/shm/market_data_shm` exists (Linux)

### "Failed to set real-time priority"
- Run with sudo
- Or configure `/etc/security/limits.conf` for real-time permissions

### "Failed to bind: Address already in use"
- Port 9000 is in use
- Change `TCP_PORT` in constants.h or kill existing process

### Low performance on virtual machines
- Real-time priority and CPU pinning may not work in VMs
- Run on bare metal for best results

## Assignment Compliance

✅ **Objective**: Market data publishing system
✅ **3 Processes**: Publisher, SHM Consumer, TCP Consumer
✅ **TCP Loopback**: Port 9000 on 127.0.0.1
✅ **Shared Memory**: mmap with lock-free ring buffer
✅ **JSON Format**: `{"instrument": "RELIANCE", "bid": ..., "ask": ..., "timestamp_ns": ...}`
✅ **fmt Logging**: No std::cout
✅ **Nanosecond Timestamps**: clock_gettime(CLOCK_MONOTONIC_RAW)
✅ **Bonus - TCP Optimizations**: TCP_NODELAY, buffers, kernel tuning
✅ **Bonus - CPU Affinity**: Core pinning, NUMA awareness
✅ **Bonus - Memory Ordering**: Acquire/release, cache-line alignment
✅ **Bonus - Avoiding Syscalls**: vDSO clocks, lock-free structures

## License

Educational project for Scaler HFT 2027 assignment.
