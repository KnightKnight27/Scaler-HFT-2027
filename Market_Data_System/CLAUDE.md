# Market Data System

Low-latency market data publishing system in C++17 with TCP and Shared Memory IPC.

## Docker Build & Run (Recommended)
```bash
# Build all images
docker-compose build

# Run all services (publisher + both consumers)
docker-compose up

# Run in background
docker-compose up -d

# View logs
docker-compose logs -f

# Stop all services
docker-compose down
```

## Native Build (Linux)
```bash
cd build
cmake ..
cmake --build .
```

## Run Native
```bash
# Terminal 1 - Publisher
./publisher

# Terminal 2 - SHM Consumer
./shm_consumer

# Terminal 3 - TCP Consumer
./tcp_consumer
```

## Architecture
- **Publisher (Process A)**: Generates market data, writes to SHM ring buffer, broadcasts via TCP
- **SHM Consumer (Process B)**: Reads from shared memory ring buffer
- **TCP Consumer (Process C)**: Connects to TCP server, parses JSON messages
