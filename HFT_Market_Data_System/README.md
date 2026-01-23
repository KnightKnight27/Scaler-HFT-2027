# Market Data System

C++ market data publisher with TCP and shared memory.

## Files
- `publisher.cpp` - market data publisher
- `tcp_consumer.cpp` - TCP client
- `shm_consumer.cpp` - shared memory reader

## Build & Run
```bash
./build.sh
./publisher
./tcp_consumer  
./shm_consumer
```